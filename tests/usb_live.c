/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdint.h>
#include <assert.h>
static void input_pcm(int32_t *p,unsigned n)
{
    static unsigned ph;
    for(unsigned i=0;i<n;++i) {
        int32_t sample=12000-(int32_t)(ph++%128)*180;
        p[2*i]=p[2*i+1]=sample*256;
    }
}
#define GRANA_TEST_SOURCE input_pcm
/* The native panel harness predates the battery ADC and user-bank flash. */
#define BATT_RAW() 600
#define BATT_USB() 0
#define UB_LEN 0x45000u
#define ub_erase(...) (-1)
#define ub_write(...) (-1)
#define flash_peek(...) (-1)
#define DINGHY_HOST 1
#define main simulated_panel
#include "../firmware/src/grana.c"
#undef main
int main(void)
{
    app_setup(); intro_finish();
    source_change(SOURCE_MIC);
    assert(source_layer==0 && lay[0].snd!=EXT_SOUND && source_monitor==0);
    source_knob(1,1);
    assert(lay[0].snd==EXT_SOUND);
    for(unsigned j=0;j<180;j++){
        int32_t out[512]={0}; app_audio(out,256);
        for(unsigned i=0;i<512;i++)assert(!out[i]);
    }
    assert(source_meter>2000);
    for(unsigned m=0;m<4;++m){
        par[P_MOTORE]=m; engine_update(); note_on(60,110);
        int32_t max=0;
        for(unsigned j=0;j<64;j++){
            int32_t out[512]={0}; app_audio(out,256);
            for(unsigned i=0;i<512;i++)if(out[i]>max)max=out[i];
        }
        assert(max>0); note_off(60);
        printf("engine %u live input, direct monitor 0, peak %d OK\n",m,max);
    }
    par[P_FREEZE]=1;engine_update();unsigned position=history_w;
    int16_t saved[HISTORY];memcpy(saved,history(),sizeof saved);
    for(unsigned j=0;j<180;j++){int32_t out[512]={0}; app_audio(out,256);}
    assert(history_w==position && !memcmp(saved,history(),sizeof saved));
    par[P_FREEZE]=0;engine_update();int32_t out[512]={0};app_audio(out,256);assert(history_w!=position);
    source_knob(1,1);assert(lay[0].snd!=EXT_SOUND && lay[1].snd==EXT_SOUND);
    source_change(0);assert(lay[1].snd!=EXT_SOUND);puts("Freeze, live resume, routing and release OK");
}
