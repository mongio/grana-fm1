/* SPDX-License-Identifier: GPL-3.0-only */
enum { SOURCE_OFF, SOURCE_PHONE, SOURCE_MIC, SOURCE_FILE };
#define EXT_SOUND 0xfffeu
#define HISTORY 16384u
/* A mirrored ring lets a grain latch its origin once and interpolate across wrap. */
#define EXT_BYTES ((2u*HISTORY+1u+4096u)*2u)
#define EXT_OFFSET (SMP_BYTES-EXT_BYTES)
static int16_t *history(void) { return smp_mem + EXT_OFFSET/2; }
#define FILE_CACHE_OFFSET (EXT_OFFSET-4096u)
#ifdef GRANA_USB_HW
static uint8_t *wave_blocks(void) { return (uint8_t *)smp_mem+FILE_CACHE_OFFSET; }
#endif
static int16_t *file_fifo(void) { return history()+2*HISTORY+1; }
static volatile unsigned source_mode, recording, history_w, source_monitor, source_gain=100, source_meter;
static volatile unsigned source_layer; /* 0 unassigned, 1..4 layer */
static const char *const source_names[]={"OFF","TEL/PC","MIC USB","FILE USB"};
#ifdef GRANA_USB_HW
#include "files.h"
#else
static unsigned browsing;
#endif
static void source_reset(void)
{
    history_w=0;
    memset(history(),0,(2*HISTORY+1)*sizeof(int16_t));
}
static int32_t source_clip(int32_t v) { return v>32767 ? 32767 : v< -32768 ? -32768 : v; }
static void capture_source(int32_t *out, unsigned n, unsigned frozen)
{
    if (!recording) return;
    unsigned peak=0, w=history_w;
    int32_t first_mono=0;
    for (unsigned base=0;base<n;base+=32) {
        int32_t lr[64]={0};
        unsigned count=n-base>32 ? 32 : n-base;
#ifdef GRANA_USB_HW
        if (source_mode==SOURCE_PHONE) uac_play_take(lr,count);
        else if (source_mode==SOURCE_MIC) mic_render(&mic_audio,lr,count,4096);
#elif defined(GRANA_TEST_SOURCE)
        GRANA_TEST_SOURCE(lr,count);
#endif
        for (unsigned i=0;i<count;++i) {
            int32_t l=lr[2*i]>>8, r=lr[2*i+1]>>8;
#ifdef GRANA_USB_HW
            if (source_mode==SOURCE_FILE) {
                static int16_t last;
                if (!((base+i)&1)) {
                    last=0;
                    if (file_r!=file_w && !frozen && (source_layer || source_monitor)) last=file_fifo()[file_r++&(FILE_FIFO-1)];
                }
                l=r=last;
            }
#endif
            l=source_clip(l*(int)source_gain/100); r=source_clip(r*(int)source_gain/100);
            unsigned mag=(unsigned)(l<0?-l:l); if (mag>peak) peak=mag;
            mag=(unsigned)(r<0?-r:r); if (mag>peak) peak=mag;
            if (!((base+i)&1)) first_mono=(l+r)/2;
            else if (!frozen) {
                int16_t mono=(int16_t)((first_mono+(l+r)/2)/2);
                history()[w]=history()[w+HISTORY]=mono;
                if (!w) history()[2*HISTORY]=mono;
                w=(w+1)&(HISTORY-1);
            }
            out[2*(base+i)]+=l*(int)source_monitor/100;
            out[2*(base+i)+1]+=r*(int)source_monitor/100;
        }
    }
    history_w=w;
    source_meter=peak>source_meter ? peak : source_meter*7/8;
}
