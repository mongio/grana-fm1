/* SPDX-License-Identifier: GPL-3.0-only */
/* GRANA 1.9.5: the M-VAVE SMK-25 (the 8-pad one, "V2" on its label; the SMK-25 II's 16 pads too) as it comes from the
 * factory, over Bluetooth (MODO SMK-25, or AUTO with "SMK" in its name). Main loop only. As NeckarGanga 0.2's profile
 * (ng_prof.c), written for it with Mario (06/12): M-VAVE gives no table of the defaults, so the knobs are found as they
 * come - a block of eight CCs from the lowest seen (turn knob 1 first), absolute or relative told by the values, KNOB-B's
 * bank the same eight again -, the transport is MMC (F0 7F .. 06 cmd F7) or the SMK-25 II's SysEx (F0 35 59 10 id v F7).
 *   keys        notes, as any MIDI (channel 1)
 *   knobs 1-4   the page's four knobs; 5-8 POSIZIONE, AREA, DIMENSIONE, DENSITA' (as the SMC-Mixer's)
 *   pads A 1-8  (channel 10, notes 36-43) MUTE layers 1-4, FREEZE, DADO, DRONE (ULTIMA), HOLD
 *   pads B 1-8  (notes 44-51) the pages MOTO GRANI FORMA FILTRO NASTRO RIVERBERO LFO 1 SPECIALI (the SMC-Mixer's SELECT)
 *   pitch strip a bend of +-2 semitones on everything (not saved, not in the presets)
 *   mod strip   SCAN (CC 1)
 *   sustain     HOLD (CC 64, the pedal jack)
 *   transport   PLAY / STOP the sequencer, REC its recording, << >> the preset before / after
 * LEARN comes first: a learnt message does what LEARN says. */
