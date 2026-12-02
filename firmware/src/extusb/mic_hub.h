/* SPDX-License-Identifier: MPL-2.0
 * USB 2.0 hub class, one full-speed tier. All EP0 transactions run in the main
 * loop, with host EP3 idle. USB0 has one global FADDR for all endpoints. */
enum {
    HUB_CONNECTED = 1, HUB_ENABLED = 2, HUB_OVERCURRENT = 8, HUB_RESETTING = 16, HUB_POWERED = 0x100,
    HUB_LOW_SPEED = 0x200, HUB_HIGH_SPEED = 0x400,
    HUB_C_CONNECTION = 1, HUB_C_OVERCURRENT = 8, HUB_C_RESET = 16,
    HUB_PORT_ENABLE = 1, HUB_PORT_RESET = 4, HUB_PORT_POWER = 8
};

static struct {
    uint16_t pending;
    uint32_t next_poll, due[MIC_HUB_PORTS];
    uint8_t retries[MIC_HUB_PORTS];
} mic_scan;

static void mic_hub_begin(uint8_t addr, uint8_t mps, uint8_t config)
{
    uint8_t desc[7];
    mic_hub = (MicHubInfo){.present = 1, .vid = mic_info.vid, .pid = mic_info.pid};
    for (unsigned i = 0; i < sizeof mic_hub.product; ++i) mic_hub.product[i] = mic_info.product[i];
    mic_scan = (__typeof__(mic_scan)){0};
    if (!mic_control(MIC_SET_CONFIG, addr, 0, 9, config, 0, 0, 0, mps)) return;
    if (!mic_control(MIC_HUB_DESC, addr, 0xa0, 6, 0x2900, 0, sizeof desc, desc, mps)) return;
    if (desc[1] != 0x29 || !desc[2] || desc[0] < 7u + 2u * ((desc[2] + 8u) / 8u)) {
        mic_info.stage = MIC_BAD_DESC; return;
    }
    mic_hub.reported = desc[2];
    uint8_t limit = desc[2] < MIC_HUB_PORTS ? desc[2] : MIC_HUB_PORTS;
    mic_hub.limit = limit;
    unsigned switching = desc[3] & 3u;
    if (switching < 2u) {
        for (uint8_t p = 1; p <= limit; ++p) {
            mic_hub.port = p;
            if (!mic_control(MIC_HUB_POWER, addr, 0x23, 3, HUB_PORT_POWER, p, 0, 0, mps)) {
                uint8_t b[4];
                /* Some permanently powered ports stall the optional switch. Use
                 * the port only when the hub itself confirms power is present. */
                if (mic_info.control_result != -2 || uh_ctl(addr, 0xa3, 0, 0, p, 4, b, mps) != 4 ||
                    !(mic_le16(b) & HUB_POWERED) || (mic_le16(b) & HUB_OVERCURRENT)) return;
            }
        }
    }
    unsigned good = (unsigned)desc[5] * 2u;
    mic_scan.next_poll = fm1_ms + (good < 100u ? 100u : good);
    uh.hub_addr = addr; uh.hub_mps = mps; uh.hub_ports = limit; uh.hub_poll_port = 1;
    mic_hub.port = 0;
    mic_info = (MicInfo){.stage = MIC_HUB_WAIT};
}

/* Successful background requests leave the last meaningful LCD stage alone. */
static int mic_hub_request(MicStage stage, uint8_t type, uint8_t rq, uint16_t feature,
                           uint8_t port, uint8_t *data, uint8_t len)
{
    int r = uh_ctl(uh.hub_addr, type, rq, feature, port, len, data, uh.hub_mps);
    if (r == len) return 1;
    mic_info.stage = MIC_USB_ERROR; mic_info.failed_at = stage; mic_info.control_result = r;
    mic_hub.port = port;
    uh.hub_addr = 0; /* until root unplug or REC, do not keep stalling the main loop */
    return 0;
}

static int mic_hub_status(uint8_t port, uint16_t *status, uint16_t *change)
{
    uint8_t b[4];
    if (!mic_hub_request(MIC_HUB_STATUS, 0xa3, 0, 0, port, b, sizeof b)) return 0;
    *status = mic_le16(b); *change = mic_le16(b + 2);
    return 1;
}

static int mic_hub_ack(uint8_t port, uint16_t change)
{
    for (unsigned i = 0; i < 5; ++i)
        if ((change & (1u << i)) && !mic_hub_request(MIC_HUB_STATUS, 0x23, 1, 16u + i, port, 0, 0)) return 0;
    return 1;
}

