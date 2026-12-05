/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdint.h>
#include <assert.h>
#include <string.h>
/* An in-memory PCM payload for exercising the real page scheduler and synth.
 * usb_disk.c independently exercises partition, FAT and WAV parsing. */
#define GRANA_TEST_DISK 1
#define RING_PUBLISH() ((void)0)
static unsigned fat16, cluster_limit=65536, us_spc=8, root_sector, root_sectors;
static uint8_t us_sec[512];
static unsigned transfers;
static unsigned us_le(const uint8_t *p,unsigned n) {
    unsigned v=0;
    while (n--) v=(v<<8)|p[n];
    return v;
}
static unsigned disk_lba(unsigned cluster) { return (cluster-2)*us_spc; }
static unsigned disk_next(unsigned cluster) { return cluster+1; }
static int disk_read_sectors(unsigned lba,unsigned count,uint8_t *dst) {
    ++transfers;
    for (unsigned i=0;i<512*count;i+=2) {
        unsigned frame=(lba*512+i)/2;
        int16_t v=(int16_t)(1000*(1+frame/16170)+frame%61);
        dst[i]=(uint8_t)v; dst[i+1]=(uint8_t)((unsigned)v>>8);
    }
    return 0;
}
static int us_read(unsigned lba) { return disk_read_sectors(lba,1,us_sec); }
static unsigned irq_save(void) { return 0; }
static void irq_restore(unsigned flags) { (void)flags; }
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
static void render_block(void)
{
    int32_t out[512]={0};
    app_audio(out,256);
}
static void check_file(void)
{
    par[P_MOTORE]=MO_CLASSICO; par[P_SCAN]=100; par[P_AREA]=200;
    source_change(SOURCE_FILE); source_layer=1; layers_sync(0);
    playing=(Wave){.first=2,.cluster=2,.size=4*16170*2,.end=4*16170*2,
                   .rate=22050,.stride=2,.channels=1,.bits=16};
    cache_count=0; reset_wave_chain(); sample_clear(); sample_queue(0);
    for (unsigned i=0;i<100 && !sample_len;++i) assert(!sample_task());
    assert(sample_len==16170 && lay[0].len==sample_len);
    assert(history()[sample_bank*HISTORY]==1000);
    unsigned reads=transfers;
    note_on(60,110);
    for (unsigned i=0;i<350;++i) { render_block(); assert(!sample_task()); }
    assert(transfers==reads && sample_page==0);
    sample_auto=1;
    unsigned previous=0;
    for (unsigned i=0;i<2000 && previous<3;++i) {
        render_block(); assert(!sample_task());
        if (sample_page!=previous) {
            assert(sample_page==previous+1);
            assert(history()[sample_bank*HISTORY]==(int)(1000*(1+sample_page)+(sample_page*16170)%61));
            previous=sample_page;
        }
    }
    assert(previous==3);
    par[P_FREEZE]=1; engine_update(); unsigned phase0=voice[0].external_head;
    reads=transfers;
    for(unsigned i=0;i<300;++i) { render_block(); assert(!sample_task()); }
    assert(sample_page==3 && transfers==reads && phase0!=voice[0].external_head);
    par[P_DIR]=1; par[P_FREEZE]=0; engine_update();
    for(unsigned i=0;i<1000 && sample_page==3;++i) { render_block(); assert(!sample_task()); }
    assert(sample_page==2);
    par[P_SCAN]=0; engine_update(); reads=transfers;
    for(unsigned i=0;i<300;++i) { render_block(); assert(!sample_task()); }
    assert(sample_page==2 && transfers==reads);
    puts("Fixed RAM sample, automatic forward/back pages, stopped SCAN and frozen page OK");
    source_change(SOURCE_FLOW); source_monitor=100;
    file_r=file_w=0; history_w=0; stream_wait=1; stream_gaps=0;
    for(unsigned i=0;i<FILE_FIFO/2;i++) file_fifo()[file_w++]=1234;
    int32_t out[512]={0};
    capture_source(out,256,0); assert(out[0]==1234 && history_w==128);
    while(file_r<file_w) capture_source(out,256,0);
    unsigned end=history_w; capture_source(out,256,0); capture_source(out,256,0);
    assert(history_w==end && stream_gaps==1);
    file_fifo()[file_w++&(FILE_FIFO-1)]=456;
    capture_source(out,256,0); assert(history_w==end);
    for(unsigned i=1;i<FILE_FIFO/2;i++) file_fifo()[file_w++&(FILE_FIFO-1)]=456;
    capture_source(out,256,1); assert(history_w==end);
    capture_source(out,256,0); assert(history()[end]==456 && history_w==end+128);
    puts("Stream prefill, starvation without lost history, recovery and freeze OK");
}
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
    par[P_MOTORE]=MO_CLASSICO; par[P_SCAN]=100;
    par[P_FREEZE]=1;engine_update(); note_on(60,110); render_block();
    unsigned internal=ghead, external=external_ghead, position=history_w;
    int16_t saved[HISTORY];memcpy(saved,history(),sizeof saved);
    for(unsigned j=0;j<180;j++){int32_t out[512]={0}; app_audio(out,256);}
    assert(ghead==internal && external!=external_ghead);
    assert(history_w==position && !memcmp(saved,history(),sizeof saved));
    {   /* 1.9.4: SELECT on another page moves the frozen live scan, 1% a step */
        unsigned snd=par[P_SND]; page=PG_STR;
        uint32_t g=external_ghead, h=voice[0].external_head;
        select_turn(5);
        assert(external_ghead-g==5u*42949673u && voice[0].external_head-h==5u*42949673u);
        assert(!memcmp(lmsg,"SCAN FREEZE",11) && par[P_SND]==snd);
        select_turn(-5); assert(external_ghead==g && ext_ofs==0);
        select_turn(10); note_off(60); par[P_RETRIG]=1; engine_update(); note_on(60,110); render_block();
        { unsigned v, held=0; for (v=0;v<NV;++v) if (voice[v].gate) { held=1;
            assert(voice[v].external_head-ext_ofs==(uint32_t)eng.scan_ph*256u); }   /* RETRIG: a new note from the hand's point */
          assert(held); }
        par[P_RETRIG]=0; engine_update(); select_turn(-10);
        par[P_FREEZE]=0; engine_update(); g=external_ghead;
        select_turn(3); assert(!strcmp(lmsg,"SELECT: SCAN IN FREEZE") && external_ghead==g);
        unsigned layer=source_layer; source_layer=0;
        select_turn(1); assert(!strcmp(lmsg,"NESSUNO STRATO ESTERNO"));
        source_layer=layer; par[P_FREEZE]=1; engine_update();
        note_off(60); for (unsigned j=0;j<2000;j++) render_block();
        for (unsigned v=0;v<NV;++v) assert(!voice[v].active);
        note_on(60,110);
        puts("SELECT: frozen live scan by hand (also RETRIG), messages without freeze or layer OK");
    }
    par[P_FREEZE]=0;engine_update();int32_t out[512]={0};app_audio(out,256);assert(history_w!=position);
    source_knob(1,1);assert(lay[0].snd!=EXT_SOUND && lay[1].snd==EXT_SOUND);
    source_change(0);assert(lay[1].snd!=EXT_SOUND);
    select_turn(1); assert(!strcmp(lmsg,"NESSUNA SORGENTE ESTERNA"));
    puts("Freeze, live resume, routing and release OK");
    check_file();
}