static uint16_t smk_abs;                        /* the knobs known absolute */
static uint8_t smk_sx[8], smk_nsx, smk_base = 0xFF, smk_relc[16], smk_kv[16], smk_kseen[2];
static const uint8_t SMK_KN[4] = {P_POS, P_AREA, P_SIZE, P_DENS};
static const uint8_t SMK_PG[8] = {PG_MOTO, PG_GRANI, PG_FORMA, PG_FILT, PG_DLY, PG_RIV, PG_LFO1, PG_SPEC};
static void smk_fresh(void) { smk_abs = 0; smk_base = 0xFF; smk_nsx = 0; smk_kseen[0] = smk_kseen[1] = 0; }
static void smk_show(const char *who, uint32_t n, uint32_t p)   /* "KNOB 5 POSIZIONE 40%" on the strip */
{
    char v[24], t[40], *e = cat(t, who);
    fmt_u(e, n); while (*e) e++;
    *e++ = ' ';
    e = cat(e, pname_of(p));
    *e++ = ' ';
    *e = 0;
    value_text(p, v);
    learn_say(t, v);
}
static void smk_knob(uint32_t i, int32_t d, uint32_t v, uint32_t rel)
{
    uint32_t k = i & 7u, p = k < 4u ? pp(page, k) : SMK_KN[k - 4u];
    if (k < 4u && (page >= PG_MIDI || p >= NP || !PMAX[p])) { learn_say("KNOB 1-4: SCEGLI UNA PAGINA DI SUONO", 0); return; }
    if (!rel) {                                 /* absolute 0..127: the turn since the last value, the ends the ends */
        if (!(smk_kseen[i >> 3] >> k & 1u)) { smk_kseen[i >> 3] |= (uint8_t)(1u << k); smk_kv[i] = (uint8_t)v; return; }
        d = (int32_t)v - (int32_t)smk_kv[i];
        smk_kv[i] = (uint8_t)v;
        if (v == 0u || v == 127u) param_set(p, v ? PMAX[p] : 0u);
        else if (!d) return;
        else {
            int32_t st = d * (int32_t)PMAX[p] / 127;
            param_change(p, st ? st : d > 0 ? 1 : -1);
        }
    } else {
        if (!d) return;
        param_change(p, d);
    }
    if (cell_of(page, p) >= 0) dirty_cells |= 1u << cell_of(page, p);
    smk_show("KNOB ", k + 1u, p);
}
static void smk_preset(int32_t dir)
{
    pend_preset = -1;
    preset_recall((cur_preset + (dir > 0 ? 1u : NPRESET - 1u)) % NPRESET);
    dirty_hdr = 1; dirty_cells = 0xF; dirty_tabs = 1;
    learn_say(dir > 0 ? "PRESET SUCCESSIVO" : "PRESET PRECEDENTE", 0);
}
static void smk_button(uint32_t what)           /* 1 play, 2 stop, 3 record, 4 back, 5 forward */
{
    switch (what) {
    case 1u: if (!clk.run) { clk.restart = 1; lfo_restart(); clk.run = 1; } learn_say("SEQUENCER PLAY", 0); break;
    case 2u: clk.run = 0; learn_say("SEQUENCER STOP", 0); break;
    case 3u: smc_btn |= 1u << BTN_REC; learn_say(rec ? "SEQUENCER REC OFF" : "SEQUENCER REC", 0); break;
    case 4u: smk_preset(-1); break;
    case 5u: smk_preset(1); break;
    default: break;
    }
}
static void smk_sysex(void)
{
    if (smk_nsx >= 6u && smk_sx[1] == 0x7Fu && smk_sx[3] == 0x06u) {   /* MMC: 02 play, 01 stop, 06 record, 05 rewind, 04 forward */
        uint32_t c = smk_sx[4];
        smk_button(c == 2u || c == 3u ? 1u : c == 1u || c == 9u ? 2u : c == 6u ? 3u : c == 5u ? 4u : c == 4u ? 5u : 0u);
    } else if (smk_nsx >= 6u && smk_sx[1] == 0x35u && smk_sx[2] == 0x59u && smk_sx[5]) {   /* the SMK-25 II's buttons */
        uint32_t id = smk_sx[4];
        smk_button(id == 0x5Eu ? 1u : id == 0x5Du ? 2u : id == 0x5Fu ? 3u : id == 0x5Bu ? 4u : id == 0x5Cu ? 5u : 0u);
    }
}
static void smk_pad(uint32_t n)                 /* 0..15, on the hit */
{
    static const char *const LN[4] = {"1", "2", "3", "4"};
    if (n < 4u) {
        if (n >= NL) return;
        lay_mute ^= (uint8_t)(1u << n); engine_update();
        learn_say(lay_mute >> n & 1u ? "MUTE STRATO " : "SUONA STRATO ", LN[n]);
    } else if (n == 4u) {
        param_change(P_FREEZE, par[P_FREEZE] ? -1 : 1);
        learn_say(par[P_FREEZE] ? "FREEZE ON" : "FREEZE OFF", 0);
    } else if (n == 5u) {
        dice_throw(); learn_say("DADO", 0);
    } else if (n == 6u) {
        param_change(P_DRONE, par[P_DRONE] ? -(int32_t)par[P_DRONE] : 1);
        learn_say(par[P_DRONE] ? "DRONE ULTIMA" : "DRONE OFF", 0);
    } else if (n == 7u) {
        hold_toggle(fm1_in.notes); dirty_hdr = 1;
        learn_say(hold ? "HOLD ON" : "HOLD OFF", 0);
    } else if (n < 16u) {
        goto_page(SMK_PG[n - 8u]);
        return;
    }
    if (page == PG_SPEC) dirty_cells = 0xF;
}
static void smk_in(uint32_t pkt)
{
    uint32_t cin = pkt & 15u, st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = (pkt >> 24) & 0x7Fu, hi = st & 0xF0u, b, k;
    if (cin >= 4u && cin <= 7u) {               /* SysEx, three bytes a packet: the transport */
        uint32_t nb = cin == 4u || cin == 7u ? 3u : cin == 6u ? 2u : 1u;
        for (k = 0; k < nb; k++) {
            b = (pkt >> (8u + 8u * k)) & 0xFFu;
            if (b == 0xF0u) smk_nsx = 0;
            if (smk_nsx < sizeof smk_sx) smk_sx[smk_nsx++] = (uint8_t)b;
            if (b == 0xF7u) { smk_sysex(); smk_nsx = 0; }
        }
        return;
    }
    if (st >= 0xF8u || learn_on || learnt(st, d1, d2)) { midi_in(st, d1, d2); return; }
    if ((st & 15u) == 9u && (hi == 0x90u || hi == 0x80u) && d1 >= 36u && d1 <= 51u) {   /* the pads (8, two banks; or 16) */
        if (hi == 0x90u && d2) smk_pad(d1 - 36u);
        return;
    }
    if (hi == 0xE0u) {                          /* the pitch strip: +-2 semitones */
        int32_t c = ((int32_t)(d2 << 7 | d1) - 8192) * 200 / 8192;
        if (c != smk_bend_ct) { smk_bend_ct = c; engine_update(); }
        return;
    }
    if (hi == 0xB0u && d1 == 1u) { param_set(P_SCAN, d2 * PMAX[P_SCAN] / 127u); if (cell_of(page, P_SCAN) >= 0) dirty_cells |= 1u << cell_of(page, P_SCAN); smk_show("MOD", 0, P_SCAN); return; }
    if (hi == 0xB0u && d1 == 64u) {             /* the sustain pedal: HOLD while it is down */
        if ((d2 >= 64u) != (hold != 0u)) { hold_toggle(fm1_in.notes); dirty_hdr = 1; }
        return;
    }
    if (hi == 0xB0u && d1 >= 2u && d1 < 120u && d1 != 7u && d1 != 10u && d1 != 11u) {
        uint32_t i, rel;
        int32_t d = 0;
        if (smk_base == 0xFFu || (d1 < smk_base && smk_base - d1 < 16u)) { smk_base = (uint8_t)d1; smk_kseen[0] = smk_kseen[1] = 0; smk_abs = 0; }
        if (d1 < smk_base || d1 >= smk_base + 16u) { midi_in(st, d1, d2); return; }
        i = d1 - smk_base;
        /* absolute, or an encoder's steps: the last values all near 0 / 127 or near 64. A knob known absolute (a value
         * outside those bands seen) stays so while its values change: an absolute knob never sends the same value twice,
         * an encoder does (1.9.5: so an absolute knob reaches its ends) */
        if (smk_abs >> i & 1u && d2 != smk_kv[i]) smk_relc[i] = 0;
        else if ((d2 >= 1u && d2 <= 3u) || (d2 >= 125u && d2 <= 127u)) smk_relc[i] = (uint8_t)(smk_relc[i] < 4u ? smk_relc[i] + 1u : 4u) | (smk_relc[i] & 0x80u);
        else if (d2 >= 61u && d2 <= 67u && d2 != 64u) smk_relc[i] = (uint8_t)((smk_relc[i] & 0x80u ? (smk_relc[i] & 0x7Fu) : 0u) < 4u ? ((smk_relc[i] & 0x7Fu) + 1u) | 0x80u : 0x84u);
        else smk_relc[i] = 0;
        rel = (smk_relc[i] & 0x7Fu) >= 3u;
        if (rel) smk_abs &= ~(1u << i);
        else if (!(smk_relc[i] & 0x7Fu) && d2 > 3u && d2 < 125u && (d2 < 61u || d2 > 67u)) smk_abs |= 1u << i;
        if (rel) d = smk_relc[i] & 0x80u ? (int32_t)d2 - 64 : d2 < 64u ? (int32_t)d2 : (int32_t)d2 - 128;
        if (rel || !(smk_relc[i] & 0x7Fu)) smk_knob(i, d, d2, rel);
        else smk_kv[i] = (uint8_t)d2;
        if (rel) smk_kv[i] = (uint8_t)d2;
        return;
    }
    if ((st >> 4) >= 8u) midi_in(st, d1, d2);  /* the keys, and the rest as any MIDI */
}
static void smk_end(void)                       /* the keyboard has gone: the bend back to 0 */
{
    if (smk_bend_ct) { smk_bend_ct = 0; engine_update(); }
    smk_fresh();
}
