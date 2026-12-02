/* SPDX-License-Identifier: MPL-2.0 */
#include "mic.h"

uint16_t mic_le16(const uint8_t *p) { return (uint16_t)(p[0] | (uint16_t)p[1] << 8); }
uint32_t mic_le24(const uint8_t *p) { return mic_le16(p) | ((uint32_t)p[2] << 16); }

static uint8_t rate_bit(uint32_t hz)
{
    return hz == 44100 ? MIC_RATE_44 : hz == 48000 ? MIC_RATE_48 : 0;
}

static uint8_t format_rates(const uint8_t *p, unsigned n)
{
    unsigned count = p[7];
    uint8_t rates = 0;
    if (!count) {
        if (n < 14) return 0;
        uint32_t lo = mic_le24(p + 8), hi = mic_le24(p + 11);
        if (lo <= 44100 && hi >= 44100) rates |= MIC_RATE_44;
        if (lo <= 48000 && hi >= 48000) rates |= MIC_RATE_48;
    } else if (8u + 3u * count <= n) {
        for (unsigned i = 0; i < count; ++i) rates |= rate_bit(mic_le24(p + 8 + 3 * i));
    }
    return rates;
}

/* Check one AudioStreaming alternate. Keep the class endpoint descriptor tied to
 * the actual IN data endpoint even on duplex interfaces with feedback endpoints. */
static int read_alt(const uint8_t *p, const uint8_t *end, uint32_t preferred, MicFormat *out)
{
    MicFormat f = {0};
    f.iface = p[2]; f.alt = p[3];
    int pcm = 0, selected_ep = 0, padded_packets = 0;
    for (p += p[0]; p < end; p += p[0]) {
        unsigned n = p[0], type = p[1];
        if (type == 0x24 && n >= 7 && p[2] == 1) pcm = mic_le16(p + 5) == 1;
        if (type == 0x24 && n >= 8 && p[2] == 2 && p[3] == 1) {
            f.channels = p[4]; f.slot = p[5]; f.bits = p[6]; f.rates = format_rates(p, n);
        }
        if (type == 5) {
            selected_ep = 0;
            if (n < 7 || !(p[2] & 0x80) || !(p[2] & 15) || (p[2] & 0x70)) continue;
            unsigned usage = (p[3] >> 4) & 3u;
            if ((p[3] & 3u) != 1 || (usage != 0 && usage != 2) || p[6] != 1) continue;
            /* An adaptive IN source with a dedicated feedback OUT pipe needs an
             * extra host stream. Avoid starting a partial profile. */
            if ((p[3] & 12u) == 8u && n >= 9 && p[8]) continue;
            uint16_t mps = mic_le16(p + 4);
            if (mps == 0 || mps > MIC_FS_PACKET || f.ep) continue;
            f.ep = p[2]; f.mps = mps; f.interval = p[6]; selected_ep = 1;
        } else if (type == 0x25 && selected_ep && n >= 4 && p[2] == 1) {
            f.rate_control = p[3] & 1u;
            padded_packets = p[3] & 0x80u;
        }
    }
    if (!pcm || !f.ep || f.channels < 1 || f.channels > 2 || f.slot < 2 || f.slot > 4 ||
        (f.bits != 16 && f.bits != 24) || f.bits > f.slot * 8u) return 0;
    unsigned frame_bytes = f.channels * f.slot;
    if (f.mps < 45u * frame_bytes) f.rates &= ~MIC_RATE_44;
    if (f.mps < 48u * frame_bytes) f.rates &= ~MIC_RATE_48;
    /* MaxPacketsOnly may include padding that cannot be separated by byte count.
     * For PCM we can admit it only at an integral rate with an exact packet. */
    if (padded_packets) f.rates &= f.mps == 48u * frame_bytes ? MIC_RATE_48 : 0u;
    if (!f.rates) return 0;
    f.hz = (f.rates & rate_bit(preferred)) ? preferred : (f.rates & MIC_RATE_44) ? 44100u : 48000u;
    *out = f;
    return 1 + (f.channels == 2) * 16 + (f.hz == preferred) * 8 + (f.slot == 2) * 2;
}

MicStage mic_select(const uint8_t *cfg, uint32_t len, uint32_t preferred, MicFormat *chosen)
{
    *chosen = (MicFormat){0};
    if (len < 9 || cfg[0] < 9 || cfg[0] > len || cfg[1] != 2 || !cfg[5] || mic_le16(cfg + 2) != len)
        return MIC_BAD_DESC;
    /* Validate the complete chain before inspecting any alternate or committing a result. */
    for (unsigned off = 0; off < len; off += cfg[off]) {
        if (len - off < 2 || cfg[off] < 2 || cfg[off] > len - off) return MIC_BAD_DESC;
        if (cfg[off + 1] == 4 && cfg[off] < 9) return MIC_BAD_DESC;
    }
    int best = 0, saw_uac1 = 0, saw_new = 0;
    for (unsigned i = cfg[0]; i < len;) {
        if (cfg[i + 1] != 4) { i += cfg[i]; continue; }
        const uint8_t *p = cfg + i;
        unsigned end = i + p[0];
        while (end < len && cfg[end + 1] != 4) end += cfg[end];
        i = end;
        if (p[5] != 1 || p[6] != 2) continue;
        if (p[7] != 0) { saw_new = 1; continue; }
        saw_uac1 = 1;
        if (!p[4]) continue;
        MicFormat f;
        int score = read_alt(p, cfg + end, preferred, &f);
        if (score > best) { *chosen = f; best = score; }
    }
    if (!best) return saw_uac1 ? MIC_NO_FORMAT : saw_new ? MIC_UAC2 : MIC_NO_AUDIO;
    chosen->config = cfg[5]; chosen->self_powered = (cfg[7] >> 6) & 1u; chosen->max_power = cfg[8];
    return MIC_READY;
}
