/* SPDX-License-Identifier: GPL-3.0-only */
/* All directory, FAT and WAV access happens on the foreground thread. */
typedef struct { char name[25]; uint32_t first, size; uint8_t folder; } FileEntry;
static FileEntry entries[6];
static uint32_t path[12], depth, list_page, listed, file_cursor, browsing;
static char current_name[25];
/* Walk a directory: visit() sees every folder and WAV entry in order and
 * returns nonzero to stop. 1 = stopped, 0 = end of the directory, -1 = error. */
static int disk_walk(uint32_t c, int root, int (*visit)(const FileEntry *))
{
    char name[25]={0};
    FileEntry v;
    for (uint32_t hops=0; hops<cluster_limit; ++hops) {
        if (!root && (c<2 || c>=cluster_limit)) break;
        uint32_t lba=root ? root_sector : disk_lba(c), sectors=root ? root_sectors : us_spc;
        for (unsigned s=0; s<sectors; ++s) {
            if (us_read(lba+s)) return -1;
            for (unsigned j=0; j<512; j+=32) {
                const uint8_t *e=us_sec+j;
                if (!e[0]) return 0;
                if (e[0]==0xe5) { name[0]=0; continue; }
                if (e[11]==15) {
                    static const uint8_t off[]={1,3,5,7,9,14,16,18,20,22,24,28,30};
                    if (e[0]&64) memset(name,0,sizeof name);
                    for (unsigned k=0;k<13;++k) {
                        unsigned i=((e[0]&31u)-1)*13+k, ch=us_le(e+off[k],2);
                        if (i<24) name[i]=ch==0xffff ? 0 : ch<127 ? (char)ch : '?';
                    }
                    continue;
                }
                if (!(e[11]&14) && e[0]!='.' && name[0]!='.' && ((e[11]&16)||!memcmp(e+8,"WAV",3))) {
                    memset(&v,0,sizeof v);
                    if (name[0]) memcpy(v.name,name,25);
                    else {
                        unsigned n=0;
                        for (unsigned k=0;k<8 && e[k]!=' ';++k) v.name[n++]=e[k];
                        if (e[8]!=' ') v.name[n++]='.';
                        for (unsigned k=8;k<11 && e[k]!=' ';++k) v.name[n++]=e[k];
                        v.name[n]=0;
                    }
                    v.folder=(e[11]&16)!=0;
                    v.first=(fat16 ? 0 : (us_le(e+20,2)&4095u)<<16) | us_le(e+26,2);
                    v.size=us_le(e+28,4);
                    if (visit(&v)) return 1;
                }
                name[0]=0;
            }
        }
        if (root) break;
        uint32_t next=disk_next(c);
        if (!next || next==c) return -1;
        c=next;
        /* Bound a corrupt directory even if its cluster chain cycles. */
        if (hops>=4095) return -1;
    }
    return 0;
}
static uint32_t walk_skip, walk_seen;
static int list_visit(const FileEntry *v)
{
    if (walk_seen++<walk_skip) return 0;
    entries[listed++]=*v;
    return listed==6;
}
static int disk_list(uint32_t page_no)
{
    listed=0; walk_seen=0; walk_skip=page_no*5;
    return disk_walk(path[depth],fat16 && depth==0,list_visit)<0 ? -1 : 0;
}
/* 1.9.4: the folder of the WAV in use, for SELECT's quick change. Only the
 * WAV entries count (folders are skipped): index 0..wav_total-1. */
static uint32_t play_dir, play_root, play_index, wav_total, walk_want, walk_first, walk_hit;
static FileEntry walk_found;
static int nth_visit(const FileEntry *v)
{
    if (v->folder) return 0;
    if (!walk_hit && (walk_first ? v->first==walk_first : wav_total==walk_want)) {
        walk_found=*v; walk_want=wav_total; walk_hit=1;
    }
    ++wav_total;
    return 0;
}
/* Counts the folder's WAVs (wav_total) and finds one: the n-th, or with
 * first != 0 the one starting at that cluster. Its index ends in walk_want.
 * 0 = found, 1 = not there, -1 = disk error. */
static int disk_nth_wav(uint32_t dir, uint32_t root, uint32_t n, uint32_t first)
{
    wav_total=walk_hit=0; walk_want=n; walk_first=first;
    if (disk_walk(dir,(int)root,nth_visit)<0) return -1;
    return walk_hit ? 0 : 1;
}
typedef struct { uint32_t first, cluster, index, size, pos, begin, end, rate, stride, channels, bits; } Wave;
static Wave playing;
static uint32_t phase;
static int32_t file_sum;
/* Only PCM payload uses read-ahead. Directory/FAT reads have their own cache.
 * Never cross a FAT cluster or read a sector beyond the WAV payload. */
