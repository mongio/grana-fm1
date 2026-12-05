/* SPDX-License-Identifier: GPL-3.0-only */
static unsigned adjusted(unsigned value, int delta, unsigned maximum)
{
    int next=(int)value+delta;
    return next<0 ? 0 : (unsigned)next>maximum ? maximum : (unsigned)next;
}
#if defined(GRANA_USB_HW) || defined(GRANA_TEST_DISK)
#include "sample_pages.h"
#endif
#ifdef GRANA_USB_HW
static const char *file_message;
static unsigned storage_peak_ms;
static unsigned pick_on, pick_ms, pick_index;
static FileEntry pick_entry;
static void file_disconnect(void)
{
    pick_on=0; sample_clear(); playing=(Wave){0}; current_name[0]=0; browsing=0;
    recording=0; file_w=file_r=0; disk_online=0; uh.run=0; mic_info.stage=MIC_LOST; uh.fault=1;
    file_message="SUPPORTO SCOLLEGATO";
}
static void file_page(unsigned pg)
{
    list_page=pg;
    if (disk_list(pg)) file_disconnect();
}
#endif
#ifdef GRANA_USB_HW
static void file_start(const FileEntry *v, const Wave *candidate)
{
    recording=0; playing=*candidate; file_w=file_r=phase=0; file_sum=0;
    memcpy(current_name,v->name,sizeof current_name);
    stream_wait=1; stream_gaps=0; audio_peak_ticks=storage_peak_ms=0; reset_wave_chain();
    if (source_mode==SOURCE_FILE) { sample_clear(); sample_queue(0); }
    else source_reset();
    recording=1;
}
/* 1.9.4: SELECT on the other pages. The next (or previous) WAV of the folder
 * shows at once in the strip; it starts when the knob rests (source_task). */
static void file_pick(int d)
{
    char t[16], *e;
    unsigned idx;
    Wave candidate;
    int r=next_wave(play_dir,play_root,pick_on ? pick_index : play_index,d,&idx,&candidate);
    if (r<0) { file_disconnect(); learn_say("SUPPORTO SCOLLEGATO",0); return; }
    if (r) { learn_say(wav_total ? "NESSUN WAV COMPATIBILE" : "CARTELLA VUOTA",0); return; }
    pick_entry=walk_found; pick_index=idx; pick_on=1; pick_ms=fm1_ms;
    e=cat(t,"FILE "); fmt_u(e,idx+1); while (*e) ++e;
    *e++='/'; fmt_u(e,wav_total); while (*e) ++e; *e++=' '; *e=0;
    learn_say(t,pick_entry.name);
}
static void file_pick_task(void)
{
    Wave candidate;
    if (!pick_on || fm1_ms-pick_ms<300u) return;
    pick_on=0;
    if (open_wave(&pick_entry,&candidate)) { learn_say("WAV NON COMPATIBILE",0); return; }
    if (par[P_FREEZE]) param_change(P_FREEZE,-1);     /* a new file: the freeze lets go */
    play_index=pick_index;
    file_start(&pick_entry,&candidate);
    dirty_cells=15;
}
#endif
/* 1.9.4: the live scan inside the frozen window, moved by hand (1% a step).
 * New notes start from it too, also with RETRIG. */