static void mic_hub_probe(uint8_t p)
{
    uint8_t d[18];
    uint16_t status = 0, change = 0;
    mic_info = (MicInfo){.stage = MIC_HUB_RESET};
    if (!mic_hub_request(MIC_HUB_RESET, 0x23, 3, HUB_PORT_RESET, p, 0, 0)) return;
    uint32_t start = fm1_ms;
    do {
        uh_wait(10);
        if (!mic_hub_status(p, &status, &change)) return;
        mic_hub.port_status = status; mic_hub.port_change = change;
        if (!(status & HUB_CONNECTED) || (change & HUB_C_CONNECTION)) break;
        if ((change & HUB_C_RESET) && !(status & HUB_RESETTING)) break;
    } while (fm1_ms - start < 500u);
    if (status & HUB_OVERCURRENT) mic_info.stage = MIC_HUB_OVERCURRENT;
    else if (status & (HUB_LOW_SPEED | HUB_HIGH_SPEED)) mic_info.stage = MIC_HUB_SPEED;
    else if ((status & (HUB_CONNECTED | HUB_ENABLED | HUB_RESETTING)) != (HUB_CONNECTED | HUB_ENABLED) ||
             !(change & HUB_C_RESET) || (change & HUB_C_CONNECTION)) mic_info.stage = MIC_HUB_PORT_FAIL;
    else {
        if (!mic_hub_ack(p, change)) return;
        uh_wait(20); /* USB reset recovery before first read at address zero */
        if (mic_control(MIC_DEVICE, 0, 0x80, 6, 0x0100, 0, 8, d, 8))
            mic_address_device((uint8_t)(UH_FIRST_ADDR + p), d);
    }
    if (uh.run) return;
    /* A failed SET_ADDRESS can leave a child responding at zero. Isolate it
     * before resetting another port, including on an incomplete port reset. */
    if (!mic_hub_request(MIC_HUB_DISABLE, 0x23, 1, HUB_PORT_ENABLE, p, 0, 0)) return;
    if (!mic_hub_status(p, &status, &change)) return;
    if (status & (HUB_ENABLED | HUB_RESETTING)) {
        mic_hub.port_status = status;
        mic_hub.port_change = change;
        mic_info.stage = MIC_HUB_PORT_FAIL;
        uh.hub_addr = 0;
        return;
    }
    if (mic_info.stage == MIC_USB_ERROR && (mic_info.failed_at == MIC_DEVICE || mic_info.failed_at == MIC_ADDRESS) &&
        mic_scan.retries[p-1] < 2u) {
        ++mic_scan.retries[p-1];
        mic_scan.pending |= (uint16_t)(1u << (p-1));
        mic_scan.due[p-1] = fm1_ms + 250u * mic_scan.retries[p-1];
    }
}

static void mic_hub_poll(uint32_t now)
{
    if (!uh.hub_addr || (int32_t)(now - mic_scan.next_poll) < 0) return;
    uint8_t p = uh.hub_poll_port;
    uh.hub_poll_port = p == uh.hub_ports ? 1u : (uint8_t)(p + 1u);
    mic_scan.next_poll = now + 40u;
    uint16_t bit = (uint16_t)(1u << (p - 1u)), status, change;
    if (!mic_hub_status(p, &status, &change)) return;
    if (p == mic_hub.port) {
        mic_hub.port_status = status;
        if (change) mic_hub.port_change = change;
    }
    if (!mic_hub_ack(p, change)) return;
    unsigned was_connected = mic_hub.connected & bit;
    if (status & HUB_CONNECTED) mic_hub.connected |= bit;
    else mic_hub.connected &= (uint16_t)~bit;
    if (status & HUB_OVERCURRENT) {
        mic_scan.pending &= (uint16_t)~bit;
        mic_hub.port = p; mic_hub.port_status = status; mic_hub.port_change = change;
        mic_info = (MicInfo){.stage = MIC_HUB_OVERCURRENT};
        return;
    }
    if (!(status & HUB_CONNECTED)) {
        mic_scan.pending &= (uint16_t)~bit;
        if (was_connected && p == mic_hub.port) mic_info = (MicInfo){.stage = MIC_HUB_WAIT};
        return;
    }
    if (!was_connected || (change & (HUB_C_CONNECTION | HUB_C_OVERCURRENT))) {
        mic_scan.pending |= bit;
        mic_scan.due[p-1] = now + 100u;
        mic_scan.retries[p-1] = 0;
        return;
    }
    if (!(mic_scan.pending & bit) || (int32_t)(now - mic_scan.due[p-1]) < 0) return;
    mic_scan.pending &= (uint16_t)~bit;
    mic_hub.port = p; mic_hub.port_status = status; mic_hub.port_change = change;
    if (status & (HUB_LOW_SPEED | HUB_HIGH_SPEED)) { mic_info = (MicInfo){.stage = MIC_HUB_SPEED}; return; }
    mic_hub_probe(p);
}

/* The DAC/ISO service has already stopped. Cancel a possible outstanding IN
 * before addressing the hub on EP0. Preserve its configuration and port map. */
static void mic_hub_resume(void)
{
    sie_wr(S_INDEX, MIC_HOST_EP);
    sie_wr(S_RXCSR1, 0x90); sie_wr(S_RXCSR1, 0);
    uh.tried = 1;
    uh.hub_poll_port = mic_hub.port;
    mic_scan.next_poll = fm1_ms;
}