static unsigned cache_lba, cache_count;
static const uint8_t *wave_sector(Wave *w, unsigned sector)
{
    unsigned lba=disk_lba(w->cluster)+sector;
    if (!w->end)
        return us_read(lba) ? 0 : us_sec;
    if (lba-cache_lba>=cache_count) {
        unsigned count=us_spc-sector;
        unsigned sectors_left=1u+((w->end-1u)/512u-w->pos/512u);
        if (count>8) count=8;
        if (count>sectors_left) count=sectors_left;
        cache_count=0;
        if (disk_read_sectors(lba,count,wave_blocks())) return 0;
        cache_lba=lba; cache_count=count;
    }
    return wave_blocks()+512u*(lba-cache_lba);
}
/* Sparse FAT checkpoints keep backwards page changes from walking all the
 * way from the beginning of a long recording. Only the active WAV uses them. */
#ifndef POOL
#define POOL
#endif
static uint32_t wave_fat[128] POOL;
static unsigned fat_shift, fat_marks;
static void reset_wave_chain(void)
{
    unsigned clusters=(playing.size-1u)/(512u*us_spc)+1u;
    fat_shift=0;
    while ((clusters>>fat_shift)>=128u) ++fat_shift;
    wave_fat[0]=playing.first; fat_marks=1;
}
static void wave_link(Wave *w)
{
    w->cluster=disk_next(w->cluster); ++w->index;
    if (w==&playing && fat_marks && w->index==(fat_marks<<fat_shift) && fat_marks<128 &&
        w->cluster>=2 && w->cluster<cluster_limit) wave_fat[fat_marks++]=w->cluster;
}
static int span(Wave *w, uint8_t *dst, unsigned n)
{
    if (w->pos>w->size || n>w->size-w->pos) return -1;
    while (n) {
        uint32_t bytes=512u*us_spc, target=w->pos/bytes;
        if (target<w->index) { w->cluster=w->first; w->index=0; }
        while (w->index<target && w->cluster>=2 && w->cluster<cluster_limit) {
            wave_link(w);
        }
        if (w->cluster<2 || w->cluster>=cluster_limit) return -1;
        const uint8_t *sector=wave_sector(w,(w->pos/512)%us_spc);
        if (!sector) return -1;
        unsigned index=w->pos&511, take=512-index;
        if (take>n) take=n;
        memcpy(dst,sector+index,take);
        w->pos+=take; dst+=take; n-=take;
    }
    return 0;
}
/* PCM8 uses unsigned bytes with silence at 128. Wider PCM is little-endian signed. */
static int16_t wav_sample(const uint8_t *p, unsigned width)
{
    if (width==1) return ((int32_t)p[0]-128)*256;
    return (int16_t)us_le(p+width-2,2);
}
static int open_wave(const FileEntry *e, Wave *w)
{
    uint8_t h[16];
    cache_count=0;
    *w=(Wave){.first=e->first,.cluster=e->first,.size=e->size};
    if (span(w,h,12)||memcmp(h,"RIFF",4)||memcmp(h+8,"WAVE",4)) return -1;
    if (us_le(h+4,4)<4 || us_le(h+4,4)>w->size-8) return -1;
    w->size=8+us_le(h+4,4);
    while (w->size-w->pos>=8) {
        if (span(w,h,8)) return -1;
        uint32_t n=us_le(h+4,4), pos=w->pos;
        if (n>w->size-pos) return -1;
        if (!memcmp(h,"fmt ",4)) {
            if (n<16 || span(w,h,16) || us_le(h,2)!=1) return -1;
            w->channels=us_le(h+2,2); w->rate=us_le(h+4,4); w->stride=us_le(h+12,2); w->bits=us_le(h+14,2);
            if ((w->channels!=1 && w->channels!=2) || (w->bits!=8 && w->bits!=16 && w->bits!=24) ||
                w->stride!=w->channels*(w->bits/8) ||
                (w->rate!=11025 && w->rate!=22050 && w->rate!=44100 && w->rate!=48000 && w->rate!=96000)) return -1;
        } else if (!memcmp(h,"data",4)) {
            if (!w->stride || n<w->stride || n%w->stride) return -1;
            w->begin=pos; w->end=pos+n; return 0;
        }
        if ((n&1) && n==w->size-pos) return -1;
        w->pos=pos+n+(n&1);
    }
    return -1;
}
/* Produce engine-rate mono frames, restricted to short batches between screen updates. */
static volatile uint32_t file_w,file_r;
#define FILE_FIFO 4096u
static int16_t *file_fifo(void);
/* 0..200, as the POSIZIONE parameter. Round down to a whole source frame. */
static void seek_file(unsigned position)
{
    if (!playing.stride) return;
    unsigned last=(playing.end-playing.begin)/playing.stride-1;
    unsigned frame=(last/200)*position+(last%200)*position/200;
    playing.pos=playing.begin+frame*playing.stride;
    file_r=file_w; phase=0; file_sum=0;
}
static int pump_until(unsigned end, unsigned loop)
{
    uint8_t bytes[96*6];
    uint32_t w=file_w, space=FILE_FIFO-(w-file_r), budget=768;
    /* All supported rates share a 75 Hz divisor. The maximum integral of a
     * full-scale sample at 96 kHz is now 32768 * 1280, within signed 32 bits. */
    unsigned period=playing.rate/75u;
    if (playing.pos>=end) { if (!loop) return 0; playing.pos=playing.begin; }
    /* A seek across a long FAT chain yields back to the panel every 16 links. */
    unsigned target=playing.pos/(512u*us_spc);
    unsigned mark=target>>fat_shift;
    if (fat_marks && mark>=fat_marks) mark=fat_marks-1;
    if (fat_marks && (target<playing.index || (mark<<fat_shift)>playing.index)) {
        playing.cluster=wave_fat[mark]; playing.index=mark<<fat_shift;
    } else if (target<playing.index) { playing.cluster=playing.first; playing.index=0; }
    for (unsigned i=0;target>playing.index && i<16;++i) {
        wave_link(&playing);
        if (playing.cluster<2 || playing.cluster>=cluster_limit) return -1;
    }
    if (target!=playing.index) return 0;
    while (space>=2 && budget) {
        if (playing.pos==end) { if (!loop) break; playing.pos=playing.begin; }
        unsigned n=(end-playing.pos)/playing.stride;
        if (n>96) n=96;
        if (n>budget) n=budget;
        if (n>space/2) n=space/2;
        if (span(&playing,bytes,n*playing.stride)) return -1;
        budget-=n;
        for (unsigned i=0;i<n;++i) {
            unsigned width=playing.bits/8;
            uint8_t *p=bytes+i*playing.stride;
            int32_t sample=wav_sample(p,width);
            if (playing.channels==2) sample=(sample+wav_sample(p+width,width))/2;
            /* Integrate over an output frame. This averages adjacent high-rate frames
             * and keeps fractional timing across disk sectors and buffer boundaries. */
            if (period==294) { file_fifo()[w++&(FILE_FIFO-1)]=(int16_t)sample; --space; continue; }
            if (period==588) {
                if (!phase) { file_sum=sample; phase=294; }
                else { file_fifo()[w++&(FILE_FIFO-1)]=(int16_t)((file_sum+sample)/2); --space; phase=0; file_sum=0; }
                continue;
            }
            unsigned remaining=22050u/75u;
            while (remaining) {
                unsigned units=period-phase;
                if (units>remaining) units=remaining;
                file_sum+=sample*(int32_t)units;
                phase+=units; remaining-=units;
                if (phase==period) {
                    file_fifo()[w++&(FILE_FIFO-1)]=(int16_t)(file_sum/(int32_t)period);
                    --space; phase=0; file_sum=0;
                }
            }
        }
    }
    RING_PUBLISH(); file_w=w;
    return 0;
}

