/* SPDX-License-Identifier: MPL-2.0
 * Compiled inside Felucca's USB host, after the EP0 transfer and string helpers.
 * Main owns EP0 until run is published. TIMER5 then owns host EP3. */
#include "mic.h"

static MicInfo mic_info;
static MicAudio mic_audio USB_WORK;
static MicHubInfo mic_hub;
static MicRootTrace mic_root;
static uint32_t mic_preferred = 44100;
static uint8_t mic_dma[MIC_FS_PACKET + 1u + 64u] __attribute__((aligned(4),section(".pool")));
static uint32_t mic_last_pcm_ms, mic_window_ms, mic_window_frames, mic_window_errors;
static uint8_t mic_errors_in_row;

enum { MIC_HOST_EP = 3 };

static int mic_control(MicStage stage, uint8_t addr, uint8_t type, uint8_t request,
                       uint16_t value, uint16_t index, uint16_t count, uint8_t *buf, uint8_t mps)
{
    mic_info.stage = stage;
    int result = uh_ctl(addr, type, request, value, index, count, buf, mps);
    if (result == (int)count) return 1;
    mic_info.failed_at = stage;
    mic_info.control_result = result;
    mic_info.stage = MIC_USB_ERROR;
    return 0;
}

/* For interface-defined hubs, select a configuration that actually contains a
 * hub interface. Validate lengths before moving to the next descriptor. */
static int mic_config_has_hub(const uint8_t *cfg, unsigned len)
{
    for (unsigned i = 0; i + 2 <= len;) {
        unsigned n = cfg[i];
        if (n < 2 || n > len - i) return 0;
        if (cfg[i + 1] == 4 && n >= 9 && cfg[i + 3] == 0 && cfg[i + 5] == 9) return 1;
        i += n;
    }
    return 0;
}

#include "disk.h"
enum { MIC_CONFIG_AUDIO = 1, MIC_CONFIG_HUB, MIC_CONFIG_DISK };

static int mic_choose_config(uint8_t addr, uint8_t mps, int device_hub)
{
    MicStage reason = MIC_NO_AUDIO;
    for (unsigned i = 0; i < mic_info.config_count && i < 8; ++i) {
        uint16_t value = (uint16_t)(0x0200u + i);
        if (!mic_control(MIC_CONFIG, addr, 0x80, 6, value, 0, 9, uh_cfg, mps)) return 0;
        uint16_t total = mic_le16(uh_cfg + 2);
        mic_info.config_len = total;
        if (uh_cfg[0] < 9 || uh_cfg[1] != 2 || uh_cfg[0] > total || !uh_cfg[5] || total < 9) { reason = MIC_BAD_DESC; continue; }
        if (total > sizeof uh_cfg) { reason = MIC_TOO_LONG; continue; }
        if (!mic_control(MIC_CONFIG, addr, 0x80, 6, value, 0, total, uh_cfg, mps)) return 0;
        mic_info.stage = MIC_SELECT;
        MicStage s = mic_select(uh_cfg, total, mic_preferred, &mic_info.fmt);
        if (disk_mode && !device_hub && disk_config(uh_cfg, total)) return MIC_CONFIG_DISK;
        if (!disk_mode && s == MIC_READY && !device_hub) return MIC_CONFIG_AUDIO;
        if (mic_config_has_hub(uh_cfg, total)) {
            mic_info.fmt = (MicFormat){.config = uh_cfg[5]};
            return MIC_CONFIG_HUB;
        }
        if (s != MIC_NO_AUDIO) reason = s;
    }
    mic_info.stage = reason;
    return 0;
}

static int mic_set_clock(uint8_t addr, uint8_t mps)
{
    MicFormat *f = &mic_info.fmt;
    if (!f->rate_control) {
        mic_info.clock_mode = f->rates == (MIC_RATE_44 | MIC_RATE_48) ? MIC_CLOCK_OBS : MIC_CLOCK_FIXED;
        return 1;
    }
    uint8_t b[3] = {(uint8_t)f->hz, (uint8_t)(f->hz >> 8), (uint8_t)(f->hz >> 16)};
    if (!mic_control(MIC_SET_RATE, addr, 0x22, 0x01, 0x0100, f->ep, 3, b, mps)) {
        /* Some fixed-rate devices stall this optional setter despite advertising it. */
        if (mic_info.control_result != -2 || f->rates == (MIC_RATE_44 | MIC_RATE_48)) return 0;
        mic_info.clock_mode = MIC_CLOCK_FIXED;
        return 1;
    }
    mic_info.clock_mode = MIC_CLOCK_ACK;
    if (uh_ctl(addr, 0xa2, 0x81, 0x0100, f->ep, 3, b, mps) == 3) {
        uint32_t rate = mic_le24(b);
        uint8_t bit = rate == 44100 ? MIC_RATE_44 : rate == 48000 ? MIC_RATE_48 : 0;
        if (!(f->rates & bit)) { mic_info.stage = MIC_RATE_ERROR; return 0; }
        f->hz = rate;
        mic_info.clock_mode = MIC_CLOCK_READ;
    }
    return 1;
}