static void ext_nudge(int d)
{
    uint32_t s=(uint32_t)d*42949673u;
#ifdef GRANA_USB_HW
    uint32_t flags=irq_save();
#endif
    ext_ofs+=s; external_ghead+=s;
    for (unsigned v=0; v<NV; ++v) voice[v].external_head+=s;
#ifdef GRANA_USB_HW
    irq_restore(flags);
#endif
}
/* 1.9.4: the SELECT knob outside the SORGENTE page (REC and LEARN aside). */
static void source_select(int d);
static void select_turn(int d)
{
    char t[32], *e;
    if (source_mode==SOURCE_OFF) { learn_say("NESSUNA SORGENTE ESTERNA",0); return; }
    if (!source_layer) { learn_say("NESSUNO STRATO ESTERNO",0); return; }
    unsigned sel_page=page==PG_MOTO || page==PG_MOTO2;
    if (source_mode<SOURCE_FILE || (source_mode==SOURCE_FLOW && sel_page && eng.freeze)) {
        if (!eng.freeze) { learn_say("SELECT: SCAN IN FREEZE",0); return; }
        ext_nudge(d);
        e=cat(t,"SCAN FREEZE "); fmt_u(e,(external_ghead>>24)*100u>>8); while (*e) ++e; cat(e,"%");
        learn_say(t,0);
        return;
    }
#ifdef GRANA_USB_HW
    if (!disk_online) { learn_say("ATTESA DISCO USB",0); return; }
    if (!playing.stride) { learn_say("SCEGLI UN WAV IN SORGENTE",0); return; }
    if (!sel_page) { file_pick(d); return; }
    source_select(d);                   /* SEL: the sections, as on the SORGENTE page */
    if (source_mode==SOURCE_FILE) {
        unsigned pg=sample_explicit ? sample_request : sample_page;
        e=cat(t,"SEZIONE "); fmt_u(e,pg+1); while (*e) ++e; e=cat(e," / "); fmt_u(e,page_last()+1);
    } else {
        e=cat(t,"POSIZIONE "); fmt_u(e,(playing.pos-playing.begin)/playing.stride/playing.rate);
        while (*e) ++e; e=cat(e," / "); fmt_u(e,(playing.end-playing.begin)/playing.stride/playing.rate);
        while (*e) ++e; cat(e," S");
    }
    learn_say(t,0);
#else
    learn_say("NESSUNA SORGENTE ESTERNA",0);
#endif
}
static void source_change(unsigned next)
{
    if (next==source_mode) return;
    recording=0;
#ifdef GRANA_USB_HW
    sample_clear(); audio_peak_ticks=storage_peak_ms=0; stream_wait=1; stream_gaps=0;
    if (uh.on) { usb_host_switch(0); usb_host_task(fm1_ms); }
    disk_mode=next>=SOURCE_FILE;
    if (next==SOURCE_PHONE) uo.go=0;
    usb_host_switch(next==SOURCE_MIC || next>=SOURCE_FILE);
    playing=(Wave){0}; current_name[0]=0; file_message=0; us_err=0; pick_on=0;
    file_w=file_r=phase=0; file_sum=0;
#endif
    browsing=0; source_meter=0;
    /* Remove any old external grains before reclaiming or clearing their RAM. */
    unsigned layer=source_layer; source_layer=0; source_mode=next;
    layers_sync(0);
    if (next) source_reset();
    source_layer=layer;
    if (next && layer) layers_sync(0);
    recording=next!=SOURCE_OFF;
}
static void source_task(void)
{
#ifdef GRANA_USB_HW
    static unsigned session,last_ping;
    if (source_mode<SOURCE_FILE || !disk_online) return;
    if (session!=disk_session) {
        sample_clear(); session=disk_session;
        path[0]=us_root; depth=list_page=file_cursor=0; browsing=0;
        playing=(Wave){0}; current_name[0]=0; file_message=0; pick_on=0;
    }
    file_pick_task();
    unsigned start=fm1_ticks();
    if (source_mode==SOURCE_FILE && playing.stride) {
        if (sample_task()) file_disconnect();
    } else if (playing.stride && !eng.freeze && file_w-file_r<FILE_FIFO-1) {
        last_ping=fm1_ms;
        if (pump_file()) file_disconnect();
    } else if (fm1_ms-last_ping>=1000) {
        uint8_t ready[6]={0}; last_ping=fm1_ms;
        if (us_scsi(ready,6,0,0)) file_disconnect();
        return;
    }
    unsigned elapsed=(fm1_ticks()-start)/(1000u*FM1_TICKS_PER_US);
    if (elapsed>storage_peak_ms) storage_peak_ms=elapsed;
#endif
}
static void source_knob(unsigned k,int d)
{
    if (!k) source_change(adjusted(source_mode,d,SOURCE_FLOW));
    else if (k==1) { source_layer=adjusted(source_layer,d,NL); layers_sync(0); }
    else if (k==2) source_gain=adjusted(source_gain,d,200);
    else if (source_mode==SOURCE_FILE) sample_auto=adjusted(sample_auto,d,1);
    else source_monitor=adjusted(source_monitor,d,100);
    dirty_cells=15;
}
/* ESTERNA follows the last bank entry on each STRATI knob. Turning left
 * restores that layer's own sample. Only one layer can own the external slot. */
