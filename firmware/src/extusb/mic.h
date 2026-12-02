/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include <stdint.h>

#define MIC_FS_PACKET 1023u
#define MIC_CFG_LIMIT 4096u
#define MIC_RATE_44 1u
#define MIC_RATE_48 2u
#define MIC_RING 1024u /* power of two, stereo frames */
#define MIC_HUB_PORTS 15u

typedef struct {
    uint8_t config, iface, alt, ep, interval, channels, slot, bits;
    uint8_t rates, rate_control, self_powered, max_power;
    uint16_t mps;
    uint32_t hz;
} MicFormat;

typedef enum {
    MIC_WAIT, MIC_RESET, MIC_DEVICE, MIC_ADDRESS, MIC_CONFIG, MIC_SELECT,
    MIC_SET_CONFIG, MIC_SET_ALT, MIC_SET_RATE, MIC_READY, MIC_STREAM,
    MIC_LOST, MIC_NO_PACKETS, MIC_LOW_SPEED, MIC_BAD_DESC, MIC_TOO_LONG,
    MIC_NO_AUDIO, MIC_UAC2, MIC_NO_FORMAT, MIC_USB_ERROR, MIC_RATE_ERROR,
    MIC_RX_ERROR, MIC_HUB_WAIT, MIC_HUB_DESC, MIC_HUB_POWER, MIC_HUB_STATUS,
    MIC_HUB_RESET, MIC_HUB_DISABLE, MIC_HUB_PORT_FAIL, MIC_HUB_SPEED,
    MIC_HUB_NESTED, MIC_HUB_OVERCURRENT
} MicStage;

typedef struct {
    uint16_t vid, pid, connected, port_status, port_change;
    uint8_t present, reported, limit, port;
    char product[32];
} MicHubInfo;

typedef struct {
    uint8_t levels;
    uint32_t resets;
} MicRootTrace;

typedef struct {
    volatile MicStage stage;
    MicStage failed_at;
    int control_result;
    uint16_t vid, pid, config_len;
    uint8_t config_count, clock_mode;
    volatile uint8_t rx_csr;
    volatile uint32_t packets, frames, errors, bad_packets, zero_packets, observed_hz;
    uint16_t last_size;
    char product[32];
    MicFormat fmt;
} MicInfo;

enum { MIC_CLOCK_FIXED, MIC_CLOCK_ACK, MIC_CLOCK_READ, MIC_CLOCK_OBS };

uint16_t mic_le16(const uint8_t *p);
uint32_t mic_le24(const uint8_t *p);
MicStage mic_select(const uint8_t *cfg, uint32_t len, uint32_t preferred, MicFormat *chosen);

/* A single interrupt writes received frames. The DAC interrupt alone consumes them.
 * stop/start run between sessions on CPU0, before publishing the host's run flag. */
typedef struct {
    int32_t data[MIC_RING][2];
    volatile uint32_t write, read, active, hz, dropped, underruns;
    uint32_t phase, primed;
    float mean_square[2];
    volatile uint32_t bars[2];
} MicAudio;
void mic_audio_start(MicAudio *a, uint32_t hz);
void mic_audio_stop(MicAudio *a);
uint32_t mic_ingest(MicAudio *a, const MicFormat *fmt, const uint8_t *p, uint32_t bytes);
void mic_render(MicAudio *a, int32_t *out, uint32_t frames, uint32_t gain_q12);

typedef struct {
    float power[2];
    volatile uint32_t bars[2];
} PhoneMeter;
void mic_phone_monitor(PhoneMeter *m, int32_t *out, uint32_t n, int playing, uint32_t gain_q12);