static void mic_arm_endpoint(uint8_t addr)
{
    const MicFormat *f = &mic_info.fmt;
    sie_wr(S_FADDR, addr);
    sie_wr(S_INDEX, MIC_HOST_EP);
    fm1_usb_ep_rxbuf(MIC_HOST_EP, mic_dma);
    /* AC79 USB0 usb_h_ep_config: RXMAXP low byte of 1023, flush and clear toggle,
     * RXINTERVAL from the endpoint. In host mode ISO is the RXTYPE protocol (1).
     * The device-mode ISO bit in RXCSR2 would have a different meaning here. */
    sie_wr(S_RXMAXP, 0xff);
    sie_wr(S_RXCSR1, 0x90);
    sie_wr(S_RXCSR2, 0);
    sie_wr(S_RXINTERVAL, f->interval);
    sie_wr(S_RXTYPE, 0x10u | (f->ep & 15u));
    fm1_usb_ep_enable(1u << MIC_HOST_EP);
    mic_last_pcm_ms = mic_window_ms = fm1_ms;
    mic_window_frames = mic_window_errors = mic_errors_in_row = 0;
    uh.fault = uh.line_idle = 0;
    mic_audio_start(&mic_audio, f->hz);
    mic_info.stage = MIC_READY;
    sie_wr(S_RXCSR1, 0x20); /* first IN request */
    RING_PUBLISH();
    uh.run = 1;
}

static void mic_hub_begin(uint8_t addr, uint8_t mps, uint8_t config);

/* Only one freshly reset device may respond at zero. The root and each hub port
 * have distinct addresses; EP3 uses the same address as this device's EP0. */
static void mic_address_device(uint8_t addr, uint8_t d[18])
{
    if (d[0] != 18 || d[1] != 1 || (d[7] != 8 && d[7] != 16 && d[7] != 32 && d[7] != 64)) {
        mic_info.stage = MIC_BAD_DESC; return;
    }
    uint8_t mps = d[7];
    if (!mic_control(MIC_ADDRESS, 0, 0, 5, addr, 0, 0, 0, mps)) return;
    uh_wait(10);
    if (!mic_control(MIC_DEVICE, addr, 0x80, 6, 0x0100, 0, 18, d, mps)) return;
    if (d[0] != 18 || d[1] != 1 || d[7] != mps || !d[17]) { mic_info.stage = MIC_BAD_DESC; return; }
    mic_info.vid = mic_le16(d + 8); mic_info.pid = mic_le16(d + 10); mic_info.config_count = d[17];
    /* Identity is valuable even for an unsupported peripheral or a failed SET_INTERFACE. */
    uh_name_read(addr, mps);
    for (unsigned i = 0; i < sizeof mic_info.product; ++i) mic_info.product[i] = uh_name[i];
    int config = mic_choose_config(addr, mps, d[4] == 9);
    if (!config) return;
    if (config == MIC_CONFIG_HUB) {
        if (addr != UH_FIRST_ADDR) { mic_info.stage = MIC_HUB_NESTED; return; }
        mic_hub_begin(addr, mps, mic_info.fmt.config);
        return;
    }
    if (config == MIC_CONFIG_DISK) {
        if (!mic_control(MIC_SET_CONFIG, addr, 0, 9, uh_cfg[5], 0, 0, 0, mps)) return;
        disk_addr = addr; disk_mps = mps;
        if (disk_mount()) return;
        disk_online = 1;
        ++disk_session;
        uh.tried = 0;
        RING_PUBLISH();
        uh.run = 1;
        return;
    }
    const MicFormat *f = &mic_info.fmt;
    if (!mic_control(MIC_SET_CONFIG, addr, 0, 9, f->config, 0, 0, 0, mps)) return;
    if (f->alt && !mic_control(MIC_SET_ALT, addr, 1, 11, f->alt, f->iface, 0, 0, mps)) return;
    if (!mic_set_clock(addr, mps)) return;
    uh.tried = 0;
    mic_arm_endpoint(addr);
}

