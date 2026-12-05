/* SPDX-License-Identifier: GPL-3.0-only */
/* Synthetic fragmented FAT volume. The disk, directory, WAV and stream readers
 * are the production code. Only READ(10) and the unused physical SIE are mocked. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
enum { S_INDEX,S_TXCSR1,S_RXCSR1,S_RXCOUNT1,S_FADDR,S_TXMAXP,S_TXCSR2,S_RXMAXP,S_RXCSR2 };
#define FM1_TICKS_PER_US 24
#define RING_PUBLISH() ((void)0)
static uint32_t fm1_ticks(void){return 0;}
#define fm1_wdt_feed() ((void)0)
#define sie_rd(r) 0u
#define sie_wr(r,v) ((void)0)
#define fm1_usb_ep_send(...) ((void)0)
#define fm1_usb_rx_sync() ((void)0)
#define uh_ctl(...) 0
#define fm1_usb_ep_txbuf(...) ((void)0)
#define fm1_usb_ep_rxbuf(...) ((void)0)
#define fm1_usb_ep_enable(...) ((void)0)
#define uh_wait(...) ((void)0)
static int image_read(uint32_t,uint8_t *);
#define US_TEST_READ image_read
#include "../firmware/src/extusb/disk.h"
static uint8_t blocks[4096];
static uint8_t *wave_blocks(void) { return blocks; }
#include "../firmware/src/extusb/files.h"
static int16_t fifo[FILE_FIFO];
static int16_t *file_fifo(void){return fifo;}
static uint32_t test16, offset, sectors, fat_size, rootsec, datasec, file_size, rate, bits, channels;
static unsigned reads, more_files;
static int peak_test;
static int fixture_sample(unsigned frame, unsigned channel)
{
    if (peak_test) {
        const int levels[]={-32768, 0, 32767};
        return levels[(frame/256)%3];
    }
    return 1024+(int)(frame/4096)+(int)channel*2048;
}
static int expected_sample(unsigned frame, unsigned channel)
{
    int sample=fixture_sample(frame,channel);
    return bits==8 ? (sample & ~255) : sample;
}
static void le(uint8_t *d,unsigned n,uint32_t v){while(n--){*d++=v; v>>=8;}}
static uint32_t chain(unsigned index){return 5+index*2;}
static int image_read(uint32_t lba,uint8_t *b)
{
    ++reads; memset(b,0,512);
    if (!lba && offset) { le(b+454,4,offset);return 0; }
    if(lba<offset || lba-offset>=sectors) return -1;
    lba-=offset;
    if (!lba) {
        le(b+11,2,512); b[13]=1; b[14]=1;b[16]=1; le(b+32,4,sectors);
        if(test16){le(b+17,2,16);le(b+22,2,fat_size);}
        else {le(b+36,4,fat_size);le(b+44,4,2);}
    } else if(lba<=fat_size){
        unsigned width=test16?2:4;
        for(unsigned j=0;j<512;j+=width){
            unsigned c=((lba-1)*512+j)/width, next=0;
            if(c==2||c==3) next=~0u;
            if(c>=5 && c%2) next=(c-5)/2+1<(file_size+511)/512 ? c+2:~0u;
            le(b+j,width,next);
        }
    } else if(lba==rootsec) {
        memcpy(b,"ZOOM       ",11); b[11]=16; le(b+26,2,3);
    } else if(lba==datasec+1) {
        memcpy(b,"TEST    WAV",11); le(b+26,2,5);le(b+28,4,file_size);
        if (more_files) {       /* 1.9.4: a folder, a text, a WAV that isn't, another WAV */
            memcpy(b+32,"SUB        ",11); b[32+11]=16; le(b+32+26,2,3);
            memcpy(b+64,"NOTE    TXT",11); le(b+64+26,2,5); le(b+64+28,4,file_size);
            memcpy(b+96,"BAD     WAV",11); le(b+96+26,2,3); le(b+96+28,4,512);
            memcpy(b+128,"TEST2   WAV",11); le(b+128+26,2,5); le(b+128+28,4,file_size);
        }
    } else {
        unsigned c=lba-datasec+2;
        if(c<5 || !(c%2))return -1;
        unsigned start=(c-5)/2*512;
        uint8_t h[44]={0}; memcpy(h,"RIFF",4);le(h+4,4,file_size-8);memcpy(h+8,"WAVEfmt ",8);
        le(h+16,4,16);le(h+20,2,1);le(h+22,2,channels);le(h+24,4,rate);
        unsigned stride=channels*bits/8;
        le(h+28,4,rate*stride);le(h+32,2,stride);le(h+34,2,bits);memcpy(h+36,"data",4);le(h+40,4,file_size-44);
        for(unsigned i=0;i<512;i++){
            unsigned at=start+i;
            if(at<44){b[i]=h[at];continue;}
            unsigned frame=(at-44)/stride, byte=(at-44)%stride, ch=byte/(bits/8);
            int32_t sample=fixture_sample(frame,ch);
            if (bits==8) { b[i]=(uint8_t)((sample+32768)/256); continue; }
            b[i]=(uint32_t)(sample*(bits==24?256:1))>>(8*(byte%(bits/8)));
        }
    }
    return 0;
}
static void check(unsigned small,unsigned hz,unsigned depth_bits,unsigned ch)
{
    test16=small; rate=hz;bits=depth_bits;channels=ch;offset=small?0:2048;
    sectors=small?60000:100000;fat_size=small?240:790;
    rootsec=1+fat_size;datasec=rootsec+(small?1:0);
    file_size=44+2400000*ch*(bits/8);
    us_lba=~0u;depth=0;assert(!disk_volume());path[0]=us_root;
    assert(!disk_list(0)&&listed==1&&entries[0].folder);path[++depth]=entries[0].first;
    assert(!disk_list(0)&&listed==1&&!strcmp(entries[0].name,"TEST.WAV"));
    assert(!open_wave(&entries[0],&playing)); reset_wave_chain(); phase=file_sum=file_r=file_w=0;
    for(unsigned i=0;i<120;++i){
        assert(!pump_file()); assert(file_w>file_r);
        int v=fifo[file_r&(FILE_FIFO-1)]; assert(v>=1024+(ch-1)*1024 && v<1124+(ch-1)*1024);
        file_r=file_w;
    }
    playing.pos=playing.begin+2000000*playing.stride;phase=file_sum=0;
    unsigned loops=0;
    while(file_w==file_r && loops++<5000) assert(!pump_file());
    assert(file_w>file_r && fifo[file_r&(FILE_FIFO-1)]==expected_sample(2000000,0)+(ch-1)*1024);
    int16_t page[16384];
    for(unsigned section=0;section<3;++section) {
        page_begin(section);
        int n=0;
        for(unsigned j=0;j<8000 && !n;++j) { n=page_fill(page); assert(n>=0); }
        assert(n==16170 && page[n]==page[0]);
        unsigned start=page_inputs()*section;
        assert(page[0]==expected_sample(start,0)+(ch-1)*1024);
    }
    unsigned saved_end=playing.end;
    playing.end=playing.begin+playing.stride;
    page_begin(0);
    int tail=0;
    for(unsigned j=0;j<10 && !tail;++j) tail=page_fill(page);
    assert(tail==64 && page[0]==expected_sample(0,0)+(ch-1)*1024 && page[64]==page[0]);
    playing.end=saved_end;
    if (hz==96000) {
        peak_test=1; us_lba=~0u; phase=file_sum=file_r=file_w=0;
        assert(!open_wave(&entries[0],&playing)); assert(!pump_file());
        assert(file_w==768*22050u/96000);
        for(unsigned j=0;j<3;++j) {
            unsigned output=(j*256+64)*22050u/96000;
            assert(fifo[output]==expected_sample(j*256+64,0));
        }
        peak_test=0;
    }
    printf("FAT%u %u Hz %u-bit x%u, seek frame 2000000 OK\n",small?16:32,hz,depth_bits,ch);
}
static void check_folder(void)
{
    /* 1.9.4: SELECT's quick change: WAVs only, the unreadable one skipped, round the folder. */
    check(0,22050,16,1); more_files=1; us_lba=~0u;
    uint32_t dir=path[depth]; unsigned idx=99; Wave w;
    assert(!disk_list(0) && listed==4);                       /* the browser: TEST, SUB/, BAD, TEST2 */
    assert(!disk_nth_wav(dir,0,0,5) && walk_want==0 && wav_total==3);
    assert(disk_nth_wav(dir,0,0,77)==1);
    assert(!disk_nth_wav(dir,0,2,0) && !strcmp(walk_found.name,"TEST2.WAV"));
    assert(!next_wave(dir,0,0,1,&idx,&w) && idx==2 && !strcmp(walk_found.name,"TEST2.WAV"));   /* BAD skipped */
    assert(!next_wave(dir,0,2,1,&idx,&w) && idx==0);          /* past the last: the first */
    assert(!next_wave(dir,0,0,-1,&idx,&w) && idx==2);         /* before the first: the last */
    assert(!next_wave(dir,0,2,-1,&idx,&w) && idx==0);         /* BAD skipped going back */
    assert(!next_wave(dir,0,0,3,&idx,&w) && idx==0);          /* three steps: round */
    assert(w.stride==2 && w.rate==22050);
    more_files=0;
    printf("Folder: 3 WAV, folder and text left out, unreadable WAV skipped, wrap both ways OK\n");
}
int main(void)
{
    unsigned rates[]={11025,22050,44100,48000,96000};
    for(unsigned f=0;f<2;f++) for(unsigned i=0;i<sizeof rates/sizeof *rates;i++)
        for(unsigned bits=8;bits<=24;bits+=8) for(unsigned c=1;c<=2;c++) check(f,rates[i],bits,c);
    check_folder();
    us_spc=8; cache_count=0;
    /* Use the synthetic boot and FAT sectors as a range with known contents. */
    us_data=offset;
    Wave w={.cluster=2,.rate=96000,.end=9*512};
    unsigned start_reads=reads;
    const uint8_t *first=wave_sector(&w,0);
    assert(first && first[12]==2 && reads==start_reads+8);
    w.pos=512; assert(wave_sector(&w,1) && reads==start_reads+8);
    w.cluster=3; w.pos=8*512;
    assert(wave_sector(&w,0) && reads==start_reads+9);
    return 0;
}
