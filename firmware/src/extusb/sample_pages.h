/* SPDX-License-Identifier: GPL-3.0-only */
static unsigned cross_seen;
static void sample_queue(unsigned page)
{
    sample_request=page; sample_explicit=1; sample_loading=sample_ready=0;
}
static void sample_clear(void)
{
    sample_len=sample_loading=sample_ready=sample_explicit=0;
    sample_page=sample_request=0; cross_seen=sample_cross;
    if (source_layer && lay[source_layer-1].snd==EXT_SOUND && source_mode==SOURCE_FILE) {
        lay[source_layer-1].len=0; ++lay[source_layer-1].gen;
    }
}
static int sample_task(void)
{
    unsigned other=sample_bank^1u;
    unsigned automatic=sample_auto && !eng.freeze && eng.dir<2 && eng.scan_ph && source_layer;
    if (!sample_explicit) {
        if (!automatic || !page_last()) { cross_seen=sample_cross; return 0; }
        unsigned next=eng.dir ? (sample_page ? sample_page-1 : page_last()) :
                                (sample_page==page_last() ? 0 : sample_page+1);
        if (sample_request!=next) { sample_request=next; sample_loading=sample_ready=0; }
    }
    if (!sample_ready) {
        if (sample_used & (1u<<other)) return 0;
        if (!sample_loading) { page_begin(sample_request); sample_loading=1; }
        int len=page_fill(history()+other*HISTORY);
        if (len<0) return -1;
        if (!len) { cross_seen=sample_cross; return 0; }
        sample_ready=(unsigned)len;
    }
    if (!sample_explicit && cross_seen==sample_cross) return 0;
    /* Old grains retain their own bank and length until their envelope ends. */
    unsigned flags=irq_save();
    sample_bank=other; sample_len=sample_ready; sample_page=page_target;
    if (source_layer) {
        layer_t *ly=&lay[source_layer-1];
        if (ly->snd==EXT_SOUND) ly->full=ly->len=sample_len;
    }
    cross_seen=sample_cross;
    irq_restore(flags);
    engine_update();
    sample_loading=sample_ready=sample_explicit=0;
    return 0;
}