#include "mic_hub.h"

static void uh_connect(void)
{
    uint8_t d[18];
    mic_info = (MicInfo){0};
    uh.tried = 1;
    mic_hub = (MicHubInfo){0};
    if (sie_rd(S_DEVCTL) & 0x20u) { mic_info.stage = MIC_LOW_SPEED; return; }
    for (unsigned i = 0; i < UH_ROOT_TRIES; ++i) {
        mic_info.stage = MIC_RESET;
        ++mic_root.resets;
        sie_wr(S_POWER, 8); uh_wait(50); sie_wr(S_POWER, 0); uh_wait(100u << i);
        /* A single SE0 during packet traffic is not a disconnect. */
        unsigned sample = 0;
        while (!fm1_usb_line() && sample++ < 10u) uh_wait(1);
        if (!fm1_usb_line()) { mic_info.stage = MIC_LOST; return; }
        if (mic_control(MIC_DEVICE, 0, 0x80, 6, 0x0100, 0, 8, d, 8)) {
            mic_address_device(UH_FIRST_ADDR, d);
            return;
        }
    }
}

static void mic_fault(MicStage why)
{
    mic_info.stage = why;
    uh.tried = 1;
    uh.run = 0;
    RING_PUBLISH();
    uh.fault = 1; /* the main loop releases the endpoint and stops the DAC consumer */
}

static void mic_measure_rate(uint32_t now)
{
    uint32_t elapsed = now - mic_window_ms;
    if (elapsed < 1000u) return;
    uint32_t frames = mic_info.frames - mic_window_frames;
    /* Normally 1 s. Unsigned 64-bit is unnecessary inside the 2 kHz ISR. */
    uint32_t hz = elapsed <= 2000u ? (frames * 1000u + elapsed / 2u) / elapsed : 0;
    mic_info.observed_hz = hz;
    if (mic_info.clock_mode == MIC_CLOCK_OBS && mic_info.errors == mic_window_errors) {
        if (hz >= 43800 && hz <= 44400) mic_audio.hz = 44100;
        if (hz >= 47700 && hz <= 48300) mic_audio.hz = 48000;
    }
    mic_window_ms = now; mic_window_frames = mic_info.frames; mic_window_errors = mic_info.errors;
}

static void uh_poll(void)
{
    uint32_t now = fm1_ms;
    if (disk_mode) return; /* Foreground owns bulk endpoints. */
    if (!fm1_usb_line()) {
        if (++uh.line_idle >= 16) mic_fault(MIC_LOST);
        return;
    }
    uh.line_idle = 0;
    if (now - mic_last_pcm_ms >= (mic_info.frames ? 500u : 1500u)) { mic_fault(MIC_NO_PACKETS); return; }
    sie_wr(S_INDEX, MIC_HOST_EP);
    uint32_t csr = sie_rd(S_RXCSR1);
    if (csr & 0x4cu) {
        mic_info.rx_csr = (uint8_t)csr; ++mic_info.errors;
        if ((csr & 0x40u) || ++mic_errors_in_row >= 16) { mic_fault(MIC_RX_ERROR); return; }
        sie_wr(S_RXCSR1, 0x80); /* clear error/toggle as in AC79 usb0_h_ep_read_async */
    } else if (csr & 1u) {
        uint32_t n = sie_rd(S_RXCOUNT1) | sie_rd(S_RXCOUNT2) << 8;
        mic_info.last_size = (uint16_t)n; ++mic_info.packets;
        fm1_usb_rx_sync();
        if (!n) ++mic_info.zero_packets;
        else {
            uint32_t frames = mic_ingest(&mic_audio, &mic_info.fmt, mic_dma, n);
            if (!frames) ++mic_info.bad_packets;
            else {
                mic_info.frames += frames; mic_last_pcm_ms = now; mic_errors_in_row = 0;
                mic_info.stage = MIC_STREAM;
            }
        }
        sie_wr(S_RXCSR1, 0x10); /* free the completed DMA packet before rearming */
    } else if (csr & 0x20u) {
        return; /* the previous IN is still scheduled */
    }
    mic_measure_rate(now);
    sie_wr(S_RXCSR1, 0x20);
}
