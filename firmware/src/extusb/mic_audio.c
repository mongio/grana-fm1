/* SPDX-License-Identifier: MPL-2.0 */
#include "mic.h"

#define MIC_MASK (MIC_RING - 1u)
#define MIC_TARGET 384u
/* CPU0 on both sides. Prevent compiler reordering across publication of a complete stereo frame. */
#define MIC_FENCE() __asm__ volatile("" ::: "memory")

void mic_audio_stop(MicAudio *a)
{
    a->active = 0;
    MIC_FENCE();
    a->bars[0] = a->bars[1] = 0;
}

void mic_audio_start(MicAudio *a, uint32_t hz)
{
    mic_audio_stop(a);
    a->write = a->read = a->phase = a->primed = 0;
    a->dropped = a->underruns = 0;
    a->mean_square[0] = a->mean_square[1] = 0;
    a->hz = hz;
    MIC_FENCE();
    a->active = 1;
}

/* UAC1 PCM Type I is signed and left justified in its subframe. The top
 * 24 bits (or 16, zero extended at the bottom) map directly to the FM-1 DAC. */
static int32_t sample_q23(const uint8_t *p, unsigned slot, unsigned bits)
{
    int32_t v = bits == 16 ? (int32_t)mic_le16(p + slot - 2) * 256 : (int32_t)mic_le24(p + slot - 3);
    return (v & 0x800000) ? v - 0x1000000 : v;
}

uint32_t mic_ingest(MicAudio *a, const MicFormat *f, const uint8_t *p, uint32_t bytes)
{
    unsigned stride = f->slot * f->channels;
    if (!a->active || !stride || !bytes || bytes > f->mps || bytes % stride) return 0;
    uint32_t count = bytes / stride, w = a->write;
    uint32_t room = MIC_RING - (w - a->read);
    uint32_t take = count < room ? count : room;
    MIC_FENCE();
    for (uint32_t i = 0; i < take; ++i, p += stride) {
        int32_t *pair = a->data[(w + i) & MIC_MASK];
        pair[0] = sample_q23(p, f->slot, f->bits);
        pair[1] = f->channels == 2 ? sample_q23(p + f->slot, f->slot, f->bits) : pair[0];
    }
    a->dropped += count - take;
    MIC_FENCE();
    a->write = w + take;
    return count; /* USB frames received, including those dropped for lack of room */
}

static uint32_t meter_bars(float power)
{
    /* One segment per 3 dB, from -60 to 0 dBFS RMS. */
    float threshold = 0.000001f;
    unsigned bars = 0;
    while (bars < 21 && power >= threshold) { ++bars; threshold *= 1.9952623f; }
    return bars;
}

void mic_render(MicAudio *a, int32_t *out, uint32_t n, uint32_t gain_q12)
{
    uint32_t i = 0;
    if (a->active && n) {
        uint32_t w = a->write, r = a->read, fill = w - r;
        MIC_FENCE();
        if (!a->primed && fill >= MIC_TARGET) { a->primed = 1; a->phase = 0; }
        /* Linear interpolation at the nominal rate plus a slow, bounded fill servo for
         * independent USB/DAC clocks. Q16 step for 44100->44100 / 48000->44100. */
        int32_t trim = (int32_t)fill - (int32_t)MIC_TARGET;
        if (trim > 196) trim = 196;
        if (trim < -196) trim = -196;
        uint32_t step = (a->hz == 48000 ? 71332 : 65536) + trim;
        if (gain_q12>4096) gain_q12=4096;
        uint32_t phase = a->phase;
        if (a->primed) {
            for (; i < n && w - r >= 2u; ++i) {
                const int32_t *s = a->data[r & MIC_MASK], *t = a->data[(r + 1u) & MIC_MASK];
                for (unsigned ch=0;ch<2;++ch) {
                    int32_t val=s[ch]+(int32_t)(((int64_t)(t[ch]-s[ch])*phase)>>16);
                    out[2*i+ch]=gain_q12==4096 ? val : (int32_t)(((int64_t)val*gain_q12)>>12);
                }
                phase += step;
                r += phase >> 16; phase &= 65535u;
            }
            if (i < n) { ++a->underruns; a->primed = 0; }
        }
        a->phase = phase;
        MIC_FENCE();
        a->read = r;
    }
    for (; i < n; ++i) out[2u * i] = out[2u * i + 1u] = 0;
}

void mic_phone_monitor(PhoneMeter *m, int32_t *out, uint32_t n, int playing, uint32_t gain_q12)
{
    /* uac_play_take supplies silence when the USB pipe is idle or priming. */
    if (!playing) {
        m->power[0] = m->power[1] = 0;
        m->bars[0] = m->bars[1] = 0;
        return;
    }
    if (!n) return;
    float gain = (gain_q12 > 4096 ? 4096 : gain_q12) / 4096.0f;
    float sum[2] = {0, 0};
    for (uint32_t i = 0; i < n; ++i) {
        for (unsigned ch = 0; ch < 2; ++ch) {
            int32_t sample = out[2*i + ch];
            float norm = sample / 8388608.0f;
            sum[ch] += norm * norm;
            out[2*i + ch] = (int32_t)(sample * gain);
        }
    }
    float alpha = n / (13230.0f + n);
    for (unsigned ch = 0; ch < 2; ++ch) {
        m->power[ch] += alpha * (sum[ch] / n - m->power[ch]);
        m->bars[ch] = meter_bars(m->power[ch]);
    }
}