static int source_slot_knob(unsigned layer,int delta)
{
    unsigned last=layer?nsnd:nsounds()-1;
    if (source_layer==layer+1) {
        if (delta<0) source_layer=0;
    } else if (delta>0 && par[P_SND+layer]==last) source_layer=layer+1;
    else return 0;
    layers_sync(0);
    dirty_cells=15;
    return 1;
}
static void source_select(int d)
{
#ifdef GRANA_USB_HW
    if (source_mode<SOURCE_FILE || !disk_online) return;
    if (browsing) {
        while (d>0) {
            if (file_cursor+1<listed && file_cursor<4) ++file_cursor;
            else if (listed==6) { file_page(list_page+1); file_cursor=0; }
            else break;
            --d;
        }
        while (d<0) {
            if (file_cursor) --file_cursor;
            else if (list_page) { file_page(list_page-1); file_cursor=4; }
            else break;
            ++d;
        }
    } else if (playing.stride && source_mode==SOURCE_FILE) {
        unsigned page=sample_explicit ? sample_request : sample_page;
        sample_queue(adjusted(page,d,page_last()));
    } else if (playing.stride && !eng.freeze) {
        unsigned frames=(playing.end-playing.begin)/playing.stride;
        unsigned pos=(playing.pos-playing.begin)/playing.stride;
        unsigned percent=adjusted((unsigned)(((uint64_t)pos*100)/frames),d,99);
        stream_wait=1; seek_file(2*percent);
    }
#else
    (void)d;
#endif
}
static void source_buttons(uint32_t *down,uint32_t *up)
{
    unsigned sel=1u<<BTN_SEL, home=1u<<BTN_HOME;
    *down &= ~sel;
    if (*up & sel) {
        *up &= ~sel;
#ifdef GRANA_USB_HW
        if (source_mode>=SOURCE_FILE && disk_online) {
            file_message=0;
            if (!browsing) { browsing=1; file_cursor=0; file_page(0); }
            else if (file_cursor<listed) {
                FileEntry *v=&entries[file_cursor];
                if (v->folder) {
                    if (depth+1<sizeof path/sizeof *path) { path[++depth]=v->first; file_cursor=0; file_page(0); }
                    else file_message="CARTELLA TROPPO PROFONDA";
                } else {
                    Wave candidate;
                    if (open_wave(v,&candidate)) file_message="WAV NON COMPATIBILE";
                    else {
                        FileEntry chosen=*v;
                        /* 1.9.4: SELECT's quick change goes on from this WAV's folder. */
                        play_dir=path[depth]; play_root=fat16 && depth==0; play_index=0;
                        int found=disk_nth_wav(play_dir,play_root,0,chosen.first);
                        if (found<0) { file_disconnect(); return; }
                        if (!found) play_index=walk_want;
                        pick_on=0;
                        file_start(&chosen,&candidate);
                        browsing=0;
                    }
                }
            }
        } else
#endif
        if (source_mode==SOURCE_PHONE || source_mode==SOURCE_MIC) param_change(P_FREEZE,par[P_FREEZE] ? -1 : 1);
    }
    if (browsing) {
        *down &= ~home;
        if (*up & home) {
            *up &= ~home;
#ifdef GRANA_USB_HW
            file_message=0;
            if (depth) { --depth; file_cursor=0; file_page(0); } else browsing=0;
#endif
        }
    }
}
static void source_cell(unsigned k)
{
    static const char *const labels[]={"TIPO","STRATO","INGRESSO","MONITOR"};
    char buf[12]; const char *value=buf;
    if (!k) value=source_names[source_mode];
    else if (k==3 && source_mode==SOURCE_FILE) value=sample_auto?"AVANZA":"RIPETI";
    else if (k==1 && !source_layer) value="NESSUNO";
    else { fmt_u(buf,k==1?source_layer:k==2?source_gain:source_monitor); if (k>=2) { char *e=buf; while (*e) ++e; cat(e,"%"); } }
    knob_cell(k,k==3 && source_mode==SOURCE_FILE ? "SEZIONI" : labels[k],value,-1,-1,0,0,C_WHITE);
}
static void source_display(void)
{
    const char *line[6]={"","","","","",""};
    unsigned mark=9;
#ifdef GRANA_USB_HW
    char position_text[36], status_text[36], peak_text[36];
    if (source_mode && !browsing) {
        char *end=cat(peak_text,"AUDIO ");
        fmt_u(end,audio_peak_ticks/((HALF_FRAMES*10000u/441u)*FM1_TICKS_PER_US/100u));
        while (*end) ++end; end=cat(end,"%");
        if (source_mode>=SOURCE_FILE) {
            end=cat(end,"  SD "); fmt_u(end,storage_peak_ms);
            while (*end) ++end; cat(end," ms");
        }
        line[5]=peak_text;
    }
#endif
    line[0]=source_names[source_mode];
    line[1]=source_layer ? "STRATO ASSEGNATO" : "SCEGLI STRATO CON K2";
#ifdef GRANA_USB_HW
    if (source_mode>=SOURCE_FILE) {
        line[0]=disk_online ? (current_name[0]?current_name:"SUPPORTO PRONTO") : (us_err?us_err:"ATTESA DISCO USB");
        line[2]="SEL: APRI CARTELLE";
        if (playing.stride) {
            if (source_mode==SOURCE_FILE) {
                unsigned page=sample_explicit?sample_request:sample_page;
                char *p=cat(position_text,"SEZ. ");
                fmt_u(p,page+1); while (*p) ++p; p=cat(p," / "); fmt_u(p,page_last()+1);
                line[4]=sample_explicit ? "CARICO SEZIONE" : par[P_FREEZE] ? "FREEZE + SCAN" : "CAMPIONE IN RAM";
            } else {
                char *p=cat(position_text,"SELECT ");
                fmt_u(p,(playing.pos-playing.begin)/playing.stride/playing.rate);
                while (*p) ++p; p=cat(p," / ");
                fmt_u(p,(playing.end-playing.begin)/playing.stride/playing.rate);
                while (*p) ++p; cat(p," S");
                p=cat(status_text,par[P_FREEZE]?"FREEZE   VUOTI ":"FLUSSO   VUOTI ");
                fmt_u(p,stream_gaps); line[4]=status_text;
            }
            line[3]=position_text;
        }
        if (browsing) {
            for (unsigned i=0;i<5;++i) line[i]=i<listed ? entries[i].name : "";
            if (!listed) line[0]="CARTELLA VUOTA";
            mark=file_cursor; line[5]="SEL: APRI   HOME: INDIETRO";
        }
        if (file_message) line[5]=file_message;
    } else if (source_mode==SOURCE_MIC) line[0]=uh.run ? mic_info.product[0]?mic_info.product:"MIC USB PRONTO" : "ATTESA MICROFONO";
    else if (source_mode==SOURCE_PHONE) line[0]=uo.alt ? "TEL/PC IN PLAY" : "ATTESA AUDIO TEL/PC";
#else
    if (source_mode) line[2]="USB FISICA SULL'FM-1";
#endif
    if (source_mode==SOURCE_PHONE || source_mode==SOURCE_MIC) line[4]=par[P_FREEZE]?"FREEZE   SEL: LIVE":"LIVE   SEL: FREEZE";
    for (unsigned half=0;half<2;++half) {
        cv_begin(240,60,C_BLACK);
        for (unsigned k=0;k<3;++k) {
            unsigned i=3*half+k;
            if (mark==i) cv_rect(0,k*20,3,17,C_ACC);
#ifdef GRANA_USB_HW
            if (browsing && i<5 && i<listed && entries[i].folder) cv_text(6,k*20,&FONT_S,"/",C_ACC);
#endif
            cv_text(14,k*20,&FONT_S,line[i],mark==i||!i?C_WHITE:C_LAB);
        }
        if (half && !browsing && source_mode!=SOURCE_OFF) cv_rect(5,57,source_meter*230/32768,3,C_ACC);
        cv_blit(0,WAV_Y+60*half);
    }
}