static int pump_file(void) { return pump_until(playing.end,1); }

/* 55/75 seconds: every supported PCM rate has whole input AND output frames
 * at each page boundary. Keep one guard frame per bank for interpolation. */
#define PAGE_TICKS 55u
static unsigned page_inputs(void) { return playing.rate/75u*PAGE_TICKS; }
static unsigned page_last(void)
{
    return ((playing.end-playing.begin)/playing.stride-1u)/page_inputs();
}
static unsigned page_end, page_filled, page_target;
static void page_begin(unsigned page)
{
    unsigned frames=(playing.end-playing.begin)/playing.stride;
    unsigned first=page*page_inputs(), count=frames-first;
    if (count>page_inputs()) count=page_inputs();
    playing.pos=playing.begin+first*playing.stride;
    page_end=playing.pos+count*playing.stride;
    page_target=page; page_filled=0;
    phase=0; file_sum=0; file_r=file_w;
}
/* Returns the playable length only after conversion is complete. */
static int page_fill(int16_t *dst)
{
    if (pump_until(page_end,0)) return -1;
    while (file_r!=file_w) dst[page_filled++]=file_fifo()[file_r++&(FILE_FIFO-1)];
    if (playing.pos<page_end) return 0;
    if (!page_filled && phase) dst[page_filled++]=(int16_t)(playing.rate==44100 ? file_sum : file_sum/(int32_t)phase);
    if (!page_filled) return -1;
    unsigned len=page_filled;
    while (page_filled<64) { dst[page_filled]=dst[page_filled%len]; ++page_filled; }
    dst[page_filled]=dst[0];
    return (int)page_filled;
}

/* 1.9.4: from WAV index base, d steps on (wrapping round the folder), then on
 * in the same direction past the WAVs that can't be read. 0 = found (*idx,
 * walk_found, *w), 1 = none readable or empty folder, -1 = disk error. */
static int next_wave(uint32_t dir, uint32_t root, unsigned base, int d, unsigned *idx, Wave *w)
{
    int r=disk_nth_wav(dir,root,~0u,0);
    if (r<0) return -1;
    unsigned total=wav_total, step=d<0 ? total-1u : 1u;
    if (!total) return 1;
    unsigned i=base%total, moves=(unsigned)(d<0 ? -d : d)%total;
    while (moves--) i=(i+step)%total;
    for (unsigned tries=0; tries<total; ++tries) {
        r=disk_nth_wav(dir,root,i,0);
        if (r<0) return -1;
        if (!r && !open_wave(&walk_found,w)) { *idx=i; wav_total=total; return 0; }
        i=(i+step)%total;
    }
    return 1;
}
