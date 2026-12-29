/* SPDX-License-Identifier: MPL-2.0
 * Little Keys v2.0 — Toddler-friendly 240x240 TFT UI & LED guide controller.
 * Features: 12x12 pixel song icons, Rainbow key stickers, Star progress,
 * Learn / Demo / Echo / Finish-the-Line / Simon Says / Free modes,
 * Idle Wave attract animation, Auto-Dim sleep timer, Duet companion settings. */

static const char *const MODE_NAMES[NMODES] = {"LEARN", "DEMO", "ECHO", "FINISH", "SIMON", "FREE"};
static const char *const PAT_NAMES[NPATS] = {"FULL", "SHORT", "MED", "LONG", "GROW"};
static const char *const PAT_DESC[NPATS] = {"FULL SONG", "SHORT (3-5n)", "MED (PHRASE)", "LONG (2 PHR)", "GROW (AUTO)"};
static const char *const TIMING_NAMES[NTIMING] = {"OFF", "EASY", "STRICT"};
static const char *const NOTE_NAMES[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

static struct {
    uint8_t view;                        /* VIEW_MAIN / VIEW_FX / VIEW_REC / VIEW_BLE / VIEW_PRACTICE */
    uint32_t keys;                       /* previously held physical keys */
    uint32_t btn;                        /* previously held buttons */
    uint8_t key_note[NKEYS];             /* MIDI note triggered by each held physical key */
    char msg[2][26];
    uint32_t msg_until;
    uint32_t redraw_ms;
    uint32_t idle_led_ms;
    int16_t last_master_cc;              /* last Ch 16 CC 7 sent (0..127, -1 uninit) */
    uint32_t last_master_ms;
    int16_t sync_song;                   /* last Ch 16 CC 24..28 state broadcast (-1 = uninit) */
    int16_t sync_mode;
    int16_t sync_tempo;
    int16_t sync_state;
    int16_t sync_step;
} ui;

static void str_cat(char *d, uint32_t max_len, const char *s)
{
    uint32_t i = 0;
    while (d[i] && i + 1u < max_len)
        i++;
    while (*s && i + 1u < max_len)
        d[i++] = *s++;
    d[i] = 0;
}

static void int_str(int32_t v, char *b)
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do
        t[n++] = (char)('0' + (u % 10u));
    while ((u /= 10u) && n < 11);
    if (v < 0)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
}

static void sustain_str(uint8_t idx, char *b, uint32_t max_len)
{
    uint16_t ms = SUSTAIN_MS[idx < NSUSTAIN ? idx : DEFAULT_SUSTAIN_IDX];
    char num[12];
    b[0] = 0;
    if (ms == 0u) {
        str_cat(b, max_len, "OFF");
    } else if (ms < 1000u) {
        int_str((int32_t)ms, num);
        str_cat(b, max_len, num);
        str_cat(b, max_len, "ms");
    } else {
        uint32_t sec = ms / 1000u;
        uint32_t tenths = (ms % 1000u) / 100u;
        int_str((int32_t)sec, num);
        str_cat(b, max_len, num);
        str_cat(b, max_len, ".");
        int_str((int32_t)tenths, num);
        str_cat(b, max_len, num);
        str_cat(b, max_len, "s");
    }
}

static void note_label(int32_t note, char *b, uint32_t max_len)
{
    char oct[8];
    b[0] = 0;
    if (note < 0 || note > 127) {
        str_cat(b, max_len, "--");
        return;
    }
    str_cat(b, max_len, NOTE_NAMES[note % 12]);
    int_str(note / 12 - 1, oct);
    str_cat(b, max_len, oct);
}

static uint32_t stars_total(void)
{
    uint32_t i, tot = 0;
    for (i = 0; i < TOTAL_SONGS && i < 64u; i++)
        tot += stars.song_stars[i];
    return tot;
}

void ui_say(const char *a, const char *b)
{
    uint32_t i;
    char t[56];
    for (i = 0; i < 25u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 25u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1400u;
    ui_need_redraw = 1;
    if (ann_on()) {
        t[0] = 0;
        str_cat(t, sizeof t, ui.msg[0]);
        if (ui.msg[1][0]) {
            str_cat(t, sizeof t, " ");
            str_cat(t, sizeof t, ui.msg[1]);
        }
        ann_say(t, 0, ANN_NOW);
    }
}

static void load_song(uint8_t s)
{
    char title[26];
    uint32_t f;

    cfg.song = s;
    if (cfg.song < NSONGS) {
        cfg.tempo = SONGS[cfg.song].default_bpm;
    } else if (song_is_custom(cfg.song)) {
        const custom_song_t *cs = custom_song_get((uint8_t)(cfg.song - CUSTOM_SONG_BASE));
        if (cs && cs->bpm >= 50u && cs->bpm <= 160u)
            cfg.tempo = cs->bpm;
    } else if (song_is_rec(cfg.song)) {
        cfg.rec_slot = (uint8_t)(cfg.song - REC_SONG_BASE);
    }
    f = lock_enter();
    sec_idx = 0;
    grow_lvl = 0;
    refresh_section_locked();
    lock_leave(f);
    cfg_dirty = 1;
    if (play_state != PLAY_IDLE) {
        transport_stop();
        if (cfg.mode == MODE_SIMON || song_step_count(cfg.song) > 0)
            transport_start();
    }
    song_title_text(cfg.song, title, sizeof title);
    ui_say("SONG", title);
    ui_need_redraw = 1;
}

static void select_song(int32_t delta)
{
    int32_t step = delta > 0 ? 1 : -1;
    int32_t cnt = delta > 0 ? delta : -delta;
    int32_t s = (int32_t)cfg.song;

    while (cnt-- > 0) {
        uint32_t guard = 0;
        do {
            s = (s + step) % (int32_t)TOTAL_SONGS;
            if (s < 0)
                s += (int32_t)TOTAL_SONGS;
            guard++;
        } while (song_is_custom((uint8_t)s) && song_step_count((uint8_t)s) == 0 && guard < TOTAL_SONGS);
    }

    load_song((uint8_t)s);
}

static void select_voice(int32_t delta)
{
    int32_t v = ((int32_t)cfg.voice + delta) % (int32_t)NVOICES;
    if (v < 0)
        v += (int32_t)NVOICES;
    cfg.voice = (uint8_t)v;
    cfg_dirty = 1;
    apply_voice(cfg.voice);
    ui_say("VOICE", VOICES[cfg.voice].name);
    ui_need_redraw = 1;
}

static void step_sustain(int32_t delta)
{
    int32_t s = clamp((int32_t)cfg.sustain_idx + delta, 0, (int32_t)NSUSTAIN - 1);
    char txt[16];
    if (s == (int32_t)cfg.sustain_idx)
        return;
    cfg.sustain_idx = (uint8_t)s;
    cfg_dirty = 1;
    sustain_str(cfg.sustain_idx, txt, sizeof txt);
    ui_say("SUSTAIN", txt);
    ui_need_redraw = 1;
}

static void step_tempo(int32_t delta)
{
    int32_t t = clamp((int32_t)cfg.tempo + delta * 4, 50, 160);
    char num[12];
    if (t == (int32_t)cfg.tempo)
        return;
    cfg.tempo = (uint8_t)t;
    cfg_dirty = 1;
    int_str(t, num);
    str_cat(num, sizeof num, " BPM");
    ui_say("TEMPO", num);
    ui_need_redraw = 1;
}

static void cycle_mode(int32_t delta)
{
    int32_t m = ((int32_t)cfg.mode + delta) % (int32_t)NMODES;
    if (m < 0)
        m += (int32_t)NMODES;
    cfg.mode = (uint8_t)m;
    cfg_dirty = 1;
    if (play_state != PLAY_IDLE) {
        transport_stop();
        if (cfg.mode != MODE_FREE && (cfg.mode == MODE_SIMON || song_step_count(cfg.song) > 0))
            transport_start();
    }
    ui_say("MODE", MODE_NAMES[cfg.mode]);
    ui_need_redraw = 1;
}

static void select_pat_size(int32_t delta)
{
    int32_t p = ((int32_t)cfg.pat_size + delta) % (int32_t)NPATS;
    uint32_t f;
    if (p < 0)
        p += (int32_t)NPATS;
    cfg.pat_size = (uint8_t)p;
    cfg_dirty = 1;
    f = lock_enter();
    sec_idx = 0;
    grow_lvl = 0;
    refresh_section_locked();
    lock_leave(f);
    if (play_state != PLAY_IDLE) {
        transport_stop();
        if (cfg.mode != MODE_FREE && (cfg.mode == MODE_SIMON || song_step_count(cfg.song) > 0))
            transport_start();
    }
    ui_say("PATTERN", PAT_DESC[cfg.pat_size]);
    ui_need_redraw = 1;
}

static void select_section(int32_t delta)
{
    int32_t s;
    char txt[16], n1[8], n2[8];
    uint32_t f;
    if (cfg.pat_size == PAT_FULL) {
        ui_say("SECTION", "SET PAT SIZE");
        return;
    }
    f = lock_enter();
    refresh_section_locked();
    s = ((int32_t)sec_idx + delta) % (int32_t)(sec_count ? sec_count : 1u);
    if (s < 0)
        s += (int32_t)(sec_count ? sec_count : 1u);
    sec_idx = (uint8_t)s;
    grow_lvl = 0;
    refresh_section_locked();
    lock_leave(f);
    if (play_state != PLAY_IDLE) {
        transport_stop();
        if (cfg.mode != MODE_FREE && (cfg.mode == MODE_SIMON || song_step_count(cfg.song) > 0))
            transport_start();
    }
    int_str((int32_t)(sec_idx + 1u), n1);
    int_str((int32_t)sec_count, n2);
    txt[0] = 0;
    str_cat(txt, sizeof txt, n1);
    str_cat(txt, sizeof txt, " / ");
    str_cat(txt, sizeof txt, n2);
    ui_say("SECTION", txt);
    ui_need_redraw = 1;
}

static void step_timing_mode(int32_t delta)
{
    int32_t t = ((int32_t)cfg.timing_mode + delta) % (int32_t)NTIMING;
    if (t < 0)
        t += (int32_t)NTIMING;
    cfg.timing_mode = (uint8_t)t;
    cfg_dirty = 1;
    ui_say("TIMING", TIMING_NAMES[cfg.timing_mode]);
    ui_need_redraw = 1;
}

static void select_duet_mode(int32_t delta)
{
    int32_t d = ((int32_t)cfg.duet_mode + delta) % (int32_t)NDUET_MODES;
    if (d < 0)
        d += (int32_t)NDUET_MODES;
    cfg.duet_mode = (uint8_t)d;
    cfg_dirty = 1;
    apply_voice(cfg.voice);
    ui_say("DUET", DUET_NAMES[cfg.duet_mode]);
    ui_need_redraw = 1;
}

static void step_sleep_idx(int32_t delta)
{
    int32_t s = ((int32_t)cfg.sleep_idx + delta) % (int32_t)NSLEEP;
    if (s < 0)
        s += (int32_t)NSLEEP;
    cfg.sleep_idx = (uint8_t)s;
    cfg_dirty = 1;
    ui_say("SLEEP", SLEEP_NAMES[cfg.sleep_idx]);
    ui_need_redraw = 1;
}

static void toggle_memorize(void)
{
    uint32_t f = lock_enter();
    cfg.memory_mode = (uint8_t)!cfg.memory_mode;
    mem_revealed = 0;
    lock_leave(f);
    cfg_dirty = 1;
    ui_say("MEMORIZE", cfg.memory_mode ? "ON (HIDDEN)" : "OFF (LIGHTS)");
    ui_need_redraw = 1;
}

static void toggle_metronome(void)
{
    uint32_t f = lock_enter();
    cfg.metronome = (uint8_t)!cfg.metronome;
    if (cfg.metronome)
        metronome_reset_locked();
    else
        metro_led_ms = 0;
    lock_leave(f);
    cfg_dirty = 1;
    ui_say("METRONOME", cfg.metronome ? "ON" : "OFF");
    ui_need_redraw = 1;
}

/* --- LED Computation (3 brightness levels: bright target, mid next/beat, dim C anchor + Idle Wave) --- */
static void update_leds(void)
{
    uint32_t lit_keys = 0, mid_keys = 0, dim_keys = 0;
    uint32_t lit_btn = 0, mid_btn = 0, dim_btn = 0;
    uint32_t k;
    uint32_t now = plat_ms();
    int base = MIDI_BASE_KEY + 12 * (int)cfg.octave;
    int interactive = (play_state == PLAY_LEARN || play_state == PLAY_ECHO_WAIT
                       || play_state == PLAY_FINISH_WAIT || play_state == PLAY_SIMON_WAIT);

    if (is_asleep) {
        plat_lights(0, 0, 0, 0, 1);
        plat_lights_mid(0, 0);
        return;
    }

    /* Physical keys currently pressed light bright */
    lit_keys |= ui.keys;

    /* External MIDI / demo / echo-demo / finish-demo / simon-demo / rec sounding notes light bright */
    for (k = 0; k < NKEYS; k++) {
        int n = base + (int)k;
        if (n >= 0 && n < 128 && (note_held[n] || demo_held[n] || duet_held[n]))
            lit_keys |= 1u << k;
    }

    /* Demo / Echo-Demo / Finish-Demo / Simon-Demo / Rec playback: current = FULL BRIGHT, next = HALF BRIGHT */
    if (play_state == PLAY_DEMO || play_state == PLAY_ECHO_DEMO
        || play_state == PLAY_FINISH_DEMO || play_state == PLAY_SIMON_DEMO
        || play_state == PLAY_REC_PLAY) {
        if (demo_cur_note >= base && demo_cur_note < base + (int)NKEYS)
            lit_keys |= 1u << (uint32_t)(demo_cur_note - base);
        if (play_state != PLAY_SIMON_DEMO) {
            int16_t nxt = next_demo_note();
            if (nxt >= base && nxt < base + (int)NKEYS && nxt != demo_cur_note)
                mid_keys |= 1u << (uint32_t)(nxt - base);
        }
    }

    /* Learn / Echo-Wait / Finish-Wait / Simon-Wait target key */
    if (interactive) {
        int show_target = (play_state == PLAY_SIMON_WAIT)
                          ? (mem_revealed != 0u)
                          : (!cfg.memory_mode || mem_revealed);
        if (show_target) {
            int16_t target = active_target_note();
            if (target >= base && target < base + (int)NKEYS)
                lit_keys |= 1u << (uint32_t)(target - base);
            if ((play_state == PLAY_LEARN || play_state == PLAY_ECHO_WAIT)
                && !cfg.memory_mode && cfg.guide_next && play_step + 1u < sec_end) {
                int16_t next = song_step_note(cfg.song, (uint16_t)(play_step + 1u));
                if (next >= base && next < base + (int)NKEYS && next != target)
                    mid_keys |= 1u << (uint32_t)(next - base);
            }
        }
    }

    /* Idle Wave Key Attract Mode (after 15s idle) or subtle Middle C4/C5 dim glow */
    if (play_state == PLAY_IDLE && rec_state == REC_OFF) {
        if (cfg.idle_anim && ui.keys == 0u && (now - last_activity_ms) >= 15000u) {
            uint32_t ph = ((now - last_activity_ms) / 110u) % 52u;
            uint32_t pos = (ph < 27u) ? ph : (52u - ph);
            lit_keys |= 1u << pos;
            if (pos > 0u) mid_keys |= 1u << (pos - 1u);
            if (pos + 1u < NKEYS) mid_keys |= 1u << (pos + 1u);
            if (pos > 1u) dim_keys |= 1u << (pos - 2u);
            if (pos + 2u < NKEYS) dim_keys |= 1u << (pos + 2u);
        } else {
            if (N_C4 >= base && N_C4 < base + (int)NKEYS)
                dim_keys |= 1u << (uint32_t)(N_C4 - base);
            if (N_C5 >= base && N_C5 < base + (int)NKEYS)
                dim_keys |= 1u << (uint32_t)(N_C5 - base);
        }
    }

    /* Panel buttons */
    {
        int good_flash = (correct_flash_ms > 0u) && (((correct_flash_ms / 45u) & 1u) != 0u);
        if (ui.view == VIEW_MAIN)     lit_btn |= 1u << B_HOME;
        if (ui.view == VIEW_FX)       lit_btn |= 1u << B_FX;
        if (ui.view == VIEW_REC)      lit_btn |= 1u << B_SEQ;
        if (ui.view == VIEW_BLE)      lit_btn |= 1u << B_GLO;
        if (ui.view == VIEW_PRACTICE) lit_btn |= 1u << B_ARP;
        else if (cfg.pat_size != PAT_FULL) mid_btn |= 1u << B_ARP;
        if (cfg.memory_mode)          lit_btn |= 1u << B_ENV;
        if (cfg.metronome) {
            if (metro_led_ms > 0u) {
                if (metro_cur_beat == 0u)
                    lit_btn |= 1u << B_LFO;
                else
                    mid_btn |= 1u << B_LFO;
            }
        }
        if (cfg_dirty) lit_btn |= 1u << B_SAVE;

        /* Rapid bright celebratory flash on SEL button (+ PLAY green) when key played correctly */
        if (good_flash)
            lit_btn |= 1u << B_SEL;

        /* PLAY LED: flashes RED on wrong key or off-beat timing, fast GREEN flash on right key, else steady GREEN */
        if (wrong_flash_ms > 220u || timing_red_ms > 0u)
            lit_btn |= 1u << B_PLAY;
        else if (correct_flash_ms > 0u) {
            if (good_flash)
                lit_btn |= LED_PLAY_GREEN;
        } else if (play_state != PLAY_IDLE) {
            lit_btn |= LED_PLAY_GREEN;
        }

        if (rec_state == REC_ACTIVE || (rec_state == REC_ARMED && ((now / 250u) & 1u)))
            lit_btn |= 1u << B_REC;

        dim_btn = ((1u << NB) - 1u) & ~(lit_btn | mid_btn);
        if (interactive)
            dim_btn &= ~(1u << B_SEL);
    }
    plat_lights(lit_btn, lit_keys, dim_btn, dim_keys, 1);
    plat_lights_mid(mid_btn & ~lit_btn, mid_keys & ~lit_keys);
}

/* --- Input Handling --- */
static void handle_ble_events(void)
{
    int ev;
    btdev_page(ui.view == VIEW_BLE && !cfg.ble_off);
    while ((ev = btdev_event()) != BTDEV_NONE) {
        ui_need_redraw = 1;
        if (ev == BTDEV_CONNECTED || ev == BTDEV_CONNECTING)
            ui_say(btdev_word(ev), btdev_name());
        else
            ui_say("BLE", btdev_word(ev));
    }
}

static void handle_pass_events(void)
{
    uint32_t f = lock_enter();
    uint8_t ev = pass_event;
    uint16_t len = (sec_end > sec_start) ? (uint16_t)(sec_end - sec_start) : 0u;
    uint8_t slen = simon_len;
    uint8_t estars = last_earned_stars;
    pass_event = PASS_NONE;
    lock_leave(f);

    if (ev == PASS_GREW) {
        char b[16], n[8];
        int_str((int32_t)len, n);
        b[0] = 0;
        str_cat(b, sizeof b, n);
        str_cat(b, sizeof b, " NOTES!");
        ui_say("LONGER!", b);
    } else if (ev == PASS_STAR) {
        char b[16];
        b[0] = 0;
        if (estars >= 3u)
            str_cat(b, sizeof b, "3 STARS!");
        else if (estars == 2u)
            str_cat(b, sizeof b, "2 STARS!");
        else
            str_cat(b, sizeof b, "1 STAR!");
        ui_say("GREAT JOB!", b);
    } else if (ev == PASS_DONE) {
        ui_say("GREAT JOB!", cfg.loop_sec ? "AGAIN!" : "");
    } else if (ev == PASS_RETRY) {
        ui_say("TRY AGAIN!", "YOU GOT IT");
    } else if (ev == PASS_YOUR_TURN) {
        ui_say("YOUR TURN!", cfg.memory_mode || play_state == PLAY_SIMON_GAP || play_state == PLAY_SIMON_WAIT
                             ? "MEMORY" : "PLAY");
    } else if (ev == PASS_FINISH_IT) {
        ui_say("FINISH IT!", "PLAY LAST KEY");
    } else if (ev == PASS_SIMON_UP) {
        char b[16], n[8];
        int_str((int32_t)slen, n);
        b[0] = 0;
        str_cat(b, sizeof b, "ROUND ");
        str_cat(b, sizeof b, n);
        ui_say("SIMON UP!", b);
    } else if (ev == PASS_SIMON_OVER) {
        ui_say("SIMON OVER", "TRY AGAIN!");
    }
}

static void ui_input_step(void)
{
    uint32_t keys, btn, k;
    int32_t e;

    poll_midi_in();
    handle_ble_events();
    handle_pass_events();

    touch_poll();
    keys = touch_keys();
    btn = plat_buttons();

    /* Physical keyboard notes */
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui.keys & bit)) {
            int32_t note = MIDI_BASE_KEY + (int32_t)k + 12 * (int32_t)cfg.octave;
            uint8_t vel = cfg.touch_vel ? (uint8_t)touch_vel(k) : 110u;
            if (vel < 40u)
                vel = 40u;
            note = clamp(note, 0, 127);
            ui.key_note[k] = (uint8_t)note;
            touch_activity();
            piano_note_on((uint8_t)note, vel, 1u);
            ui_need_redraw = 1;
        } else if (!(keys & bit) && (ui.keys & bit)) {
            piano_note_off(ui.key_note[k], 1u);
            ui_need_redraw = 1;
        }
    }

    /* Panel buttons (physical + incoming Ch 16 MIDI remote buttons) */
    {
        uint32_t phys_pressed = btn & ~ui.btn;
        uint32_t phys_released = ~btn & ui.btn;
        uint32_t trigger = phys_pressed | midi_btn_press;
        midi_btn_press = 0;

        if (phys_pressed)
            touch_activity();

        /* Broadcast physical button press/release on MIDI Ch 16 (USB & BLE) */
        for (k = 0; k < NB; k++) {
            uint32_t bit = 1u << k;
            if (phys_pressed & bit)
                plat_midi_send(0x09u | ((0x90u | MIDI_CTL_CH) << 8) | (k << 16) | (127u << 24), TO_USB | TO_BLE);
            else if (phys_released & bit)
                plat_midi_send(0x08u | ((0x80u | MIDI_CTL_CH) << 8) | (k << 16), TO_USB | TO_BLE);
        }

        for (k = 0; k < NB; k++) {
            uint32_t bit = 1u << k;
            if (!(trigger & bit))
                continue;
            touch_activity();
            ui_need_redraw = 1;
            switch (k) {
        case B_HOME:
            if (ui.view == VIEW_MAIN) {
                cfg.classic_view = (uint8_t)!cfg.classic_view;
                cfg_dirty = 1;
                ui_say("VIEW", cfg.classic_view ? "CLASSIC CARD" : "FALLING NOTES");
            } else {
                ui.view = VIEW_MAIN;
            }
            break;
        case B_FX:
            ui.view = (ui.view == VIEW_FX) ? VIEW_MAIN : VIEW_FX;
            break;
        case B_SEQ:
            ui.view = (ui.view == VIEW_REC) ? VIEW_MAIN : VIEW_REC;
            break;
        case B_GLO:
            ui.view = (ui.view == VIEW_BLE) ? VIEW_MAIN : VIEW_BLE;
            break;
        case B_ARP:
            ui.view = (ui.view == VIEW_PRACTICE) ? VIEW_MAIN : VIEW_PRACTICE;
            break;
        case B_ENV:
            toggle_memorize();
            break;
        case B_LFO:
            toggle_metronome();
            break;
        case B_SEL:
            if (ui.view == VIEW_BLE && FM1B_BLE) {
                cfg.ble_off = (uint8_t)!cfg.ble_off;
                cfg_dirty = 1;
                plat_ble_enable(!cfg.ble_off);
                ui_say("BLUETOOTH", cfg.ble_off ? "OFF" : "ON");
            } else if (ui.view == VIEW_FX) {
                cfg.guide_next = (uint8_t)!cfg.guide_next;
                cfg_dirty = 1;
                ui_say("NEXT HINT", cfg.guide_next ? "ON" : "OFF");
            } else if (ui.view == VIEW_REC) {
                rec_clear_slot(cfg.rec_slot);
            } else if (ui.view == VIEW_PRACTICE) {
                cfg.loop_sec = (uint8_t)!cfg.loop_sec;
                cfg_dirty = 1;
                ui_say("REPEAT", cfg.loop_sec ? "ON (LOOP)" : "OFF (ONCE)");
            } else {
                cycle_mode(1);
            }
            break;
        case B_PLAY:
            if (rec_state != REC_OFF) {
                rec_stop_and_save();
            } else if (play_state != PLAY_IDLE) {
                transport_stop();
                ui_say("STOPPED", "");
            } else {
                if (ui.view == VIEW_REC) {
                    cfg.song = (uint8_t)(REC_SONG_BASE + cfg.rec_slot);
                    if (cfg.mode == MODE_FREE)
                        cfg.mode = MODE_DEMO;
                } else if (cfg.mode == MODE_FREE) {
                    cfg.mode = MODE_LEARN;
                }
                transport_start();
            }
            break;
        case B_REC:
            if (rec_state != REC_OFF)
                rec_stop_and_save();
            else
                rec_start();
            break;
        case B_SAVE:
            if (ui.view == VIEW_BLE && FM1B_BLE_CENTRAL && !cfg.ble_off) {
                int ev = btdev_save();
                ui_say(ev == BTDEV_CONNECTING ? btdev_word(ev) : "BLE",
                       ev == BTDEV_CONNECTING ? btdev_name() : btdev_word(ev));
            } else {
                if (config_save() == 0)
                    ui_say("SAVED", "");
                else
                    ui_say("SAVE", "FAILED");
            }
            break;
        case B_OCTDN:
            if (ui.view == VIEW_PRACTICE) {
                select_section(-1);
            } else if (cfg.octave > -2) {
                char t[4];
                cfg.octave--;
                cfg_dirty = 1;
                t[0] = cfg.octave < 0 ? '-' : '+';
                t[1] = (char)('0' + (cfg.octave < 0 ? -cfg.octave : cfg.octave));
                t[2] = 0;
                ui_say("OCTAVE", t);
            }
            break;
        case B_OCTUP:
            if (ui.view == VIEW_PRACTICE) {
                select_section(1);
            } else if (cfg.octave < 2) {
                char t[4];
                cfg.octave++;
                cfg_dirty = 1;
                t[0] = cfg.octave < 0 ? '-' : '+';
                t[1] = (char)('0' + (cfg.octave < 0 ? -cfg.octave : cfg.octave));
                t[2] = 0;
                ui_say("OCTAVE", t);
            }
            break;
        case B_EDIT:
            if (ui.view == VIEW_FX) {
                cfg.color_stickers = (uint8_t)!cfg.color_stickers;
                cfg_dirty = 1;
                ui_say("STICKERS", cfg.color_stickers ? "RAINBOW ON" : "OFF");
            } else {
                cfg.touch_vel = (uint8_t)!cfg.touch_vel;
                cfg_dirty = 1;
                ui_say("KEY TOUCH", cfg.touch_vel ? "DYNAMIC" : "KID LOUD");
            }
            break;
        default:
            break;
        }
        }
    }

    /* Master volume knob broadcast on MIDI Ch 16 CC 7 (throttled for BLE) */
    {
        uint32_t now = plat_ms();
        int16_t mcc = (int16_t)(plat_master() >> 5);
        if (mcc > 127) mcc = 127;
        if (ui.last_master_cc < 0) {
            ui.last_master_cc = mcc;
        } else if ((mcc - ui.last_master_cc >= 2 || ui.last_master_cc - mcc >= 2)
                   && (now - ui.last_master_ms) >= 40u) {
            ui.last_master_cc = mcc;
            ui.last_master_ms = now;
            touch_activity();
            plat_midi_send(0x0Bu | ((0xB0u | MIDI_CTL_CH) << 8)
                           | (MIDI_CC_MASTER << 16) | ((uint32_t)mcc << 24), TO_USB | TO_BLE);
        }
    }

    /* Encoders (physical + incoming Ch 16 MIDI relative CC 16..22) */
    for (k = 0; k < NE; k++) {
        int32_t pe = plat_enc((int)k);
        int32_t me = midi_enc_delta[k];
        midi_enc_delta[k] = 0;
        if (pe != 0) {
            int32_t cc_val = clamp(64 + pe, 1, 127);
            plat_midi_send(0x0Bu | ((0xB0u | MIDI_CTL_CH) << 8)
                           | ((MIDI_CC_ENC0 + k) << 16) | ((uint32_t)cc_val << 24), TO_USB | TO_BLE);
        }
        e = pe + me;
        if (e == 0)
            continue;
        touch_activity();
        ui_need_redraw = 1;
        if (ui.view == VIEW_BLE) {
            if (k == EN_SELECT || k == EN_ALGO || k == EN_K1) {
                btdev_choose(btdev_pick() + e);
            } else if (k == EN_PRESET || k == EN_K2) {
                select_duet_mode(e);
            } else if (k == EN_K3) {
                step_sleep_idx(e);
            } else if (k == EN_K4) {
                cfg.idle_anim = (uint8_t)!cfg.idle_anim;
                cfg_dirty = 1;
                ui_say("IDLE WAVE", cfg.idle_anim ? "ON" : "OFF");
            }
            continue;
        }
        if (ui.view == VIEW_REC && (k == EN_SELECT || k == EN_K1)) {
            int32_t s = ((int32_t)cfg.rec_slot + e) % (int32_t)NREC_SLOTS;
            if (s < 0)
                s += (int32_t)NREC_SLOTS;
            load_song((uint8_t)(REC_SONG_BASE + s));
            continue;
        }
        if (ui.view == VIEW_PRACTICE) {
            switch (k) {
            case EN_SELECT:
            case EN_K1:
                select_section(e);
                break;
            case EN_PRESET:
            case EN_K2:
                select_pat_size(e);
                break;
            case EN_K3:
                step_timing_mode(e);
                break;
            case EN_K4:
                step_tempo(e);
                break;
            case EN_ALGO:
                cycle_mode(e);
                break;
            default:
                break;
            }
            continue;
        }
        if (ui.view == VIEW_FX) {
            if (k == EN_K1) {
                cfg.wrong_sound = (uint8_t)!cfg.wrong_sound;
                cfg_dirty = 1;
                ui_say("ALERT SND", cfg.wrong_sound ? "ON" : "OFF");
                continue;
            }
            if (k == EN_K4) {
                cfg.chords = (uint8_t)!cfg.chords;
                cfg_dirty = 1;
                ui_say("CHORDS", cfg.chords ? "ON" : "OFF");
                continue;
            }
        }
        switch (k) {
        case EN_SELECT:
        case EN_K1:
            select_song(e);
            break;
        case EN_PRESET:
        case EN_K2:
            select_voice(e);
            break;
        case EN_K3:
            step_sustain(e);
            break;
        case EN_K4:
            step_tempo(e);
            break;
        case EN_ALGO:
            if (cfg.pat_size != PAT_FULL)
                select_section(e);
            else
                cycle_mode(e);
            break;
        default:
            break;
        }
    }

    ui.keys = keys;
    ui.btn = btn;
    update_leds();
}

/* --- Drawing Helpers --- */
#define BG_DARK   RGB(16, 20, 30)
#define BG_CARD   RGB(26, 33, 48)
#define BG_BAR    RGB(22, 27, 40)
#define COL_GOLD  RGB(255, 204, 56)
#define COL_CORAL RGB(255, 92, 86)
#define COL_MINT  RGB(76, 224, 152)
#define COL_SKY   RGB(96, 198, 255)
#define COL_PURP  RGB(196, 146, 255)
#define COL_MUTED RGB(130, 142, 168)
#define COL_LINE  RGB(44, 54, 76)

/* Draw crisp 12x12 pixel icon scaled by `scale` inside a padded color badge */
static void draw_icon12(int32_t x, int32_t y, int32_t scale, uint8_t icon_id)
{
    const icon12_t *ic = &ICONS[icon_id < NICONS ? icon_id : ICON_NOTE];
    int32_t r, c;
    int32_t box = 12 * scale + 4;
    cv_rect(x, y, box, box, ic->bg);
    for (r = 0; r < 12; r++) {
        uint16_t bits = ic->rows[r];
        for (c = 0; c < 12; c++) {
            if (bits & (1u << (11 - c)))
                cv_rect(x + 2 + c * scale, y + 2 + r * scale, scale, scale, ic->fg);
        }
    }
}

/* Draw tiny 7x7 star icon for song progress & mastery */
static void draw_star7(int32_t x, int32_t y, uint16_t col)
{
    static const uint8_t S[7] = {0x08, 0x1C, 0x7F, 0x3E, 0x1C, 0x36, 0x63};
    int32_t r, c;
    for (r = 0; r < 7; r++) {
        for (c = 0; c < 7; c++) {
            if (S[r] & (1u << (6 - c)))
                cv_rect(x + c, y + r, 1, 1, col);
        }
    }
}

static void draw_topbar(void)
{
    uint32_t now = plat_ms();
    int ble_conn = FM1B_BLE && (plat_ble_connected() || btdev_ready());
    int ble_on = FM1B_BLE && !cfg.ble_off && plat_ble_state() != BLE_OFF;
    int batt = plat_battery();
    cv_rect(0, 0, 240, 24, BG_BAR);
    cv_rect(0, 23, 240, 1, COL_LINE);

    if (rec_state != REC_OFF) {
        cv_rect(6, 5, 10, 10, COL_CORAL);
        cv_text(20, 4, &FONT_S, rec_state == REC_ARMED ? "REC ARMED" : "RECORDING", COL_CORAL);
    } else if (wrong_flash_ms > 0u) {
        char b[20], nl[8];
        int16_t tgt = active_target_note();
        note_label(tgt, nl, sizeof nl);
        b[0] = 0;
        str_cat(b, sizeof b, "OOPS! TRY ");
        str_cat(b, sizeof b, nl);
        cv_text(6, 4, &FONT_S, b, COL_CORAL);
    } else if (timing_flash_ms > 0u && timing_status != TIME_NONE) {
        const char *txt = timing_status == TIME_EARLY ? "TOO FAST!" :
                          timing_status == TIME_LATE ? "TOO SLOW!" : "ON TIME!";
        uint16_t col = timing_status == TIME_EARLY ? COL_GOLD :
                       timing_status == TIME_LATE ? COL_CORAL : COL_MINT;
        cv_text(6, 4, &FONT_S, txt, col);
    } else if (ui.msg_until && (int32_t)(ui.msg_until - now) > 0) {
        cv_text(6, 4, &FONT_S, ui.msg[0], COL_GOLD);
        if (ui.msg[1][0])
            cv_text(8 + text_w(&FONT_S, ui.msg[0]) + 4, 4, &FONT_S, ui.msg[1], C_WHITE);
    } else {
        cv_text(6, 4, &FONT_S, "LITTLE KEYS", COL_SKY);
    }

    /* Live 4-dot Metronome beat indicator */
    if (cfg.metronome) {
        uint32_t b;
        cv_rect(140, 0, 42, 23, BG_BAR);
        for (b = 0; b < 4u; b++) {
            uint16_t dc = COL_LINE;
            if (metro_led_ms > 0u && metro_cur_beat == b)
                dc = (b == 0u) ? COL_GOLD : COL_SKY;
            cv_rect(144 + (int32_t)b * 9, 9, 6, 6, dc);
        }
    }

    /* BLE badge */
    {
        const char *bt = ble_conn ? "BT*" : ble_on ? "BT" : "--";
        uint16_t bc = ble_conn ? COL_MINT : ble_on ? COL_SKY : COL_MUTED;
        cv_text(184, 5, &FONT_XS, bt, bc);
    }
    /* Battery icon */
    cv_rect(214, 7, 18, 10, COL_LINE);
    cv_rect(232, 10, 2, 4, COL_LINE);
    if (batt >= 0) {
        int32_t fill = batt >= 4 ? 14 : (batt + 1) * 3 + 2;
        uint16_t fc = batt == 0 ? COL_CORAL : batt >= 4 ? COL_SKY : COL_MINT;
        if (fill > 14) fill = 14;
        cv_rect(216, 9, fill, 6, fc);
    }
}

/* Visual 27-key mini piano keyboard drawn into bottom strip at y0 (height 48) with Rainbow Stickers */
static void draw_keyboard(int32_t y0)
{
    static const uint8_t WK[16] = PLAT_WHITE_KEYS;
    static const uint8_t BK[11] = PLAT_BLACK_KEYS;
    static const uint8_t BK_SLOT[11] = {0, 1, 2, 4, 5, 7, 8, 9, 11, 12, 14};
    int base = MIDI_BASE_KEY + 12 * (int)cfg.octave;
    int interactive = (play_state == PLAY_LEARN || play_state == PLAY_ECHO_WAIT
                       || play_state == PLAY_FINISH_WAIT || play_state == PLAY_SIMON_WAIT);
    int show_target = interactive && ((play_state == PLAY_SIMON_WAIT) ? (mem_revealed != 0u) : (!cfg.memory_mode || mem_revealed));
    int16_t target = show_target ? active_target_note() : -1;
    int16_t next_n = -1;
    int16_t wnote = (wrong_flash_ms > 0u) ? wrong_note : -1;
    uint32_t i;
    const int32_t x0 = 8, kw = 14, wh = 48, bh = 28;

    if ((play_state == PLAY_LEARN || play_state == PLAY_ECHO_WAIT)
        && !cfg.memory_mode && cfg.guide_next && play_step + 1u < sec_end) {
        next_n = song_step_note(cfg.song, (uint16_t)(play_step + 1u));
        if (next_n == target)
            next_n = -1;
    } else if (play_state == PLAY_DEMO || play_state == PLAY_ECHO_DEMO
               || play_state == PLAY_FINISH_DEMO || play_state == PLAY_REC_PLAY) {
        next_n = next_demo_note();
        if (next_n == demo_cur_note)
            next_n = -1;
    }

    /* White keys */
    for (i = 0; i < 16u; i++) {
        uint8_t k = WK[i];
        int n = base + (int)k;
        int32_t x = x0 + (int32_t)i * kw;
        uint16_t col = RGB(228, 232, 240);
        if (n == wnote)
            col = COL_CORAL;
        else if (n == target)
            col = COL_GOLD;
        else if (n >= 0 && n < 128 && (note_held[n] || demo_held[n] || duet_held[n] || ((ui.keys >> k) & 1u)))
            col = COL_MINT;
        else if (n == next_n)
            col = COL_SKY;
        cv_rect(x, y0, kw - 1, wh, col);
        if (cfg.color_stickers && n >= 0 && n < 128) {
            uint16_t scol = STICKER_COL[n % 12];
            cv_rect(x + 3, y0 + wh - 9, 7, 7, scol);
            if (n == N_C4 || n == N_C5)
                cv_rect(x + 5, y0 + wh - 7, 3, 3, C_WHITE);
        } else if (n == N_C4 || n == N_C5) {
            cv_rect(x + 4, y0 + wh - 8, 5, 5, (n == target || n == wnote) ? BG_DARK : COL_CORAL);
        }
    }

    /* Black keys */
    for (i = 0; i < 11u; i++) {
        uint8_t k = BK[i];
        int n = base + (int)k;
        int32_t x = x0 + (int32_t)BK_SLOT[i] * kw + kw - 5;
        uint16_t col = RGB(28, 32, 44);
        if (n == wnote)
            col = COL_CORAL;
        else if (n == target)
            col = COL_GOLD;
        else if (n >= 0 && n < 128 && (note_held[n] || demo_held[n] || duet_held[n] || ((ui.keys >> k) & 1u)))
            col = COL_MINT;
        else if (n == next_n)
            col = COL_SKY;
        cv_rect(x, y0, 9, bh, col);
        if (cfg.color_stickers && n >= 0 && n < 128)
            cv_rect(x + 3, y0 + bh - 6, 3, 3, STICKER_COL[n % 12]);
    }
}

static void draw_knob_bar(int32_t y0, const char *l1, const char *v1, const char *l2, const char *v2,
                          const char *l3, const char *v3, const char *l4, const char *v4)
{
    const char *lbl[4] = {l1, l2, l3, l4};
    const char *val[4] = {v1, v2, v3, v4};
    static const uint16_t kc[4] = {COL_GOLD, COL_SKY, COL_MINT, COL_CORAL};
    uint32_t i;
    cv_rect(0, y0, 240, 36, BG_BAR);
    cv_rect(0, y0, 240, 1, COL_LINE);
    for (i = 0; i < 4u; i++) {
        int32_t x = (int32_t)i * 60;
        if (i > 0u)
            cv_rect(x, y0 + 4, 1, 28, COL_LINE);
        cv_text(x + (60 - text_w(&FONT_XS, lbl[i])) / 2, y0 + 4, &FONT_XS, lbl[i], COL_MUTED);
        cv_text(x + (60 - text_w(&FONT_XS, val[i])) / 2, y0 + 19, &FONT_XS, val[i], kc[i]);
    }
}

static void draw_main_view(void);

/* Exact X and width for any MIDI note on the 27-key keyboard (matches draw_keyboard pixel-for-pixel) */
static int key_geom(int note, int base, int32_t *out_x, int32_t *out_w, int *out_black)
{
    static const uint8_t WK[16] = PLAT_WHITE_KEYS;
    static const uint8_t BK[11] = PLAT_BLACK_KEYS;
    static const uint8_t BK_SLOT[11] = {0, 1, 2, 4, 5, 7, 8, 9, 11, 12, 14};
    int k = note - base;
    uint32_t i;
    if (k < 0 || k >= (int)NKEYS)
        return 0;
    for (i = 0; i < 16u; i++) {
        if (WK[i] == (uint8_t)k) {
            *out_x = 8 + (int32_t)i * 14;
            *out_w = 13;
            *out_black = 0;
            return 1;
        }
    }
    for (i = 0; i < 11u; i++) {
        if (BK[i] == (uint8_t)k) {
            *out_x = 8 + (int32_t)BK_SLOT[i] * 14 + 9;
            *out_w = 9;
            *out_black = 1;
            return 1;
        }
    }
    return 0;
}

/* Draw rectangle in global screen Y (0..239) clipped to current 240x120 strip (strip_y0 = 0 or 120) */
static void draw_clipped_rect(int32_t strip_y0, int32_t x, int32_t y, int32_t w, int32_t h, uint16_t col)
{
    int32_t y1 = y;
    int32_t y2 = y + h;
    if (w <= 0 || h <= 0) return;
    if (y1 < strip_y0) y1 = strip_y0;
    if (y2 > strip_y0 + 120) y2 = strip_y0 + 120;
    if (y2 <= y1) return;
    cv_rect(x, y1 - strip_y0, w, y2 - y1, col);
}

static int has_active_trails(uint32_t now)
{
    uint32_t i;
    for (i = 0; i < NFREE_TRAILS; i++) {
        if (!free_trails[i].active)
            continue;
        if (free_trails[i].held)
            return 1;
        if ((now - free_trails[i].end_ms) < 2300u)
            return 1;
        free_trails[i].active = 0;
    }
    return 0;
}

/* Synthesia-style Falling Notes Waterfall (global Y: 55..154, clipped cleanly across both 240x120 strips) */
static void draw_falling_notes_strip(int32_t strip_y0)
{
    const int32_t WF_TOP = 55;
    const int32_t WF_BOT = 154;
    const int32_t WF_H = WF_BOT - WF_TOP; /* 99 px */
    const uint32_t WIN_MS = 2200u;
    int base = MIDI_BASE_KEY + 12 * (int)cfg.octave;
    uint32_t now = plat_ms();
    int32_t gx, gw;
    int gblk;
    int interactive = (play_state == PLAY_LEARN || play_state == PLAY_ECHO_WAIT
                       || play_state == PLAY_FINISH_WAIT || play_state == PLAY_SIMON_WAIT);
    int hidden = interactive && ((play_state == PLAY_SIMON_WAIT) ? !mem_revealed : (cfg.memory_mode && !mem_revealed));
    int is_demo = (play_state == PLAY_DEMO || play_state == PLAY_ECHO_DEMO || play_state == PLAY_FINISH_DEMO);
    uint16_t hit_col = (wrong_flash_ms > 0u) ? COL_CORAL : (interactive ? COL_GOLD : COL_SKY);

    /* Deep navy waterfall background */
    draw_clipped_rect(strip_y0, 0, WF_TOP, 240, WF_H, RGB(10, 14, 24));

    /* Subtle octave lane dividers at C4 & C5 */
    if (key_geom(N_C4, base, &gx, &gw, &gblk))
        draw_clipped_rect(strip_y0, gx, WF_TOP, 1, WF_H, RGB(26, 36, 56));
    if (key_geom(N_C5, base, &gx, &gw, &gblk))
        draw_clipped_rect(strip_y0, gx, WF_TOP, 1, WF_H, RGB(26, 36, 56));

    /* Case 1: Memorize / Simon hidden state */
    if (hidden) {
        if (strip_y0 == 0) {
            const char *msg = (play_state == PLAY_SIMON_WAIT) ? "REPEAT FROM MEMORY" : "MEMORIZE MODE";
            cv_text((240 - text_w(&FONT_S, msg)) / 2, 82, &FONT_S, msg, COL_PURP);
            cv_text((240 - text_w(&FONT_XS, "WRONG KEY REVEALS HINT")) / 2, 102, &FONT_XS,
                    "WRONG KEY REVEALS HINT", COL_MUTED);
        }
    }
    /* Case 2: Simon Demo — show glowing falling block for current note */
    else if (play_state == PLAY_SIMON_DEMO) {
        if (demo_cur_note >= 0 && key_geom(demo_cur_note, base, &gx, &gw, &gblk)) {
            uint16_t col = cfg.color_stickers ? STICKER_COL[demo_cur_note % 12] : COL_GOLD;
            draw_clipped_rect(strip_y0, gx + 1, WF_BOT - 38, gw - 2, 36, col);
            draw_clipped_rect(strip_y0, gx + 1, WF_BOT - 38, gw - 2, 2, C_WHITE);
        }
    }
    /* Case 3: Simon Wait with reveal-on-mistake */
    else if (play_state == PLAY_SIMON_WAIT && mem_revealed) {
        int16_t t = active_target_note();
        if (t >= 0 && key_geom(t, base, &gx, &gw, &gblk)) {
            uint16_t col = cfg.color_stickers ? STICKER_COL[t % 12] : COL_GOLD;
            draw_clipped_rect(strip_y0, gx + 1, WF_BOT - 34, gw - 2, 32, col);
            draw_clipped_rect(strip_y0, gx + 1, WF_BOT - 34, gw - 2, 2, C_WHITE);
            draw_clipped_rect(strip_y0, gx + 1, WF_BOT - 4, gw - 2, 2, C_WHITE);
        }
    }
    /* Case 4: Free Play or Idle with rising rainbow note ribbons */
    else if (play_state == PLAY_IDLE && (cfg.mode == MODE_FREE || has_active_trails(now))) {
        uint32_t i;
        for (i = 0; i < NFREE_TRAILS; i++) {
            const free_trail_t *tr = &free_trails[i];
            int32_t age_s, age_e, y_top, y_bot;
            uint16_t col;
            if (!tr->active) continue;
            age_s = (int32_t)(now - tr->start_ms);
            age_e = tr->held ? 0 : (int32_t)(now - tr->end_ms);
            if (age_e >= (int32_t)WIN_MS) continue;
            if (!key_geom(tr->note, base, &gx, &gw, &gblk)) continue;
            y_top = WF_BOT - (age_s * WF_H) / (int32_t)WIN_MS;
            y_bot = WF_BOT - (age_e * WF_H) / (int32_t)WIN_MS;
            if (y_bot - y_top < 8) y_top = y_bot - 8;
            if (y_top < WF_TOP) y_top = WF_TOP;
            if (y_bot > WF_BOT - 2) y_bot = WF_BOT - 2;
            if (y_bot <= y_top) continue;
            col = cfg.color_stickers ? STICKER_COL[tr->note % 12] : COL_MINT;
            draw_clipped_rect(strip_y0, gx + 1, y_top, gw - 2, y_bot - y_top, col);
            if (tr->held)
                draw_clipped_rect(strip_y0, gx + 1, y_bot - 2, gw - 2, 2, C_WHITE);
        }
    }
    /* Case 5: Active Song Waterfall (LEARN / DEMO / ECHO / FINISH / IDLE song preview) */
    else if (cfg.mode != MODE_SIMON && song_step_count(cfg.song) > 0 && play_state != PLAY_REC_PLAY) {
        uint16_t start_s, end_s, s;
        int32_t t_off = 0;
        uint32_t acc = 0;
        if (is_demo) {
            start_s = (play_step > sec_start) ? (uint16_t)(play_step - 1u) : sec_start;
            end_s = (play_state == PLAY_FINISH_DEMO && finish_phrase_end > 0u) ? finish_phrase_end : sec_end;
            if (demo_step_dur_ms > play_timer_ms)
                t_off = -(int32_t)(demo_step_dur_ms - play_timer_ms);
        } else {
            start_s = (play_state == PLAY_IDLE) ? sec_start : play_step;
            end_s = sec_end;
            if (play_state != PLAY_IDLE && (now - fall_step_ms) < 160u && fall_step_dur_ms > 0u)
                t_off = (int32_t)(((160u - (now - fall_step_ms)) * fall_step_dur_ms) / 160u);
        }

        for (s = start_s; s < end_s && s < start_s + 20u; s++) {
            int16_t n = song_step_note(cfg.song, s);
            uint32_t dur = song_step_dur_ms(cfg.song, s);
            int32_t t0 = (int32_t)acc + t_off;
            int32_t gate = (int32_t)((dur * 80u) / 100u);
            int32_t t1 = t0 + (gate < 120 ? 120 : gate);
            acc += dur;
            if (t0 > (int32_t)WIN_MS) break;
            if (t1 <= 0) continue;
            if (n < 0 || !key_geom(n, base, &gx, &gw, &gblk)) continue;
            {
                int32_t y_bot = WF_BOT - 2 - (t0 * (WF_H - 4)) / (int32_t)WIN_MS;
                int32_t y_top = WF_BOT - 2 - (t1 * (WF_H - 4)) / (int32_t)WIN_MS;
                int32_t bh;
                uint16_t col = cfg.color_stickers ? STICKER_COL[n % 12] : (s == start_s ? COL_GOLD : COL_SKY);
                int is_cur = (s == start_s && play_state != PLAY_IDLE);
                if (y_bot > WF_BOT - 2) y_bot = WF_BOT - 2;
                if (y_bot - y_top < 11) y_top = y_bot - 11;
                if (y_top < WF_TOP + 1) y_top = WF_TOP + 1;
                bh = y_bot - y_top;
                if (bh <= 2) continue;
                /* Slight dim tint on idle preview so pressing PLAY pops */
                draw_clipped_rect(strip_y0, gx + 1, y_top, gw - 2, bh, col);
                /* Highlight border on the current active/target block */
                if (is_cur) {
                    uint16_t rim = (wrong_flash_ms > 0u) ? COL_CORAL : C_WHITE;
                    draw_clipped_rect(strip_y0, gx + 1, y_top, gw - 2, 2, rim);
                    draw_clipped_rect(strip_y0, gx + 1, y_bot - 2, gw - 2, 2, rim);
                    draw_clipped_rect(strip_y0, gx + 1, y_top, 1, bh, rim);
                    draw_clipped_rect(strip_y0, gx + gw - 2, y_top, 1, bh, rim);
                } else {
                    /* Crisp dark separator at bottom of each block so repeated notes stand apart */
                    draw_clipped_rect(strip_y0, gx + 1, y_bot - 1, gw - 2, 1, RGB(10, 14, 24));
                }
            }
        }
    }

    /* Hit line right above the 27-key keyboard */
    draw_clipped_rect(strip_y0, 0, WF_BOT - 2, 240, 2, hit_col);
}

static void draw_falling_view(void)
{
    char title[26], sust[12], bpm[8], songnum[10], big_note[8], sub[22];
    uint16_t sec_len = (sec_end > sec_start) ? (uint16_t)(sec_end - sec_start) : 0u;
    uint16_t rel_step = (play_step >= sec_start) ? (uint16_t)(play_step - sec_start) : 0u;
    int interactive = (play_state == PLAY_LEARN || play_state == PLAY_ECHO_WAIT
                       || play_state == PLAY_FINISH_WAIT || play_state == PLAY_SIMON_WAIT);
    int hidden = interactive && ((play_state == PLAY_SIMON_WAIT) ? !mem_revealed : (cfg.memory_mode && !mem_revealed));
    int is_simon = (cfg.mode == MODE_SIMON);
    int16_t show_note = -1;
    uint16_t box_bg = BG_CARD;
    uint16_t box_fg = C_WHITE;
    uint8_t st = (cfg.song < 64u) ? stars.song_stars[cfg.song] : 0u;
    uint32_t i;

    if (is_simon) {
        title[0] = 0;
        str_cat(title, sizeof title, "Simon Says");
    } else {
        song_title_text(cfg.song, title, sizeof title);
    }
    sustain_str(cfg.sustain_idx, sust, sizeof sust);
    int_str((int32_t)cfg.tempo, bpm);
    int_str((int32_t)(cfg.song + 1u), songnum);

    if (hidden) {
        big_note[0] = '?'; big_note[1] = 0;
        box_bg = RGB(46, 34, 72); box_fg = COL_PURP;
    } else if (interactive) {
        show_note = active_target_note();
        note_label(show_note, big_note, sizeof big_note);
        box_bg = (wrong_flash_ms > 0u) ? COL_CORAL : COL_GOLD;
        box_fg = BG_DARK;
    } else if (play_state == PLAY_DEMO || play_state == PLAY_ECHO_DEMO
               || play_state == PLAY_FINISH_DEMO || play_state == PLAY_SIMON_DEMO
               || play_state == PLAY_REC_PLAY) {
        show_note = demo_cur_note;
        note_label(show_note, big_note, sizeof big_note);
        box_bg = RGB(24, 50, 76); box_fg = COL_SKY;
    } else {
        show_note = last_played_note;
        note_label(show_note, big_note, sizeof big_note);
    }

    /* Compact sub-status text */
    sub[0] = 0;
    if (play_state == PLAY_FINISH_WAIT) {
        str_cat(sub, sizeof sub, "FINISH IT!");
    } else if (play_state == PLAY_ECHO_DEMO || play_state == PLAY_FINISH_DEMO) {
        str_cat(sub, sizeof sub, "LISTEN...");
    } else if (play_state == PLAY_SIMON_DEMO) {
        str_cat(sub, sizeof sub, "WATCH...");
    } else if (play_state == PLAY_SIMON_WAIT) {
        char n1[6], n2[6];
        int_str((int32_t)(simon_pos + 1u), n1);
        int_str((int32_t)simon_len, n2);
        str_cat(sub, sizeof sub, n1); str_cat(sub, sizeof sub, "/"); str_cat(sub, sizeof sub, n2);
    } else if (interactive) {
        char n1[6], n2[6];
        int_str((int32_t)(rel_step + 1u), n1);
        int_str((int32_t)sec_len, n2);
        str_cat(sub, sizeof sub, n1); str_cat(sub, sizeof sub, "/"); str_cat(sub, sizeof sub, n2);
    } else if (play_state == PLAY_DEMO || play_state == PLAY_REC_PLAY) {
        char n1[6], n2[6];
        int_str((int32_t)(rel_step + 1u), n1);
        int_str((int32_t)(sec_len ? sec_len : 1u), n2);
        str_cat(sub, sizeof sub, n1); str_cat(sub, sizeof sub, "/"); str_cat(sub, sizeof sub, n2);
    } else if (cfg.mode == MODE_FREE) {
        str_cat(sub, sizeof sub, "FREE PLAY");
    } else {
        str_cat(sub, sizeof sub, "PLAY / HOME:CARD");
    }

    /* Strip 0: y = 0..119 */
    cv_begin(240, 120, BG_DARK);
    draw_topbar();

    /* Compact Header Band (y = 25..53) */
    cv_rect(0, 24, 240, 31, BG_DARK);
    draw_icon12(5, 26, 2, is_simon ? ICON_STAR : song_icon_id(cfg.song));

    if (text_w(&FONT_S, title) <= 154)
        cv_text(36, 25, &FONT_S, title, C_WHITE);
    else
        cv_text(36, 26, &FONT_XS, title, C_WHITE);

    /* Mode mini pill + step/status + 3 stars */
    cv_rect(36, 41, 42, 12, play_state != PLAY_IDLE ? COL_MINT : BG_CARD);
    cv_text(36 + (42 - text_w(&FONT_T, MODE_NAMES[cfg.mode])) / 2, 42, &FONT_T, MODE_NAMES[cfg.mode],
            play_state != PLAY_IDLE ? BG_DARK : COL_GOLD);
    cv_text(82, 41, &FONT_XS, sub, interactive ? COL_GOLD : COL_SKY);
    if (play_state != PLAY_IDLE || cfg.mode == MODE_SIMON) {
        for (i = 0; i < 3u; i++) {
            uint8_t filled = is_simon ? (stars.simon_best >= (i + 1u) * 3u) : (i < st);
            draw_star7(164 + (int32_t)i * 9, 43, filled ? COL_GOLD : COL_LINE);
        }
    }

    /* Compact Target Note Box on right (x=194..235, y=26..52) */
    cv_rect(194, 26, 42, 27, box_bg);
    cv_text(194 + (42 - text_w(&FONT_S, big_note)) / 2, 30, &FONT_S, big_note, box_fg);
    if (cfg.color_stickers && !hidden && show_note >= 0 && show_note < 128) {
        cv_rect(194, 49, 42, 1, BG_DARK);
        cv_rect(194, 50, 42, 3, STICKER_COL[show_note % 12]);
    }

    draw_falling_notes_strip(0);
    cv_blit(0, 0);

    /* Strip 1: y = 120..239 */
    cv_begin(240, 120, BG_DARK);
    draw_falling_notes_strip(120);
    draw_keyboard(35);                   /* global y = 155..202 */
    draw_knob_bar(84, "SONG", songnum, "VOICE", VOICES[cfg.voice].short_name, "SUST", sust, "BPM", bpm);
    cv_blit(0, 120);
}

static void draw_main_view(void)
{
    char title[26], sust[12], bpm[8], songnum[10], big_note[8], prog_txt[22], sec_badge[16];
    uint16_t sec_len = (sec_end > sec_start) ? (uint16_t)(sec_end - sec_start) : 0u;
    uint16_t rel_step = (play_step >= sec_start) ? (uint16_t)(play_step - sec_start) : 0u;
    int interactive = (play_state == PLAY_LEARN || play_state == PLAY_ECHO_WAIT
                       || play_state == PLAY_FINISH_WAIT || play_state == PLAY_SIMON_WAIT);
    int hidden = interactive && ((play_state == PLAY_SIMON_WAIT) ? !mem_revealed : (cfg.memory_mode && !mem_revealed));
    int is_simon = (cfg.mode == MODE_SIMON);
    int16_t show_note = -1;
    uint16_t accent = VOICES[cfg.voice].accent;
    uint16_t box_bg = BG_CARD;
    uint16_t box_fg = C_WHITE;
    uint8_t st = (cfg.song < 64u) ? stars.song_stars[cfg.song] : 0u;
    uint32_t i;

    if (is_simon) {
        title[0] = 0;
        str_cat(title, sizeof title, "Simon Says");
    } else {
        song_title_text(cfg.song, title, sizeof title);
    }
    sustain_str(cfg.sustain_idx, sust, sizeof sust);
    int_str((int32_t)cfg.tempo, bpm);
    int_str((int32_t)(cfg.song + 1u), songnum);

    if (hidden) {
        big_note[0] = '?';
        big_note[1] = 0;
        box_bg = RGB(46, 34, 72);
        box_fg = COL_PURP;
    } else if (interactive) {
        show_note = active_target_note();
        note_label(show_note, big_note, sizeof big_note);
        box_bg = (wrong_flash_ms > 0u) ? COL_CORAL : COL_GOLD;
        box_fg = BG_DARK;
    } else if (play_state == PLAY_DEMO || play_state == PLAY_ECHO_DEMO
               || play_state == PLAY_FINISH_DEMO || play_state == PLAY_SIMON_DEMO
               || play_state == PLAY_REC_PLAY) {
        show_note = demo_cur_note;
        note_label(show_note, big_note, sizeof big_note);
        box_bg = (play_state == PLAY_ECHO_DEMO || play_state == PLAY_FINISH_DEMO || play_state == PLAY_SIMON_DEMO)
                 ? RGB(26, 56, 82) : BG_CARD;
        box_fg = (play_state == PLAY_ECHO_DEMO || play_state == PLAY_FINISH_DEMO || play_state == PLAY_SIMON_DEMO)
                 ? COL_SKY : C_WHITE;
    } else {
        show_note = last_played_note;
        note_label(show_note, big_note, sizeof big_note);
    }

    /* Top strip: y = 0..119 */
    cv_begin(240, 120, BG_DARK);
    draw_topbar();

    /* Mode badge */
    cv_rect(8, 30, 50, 18, play_state != PLAY_IDLE ? COL_MINT : BG_CARD);
    cv_text(8 + (50 - text_w(&FONT_XS, MODE_NAMES[cfg.mode])) / 2, 33, &FONT_XS, MODE_NAMES[cfg.mode],
            play_state != PLAY_IDLE ? BG_DARK : COL_GOLD);

    /* Section / Tier / Simon Best badge */
    sec_badge[0] = 0;
    if (is_simon) {
        char nb[8];
        int_str((int32_t)stars.simon_best, nb);
        str_cat(sec_badge, sizeof sec_badge, "BEST ");
        str_cat(sec_badge, sizeof sec_badge, nb);
    } else if (cfg.pat_size == PAT_FULL) {
        const char *tier = cfg.song < NSONGS ? SONGS[cfg.song].tier
                         : song_is_custom(cfg.song) ? "CUSTOM" : "MY REC";
        str_cat(sec_badge, sizeof sec_badge, tier);
    } else if (cfg.pat_size == PAT_GROW) {
        char n[8];
        int_str((int32_t)sec_len, n);
        str_cat(sec_badge, sizeof sec_badge, "GROW ");
        str_cat(sec_badge, sizeof sec_badge, n);
        str_cat(sec_badge, sizeof sec_badge, "n");
    } else {
        char n1[6], n2[6];
        int_str((int32_t)(sec_idx + 1u), n1);
        int_str((int32_t)sec_count, n2);
        str_cat(sec_badge, sizeof sec_badge, "S");
        str_cat(sec_badge, sizeof sec_badge, n1);
        str_cat(sec_badge, sizeof sec_badge, "/");
        str_cat(sec_badge, sizeof sec_badge, n2);
    }
    cv_rect(62, 30, 64, 18, BG_CARD);
    cv_text(62 + (64 - text_w(&FONT_XS, sec_badge)) / 2, 33, &FONT_XS, sec_badge,
            cfg.pat_size == PAT_FULL && !is_simon ? COL_SKY : COL_GOLD);

    /* Memorize badge */
    cv_rect(130, 30, 36, 18, cfg.memory_mode ? COL_PURP : BG_CARD);
    cv_text(130 + (36 - text_w(&FONT_XS, "MEM")) / 2, 33, &FONT_XS, "MEM",
            cfg.memory_mode ? BG_DARK : COL_MUTED);

    /* Voice badge */
    cv_rect(170, 30, 62, 18, BG_CARD);
    cv_text(170 + (62 - text_w(&FONT_XS, VOICES[cfg.voice].short_name)) / 2, 33, &FONT_XS,
            VOICES[cfg.voice].short_name, accent);

    /* Big Song Title Card (with 28x28 Pixel Icon + Title + Status + Stars + Progress) */
    cv_rect(8, 54, 158, 58, BG_CARD);
    draw_icon12(12, 58, 2, is_simon ? ICON_STAR : song_icon_id(cfg.song));

    if (text_w(&FONT_S, title) <= 120)
        cv_text(44, 59, &FONT_S, title, C_WHITE);
    else
        cv_text(44, 61, &FONT_XS, title, C_WHITE);

    if (wrong_flash_ms > 0u) {
        char nl[8];
        note_label(active_target_note(), nl, sizeof nl);
        prog_txt[0] = 0;
        str_cat(prog_txt, sizeof prog_txt, "TRY ");
        str_cat(prog_txt, sizeof prog_txt, nl);
        cv_text(44, 77, &FONT_XS, prog_txt, COL_CORAL);
    } else if (timing_flash_ms > 0u && timing_status != TIME_NONE) {
        const char *tt = timing_status == TIME_EARLY ? "TOO FAST!" :
                         timing_status == TIME_LATE ? "TOO SLOW!" : "ON TIME!";
        uint16_t tc = timing_status == TIME_EARLY ? COL_GOLD :
                      timing_status == TIME_LATE ? COL_CORAL : COL_MINT;
        cv_text(44, 77, &FONT_XS, tt, tc);
    } else if (play_state == PLAY_SIMON_DEMO) {
        char n1[8];
        int_str((int32_t)simon_len, n1);
        prog_txt[0] = 0;
        str_cat(prog_txt, sizeof prog_txt, "WATCH ");
        str_cat(prog_txt, sizeof prog_txt, n1);
        str_cat(prog_txt, sizeof prog_txt, "...");
        cv_text(44, 77, &FONT_XS, prog_txt, COL_SKY);
    } else if (play_state == PLAY_SIMON_GAP || play_state == PLAY_SIMON_WAIT) {
        char n1[8], n2[8];
        int_str((int32_t)(simon_pos + 1u), n1);
        int_str((int32_t)simon_len, n2);
        prog_txt[0] = 0;
        str_cat(prog_txt, sizeof prog_txt, "TURN ");
        str_cat(prog_txt, sizeof prog_txt, n1);
        str_cat(prog_txt, sizeof prog_txt, "/");
        str_cat(prog_txt, sizeof prog_txt, n2);
        cv_text(44, 77, &FONT_XS, prog_txt, COL_PURP);
    } else if (play_state == PLAY_FINISH_DEMO) {
        cv_text(44, 77, &FONT_XS, "LISTEN...", COL_SKY);
    } else if (play_state == PLAY_FINISH_WAIT) {
        cv_text(44, 77, &FONT_XS, "FINISH IT!", COL_GOLD);
    } else if (play_state == PLAY_ECHO_DEMO) {
        cv_text(44, 77, &FONT_XS, "LISTEN...", COL_SKY);
    } else if (play_state == PLAY_ECHO_GAP) {
        cv_text(44, 77, &FONT_XS, "YOUR TURN!", COL_GOLD);
    } else if (play_state == PLAY_PASS_DONE) {
        cv_text(44, 77, &FONT_XS, section_mistakes == 0 ? "NICE! NEXT..." : "TRY AGAIN...",
                section_mistakes == 0 ? COL_MINT : COL_GOLD);
    } else if (interactive) {
        char n1[8], n2[8];
        int_str((int32_t)(rel_step + 1u), n1);
        int_str((int32_t)sec_len, n2);
        prog_txt[0] = 0;
        str_cat(prog_txt, sizeof prog_txt, hidden ? "MEM " : "NOTE ");
        str_cat(prog_txt, sizeof prog_txt, n1);
        str_cat(prog_txt, sizeof prog_txt, "/");
        str_cat(prog_txt, sizeof prog_txt, n2);
        cv_text(44, 77, &FONT_XS, prog_txt, hidden ? COL_PURP : COL_GOLD);
    } else if (play_state == PLAY_DEMO || play_state == PLAY_REC_PLAY) {
        cv_text(44, 77, &FONT_XS, "WATCH LIGHTS!", COL_MINT);
    } else if (rec_state != REC_OFF) {
        char evn[12];
        int_str((int32_t)(rec_work.count / 2u), evn);
        prog_txt[0] = 0;
        str_cat(prog_txt, sizeof prog_txt, "NOTES: ");
        str_cat(prog_txt, sizeof prog_txt, evn);
        cv_text(44, 77, &FONT_XS, prog_txt, COL_CORAL);
    } else {
        cv_text(44, 77, &FONT_XS, is_simon ? "PRESS PLAY!" : "PLAY OR REC", COL_MUTED);
    }

    /* Bottom row inside Song Card: 3 Stars on left + Progress bar on right */
    for (i = 0; i < 3u; i++) {
        uint8_t filled = is_simon ? (stars.simon_best >= (i + 1u) * 3u) : (i < st);
        draw_star7(13 + (int32_t)i * 9, 98, filled ? COL_GOLD : COL_LINE);
    }
    cv_rect(44, 99, 116, 6, COL_LINE);
    if (is_simon && simon_len > 0 && play_state == PLAY_SIMON_WAIT) {
        int32_t pw = (int32_t)((uint32_t)simon_pos * 116u / (uint32_t)simon_len);
        if (pw > 116) pw = 116;
        cv_rect(44, 99, pw, 6, COL_PURP);
    } else if (sec_len > 0 && play_state != PLAY_IDLE && play_state != PLAY_REC_PLAY) {
        int32_t pw = (int32_t)((uint32_t)rel_step * 116u / (uint32_t)sec_len);
        if (pw > 116) pw = 116;
        cv_rect(44, 99, pw, 6, interactive ? (hidden ? COL_PURP : COL_GOLD) : COL_MINT);
    }

    /* Big Note Box on right (with Rainbow Sticker Accent Bar) */
    cv_rect(172, 54, 60, 58, box_bg);
    cv_text(172 + (60 - text_w(&FONT_L, big_note)) / 2, 63, &FONT_L, big_note, box_fg);
    if (cfg.color_stickers && !hidden && show_note >= 0 && show_note < 128) {
        cv_rect(172, 106, 60, 1, BG_DARK);
        cv_rect(172, 107, 60, 5, STICKER_COL[show_note % 12]);
    }
    cv_blit(0, 0);

    /* Bottom strip: y = 120..239 */
    cv_begin(240, 120, BG_DARK);
    cv_text(8, 4, &FONT_XS, "ENV:MEM LFO:MET ARP:PAT FX:SND", COL_MUTED);
    draw_keyboard(24);
    draw_knob_bar(84, "SONG", songnum, "VOICE", VOICES[cfg.voice].short_name, "SUST", sust, "BPM", bpm);
    cv_blit(0, 120);
}

static void draw_practice_view(void)
{
    char line[36], sec_s[12], bpm[8], n1[8], n2[8], n3[8];
    uint16_t total = song_step_count(cfg.song);
    uint16_t len = (sec_end > sec_start) ? (uint16_t)(sec_end - sec_start) : 0u;

    int_str((int32_t)cfg.tempo, bpm);
    int_str((int32_t)(sec_idx + 1u), n1);
    int_str((int32_t)sec_count, n2);
    sec_s[0] = 0;
    str_cat(sec_s, sizeof sec_s, n1);
    str_cat(sec_s, sizeof sec_s, "/");
    str_cat(sec_s, sizeof sec_s, n2);

    /* Top strip: Pattern Size + Section Picker + Visual Song Timeline */
    cv_begin(240, 120, BG_DARK);
    draw_topbar();
    cv_text(10, 30, &FONT_S, "PRACTICE & PATTERNS", COL_GOLD);

    cv_rect(10, 50, 220, 64, BG_CARD);
    line[0] = 0;
    str_cat(line, sizeof line, "PATTERN (K2): ");
    str_cat(line, sizeof line, PAT_DESC[cfg.pat_size]);
    cv_text(18, 56, &FONT_XS, line, COL_SKY);

    int_str((int32_t)len, n3);
    line[0] = 0;
    str_cat(line, sizeof line, "SECTION (K1/OCT): ");
    str_cat(line, sizeof line, sec_s);
    str_cat(line, sizeof line, " (");
    str_cat(line, sizeof line, n3);
    str_cat(line, sizeof line, "n)");
    cv_text(18, 74, &FONT_XS, line, COL_GOLD);

    /* Visual slice of song */
    cv_rect(18, 94, 204, 12, COL_LINE);
    if (total > 0 && sec_end > sec_start) {
        int32_t sx = 18 + (int32_t)((uint32_t)sec_start * 204u / (uint32_t)total);
        int32_t sw = (int32_t)((uint32_t)len * 204u / (uint32_t)total);
        if (sw < 6) sw = 6;
        if (sx + sw > 222) sw = 222 - sx;
        cv_rect(sx, 94, sw, 12, COL_GOLD);
        if (play_state != PLAY_IDLE && play_step >= sec_start && play_step < sec_end) {
            int32_t px = 18 + (int32_t)((uint32_t)play_step * 204u / (uint32_t)total);
            cv_rect(px, 94, 4, 12, COL_MINT);
        }
    }
    cv_blit(0, 0);

    /* Bottom strip: Timing, Repeat, Memorize, Metronome & Stars */
    cv_begin(240, 120, BG_DARK);
    cv_rect(10, 4, 220, 74, BG_CARD);

    line[0] = 0;
    str_cat(line, sizeof line, "TIMING (K3): ");
    str_cat(line, sizeof line, TIMING_NAMES[cfg.timing_mode]);
    cv_text(18, 12, &FONT_XS, line, cfg.timing_mode ? COL_MINT : COL_MUTED);

    cv_text(146, 12, &FONT_XS, cfg.loop_sec ? "RPT(SEL):ON" : "RPT(SEL):OFF",
            cfg.loop_sec ? COL_GOLD : COL_MUTED);

    cv_text(18, 32, &FONT_XS, cfg.memory_mode ? "MEM(ENV): ON" : "MEM(ENV): OFF",
            cfg.memory_mode ? COL_PURP : COL_MUTED);

    cv_text(132, 32, &FONT_XS, cfg.metronome ? "MET(LFO): ON" : "MET(LFO): OFF",
            cfg.metronome ? COL_SKY : COL_MUTED);

    draw_star7(18, 55, COL_GOLD);
    int_str((int32_t)stars_total(), n1);
    int_str((int32_t)stars.simon_best, n2);
    int_str((int32_t)stars.best_streak, n3);
    line[0] = 0;
    str_cat(line, sizeof line, n1);
    str_cat(line, sizeof line, "  SIMON:");
    str_cat(line, sizeof line, n2);
    str_cat(line, sizeof line, "  STRK:");
    str_cat(line, sizeof line, n3);
    cv_text(29, 54, &FONT_XS, line, COL_GOLD);

    draw_knob_bar(84, "SEC", sec_s, "PAT", PAT_NAMES[cfg.pat_size],
                  "TIME", TIMING_NAMES[cfg.timing_mode], "BPM", bpm);
    cv_blit(0, 120);
}

static void draw_fx_view(void)
{
    char sust[16];
    int32_t bar_w;
    sustain_str(cfg.sustain_idx, sust, sizeof sust);
    bar_w = (int32_t)((uint32_t)cfg.sustain_idx * 204u / (NSUSTAIN - 1u));

    cv_begin(240, 120, BG_DARK);
    draw_topbar();
    cv_text(10, 32, &FONT_S, "SOUND & SUSTAIN", COL_GOLD);
    cv_text(10, 54, &FONT_XS, "19 DRY & SCULPTED PIANO VOICES", COL_MUTED);

    cv_rect(10, 72, 220, 42, BG_CARD);
    cv_text(18, 78, &FONT_XS, "INSTRUMENT (K2 / PRESET)", COL_MUTED);
    cv_text(18, 93, &FONT_S, VOICES[cfg.voice].name, VOICES[cfg.voice].accent);
    cv_blit(0, 0);

    cv_begin(240, 120, BG_DARK);
    cv_rect(10, 4, 220, 76, BG_CARD);
    cv_text(18, 10, &FONT_XS, "DEFAULT SUSTAIN (K3)", COL_MUTED);
    cv_text(168, 10, &FONT_S, sust, COL_MINT);
    cv_rect(18, 30, 204, 10, COL_LINE);
    if (bar_w > 0)
        cv_rect(18, 30, bar_w, 10, COL_MINT);
    cv_text(18, 46, &FONT_XS, cfg.guide_next ? "SEL:HINT ON" : "SEL:HINT OFF", COL_SKY);
    cv_text(122, 46, &FONT_XS, cfg.chords ? "K4:CHORDS ON" : "K4:CHORDS OFF", COL_MINT);
    cv_text(18, 62, &FONT_XS, cfg.wrong_sound ? "K1:ALERT ON" : "K1:ALERT OFF", COL_GOLD);
    cv_text(122, 62, &FONT_XS, cfg.color_stickers ? "EDT:STICKR ON" : "EDT:STICKR OFF", COL_PURP);

    draw_knob_bar(84, "ALRT", cfg.wrong_sound ? "ON" : "OFF", "VOICE", VOICES[cfg.voice].short_name,
                  "SUST", sust, "CHRD", cfg.chords ? "ON" : "OFF");
    cv_blit(0, 120);
}

static void draw_rec_view(void)
{
    uint32_t i;
    char cnt[24];

    cv_begin(240, 120, BG_DARK);
    draw_topbar();
    cv_text(10, 30, &FONT_S, "MY RECORDINGS", COL_CORAL);
    cv_text(10, 48, &FONT_XS, "REC:RECORD  PLAY:HEAR  SEL:CLEAR", COL_MUTED);

    for (i = 0; i < 2u; i++) {
        int32_t y = 66 + (int32_t)i * 26;
        uint16_t notes = rec_note_on_count((uint8_t)i);
        int sel = (cfg.rec_slot == i);
        cv_rect(10, y, 220, 22, sel ? COL_GOLD : BG_CARD);
        cnt[0] = 0;
        str_cat(cnt, sizeof cnt, "SLOT ");
        {
            char n[4];
            int_str((int32_t)(i + 1u), n);
            str_cat(cnt, sizeof cnt, n);
        }
        cv_text(18, y + 4, &FONT_S, cnt, sel ? BG_DARK : C_WHITE);
        if (notes > 0) {
            char n[8];
            cnt[0] = 0;
            int_str((int32_t)notes, n);
            str_cat(cnt, sizeof cnt, n);
            str_cat(cnt, sizeof cnt, " notes");
            cv_text(140, y + 5, &FONT_XS, cnt, sel ? BG_DARK : COL_MINT);
        } else {
            cv_text(154, y + 5, &FONT_XS, "Empty", sel ? BG_DARK : COL_MUTED);
        }
    }
    cv_blit(0, 0);

    cv_begin(240, 120, BG_DARK);
    for (i = 2u; i < NREC_SLOTS; i++) {
        int32_t y = 0 + (int32_t)(i - 2u) * 26;
        uint16_t notes = rec_note_on_count((uint8_t)i);
        int sel = (cfg.rec_slot == i);
        cv_rect(10, y, 220, 22, sel ? COL_GOLD : BG_CARD);
        cnt[0] = 0;
        str_cat(cnt, sizeof cnt, "SLOT ");
        {
            char n[4];
            int_str((int32_t)(i + 1u), n);
            str_cat(cnt, sizeof cnt, n);
        }
        cv_text(18, y + 4, &FONT_S, cnt, sel ? BG_DARK : C_WHITE);
        if (notes > 0) {
            char n[8];
            cnt[0] = 0;
            int_str((int32_t)notes, n);
            str_cat(cnt, sizeof cnt, n);
            str_cat(cnt, sizeof cnt, " notes");
            cv_text(140, y + 5, &FONT_XS, cnt, sel ? BG_DARK : COL_MINT);
        } else {
            cv_text(154, y + 5, &FONT_XS, "Empty", sel ? BG_DARK : COL_MUTED);
        }
    }
    {
        char cn[8];
        int_str((int32_t)custom_song_count_used(), cn);
        cnt[0] = 0;
        str_cat(cnt, sizeof cnt, "CUSTOM SONGS LOADED: ");
        str_cat(cnt, sizeof cnt, cn);
        str_cat(cnt, sizeof cnt, "/16");
        cv_text(10, 58, &FONT_XS, cnt, COL_SKY);
    }
    {
        char snum[8], sust[12];
        int_str((int32_t)(cfg.rec_slot + 1u), snum);
        sustain_str(cfg.sustain_idx, sust, sizeof sust);
        draw_knob_bar(84, "SLOT", snum, "VOICE", VOICES[cfg.voice].short_name, "SUST", sust, "HOME", "BACK");
    }
    cv_blit(0, 120);
}

static void draw_ble_view(void)
{
    char title[36], name[24], line[34];
    int count = btdev_count();
    int pick = btdev_pick();
    int i;

    cv_begin(240, 120, BG_DARK);
    draw_topbar();
    cv_text(10, 30, &FONT_S, "BLUETOOTH & DUET", COL_SKY);
    cv_text(10, 48, &FONT_XS, cfg.ble_off ? "RADIO: OFF (SEL TO ENABLE)" :
            plat_ble_connected() ? "HOST: CONNECTED" : "HOST: ADVERTISING",
            cfg.ble_off ? COL_CORAL : plat_ble_connected() ? COL_MINT : COL_GOLD);

    btdev_title(title);
    cv_text(10, 66, &FONT_XS, title, C_WHITE);

    if (count == 0) {
        cv_text(10, 88, &FONT_XS, cfg.ble_off ? "Bluetooth is off" : "Scanning for BLE MIDI...", COL_MUTED);
    } else {
        for (i = 0; i < count && i < 2; i++) {
            int rssi = 0;
            int32_t y = 84 + i * 17;
            if (btdev_found(i, name, &rssi)) {
                cv_rect(10, y, 220, 15, i == pick ? COL_GOLD : BG_CARD);
                cv_text(16, y + 2, &FONT_XS, name, i == pick ? BG_DARK : C_WHITE);
            }
        }
    }
    cv_blit(0, 0);

    cv_begin(240, 120, BG_DARK);
    cv_rect(10, 4, 220, 56, BG_CARD);
    line[0] = 0;
    str_cat(line, sizeof line, "DUET VOICE (K2): ");
    str_cat(line, sizeof line, DUET_NAMES[cfg.duet_mode < NDUET_MODES ? cfg.duet_mode : 0]);
    cv_text(18, 10, &FONT_XS, line, cfg.duet_mode ? COL_MINT : COL_MUTED);

    line[0] = 0;
    str_cat(line, sizeof line, "SLEEP DIM (K3): ");
    str_cat(line, sizeof line, SLEEP_NAMES[cfg.sleep_idx < NSLEEP ? cfg.sleep_idx : 0]);
    cv_text(18, 27, &FONT_XS, line, COL_SKY);

    line[0] = 0;
    str_cat(line, sizeof line, "IDLE WAVE (K4): ");
    str_cat(line, sizeof line, cfg.idle_anim ? "ON" : "OFF");
    cv_text(18, 44, &FONT_XS, line, cfg.idle_anim ? COL_GOLD : COL_MUTED);

    cv_text(10, 66, &FONT_XS, "K1:BLE  SAVE:LINK  SEL:BT ON/OFF", COL_MUTED);
    {
        const char *st = cfg.ble_off ? "OFF" : btdev_ready() ? "LINK" : "ON";
        draw_knob_bar(84, "BLE", st, "DUET", DUET_NAMES[cfg.duet_mode < NDUET_MODES ? cfg.duet_mode : 0],
                      "DIM", SLEEP_NAMES[cfg.sleep_idx < NSLEEP ? cfg.sleep_idx : 0],
                      "WAVE", cfg.idle_anim ? "ON" : "OFF");
    }
    cv_blit(0, 120);
}

static void sync_state_midi(void)
{
    uint8_t song_v = cfg.song & 0x7Fu;
    uint8_t mode_v = cfg.mode & 0x7Fu;
    uint8_t bpm_v = (uint8_t)((cfg.tempo / 2u) & 0x7Fu);
    uint8_t st_v = play_state & 0x7Fu;
    uint8_t step_v = (uint8_t)(play_step & 0x7Fu);

    /* PLAY says the song, mode and tempo again: a browser that connected since never heard them */
    if (ui.sync_state <= PLAY_IDLE && st_v != PLAY_IDLE)
        ui.sync_song = ui.sync_mode = ui.sync_tempo = -1;

    if (ui.sync_song != (int16_t)song_v) {
        ui.sync_song = (int16_t)song_v;
        plat_midi_send(0x0Bu | ((0xB0u | MIDI_CTL_CH) << 8) | (MIDI_CC_SYNC_SONG << 16) | ((uint32_t)song_v << 24), TO_USB | TO_BLE);
    }
    if (ui.sync_mode != (int16_t)mode_v) {
        ui.sync_mode = (int16_t)mode_v;
        plat_midi_send(0x0Bu | ((0xB0u | MIDI_CTL_CH) << 8) | (MIDI_CC_SYNC_MODE << 16) | ((uint32_t)mode_v << 24), TO_USB | TO_BLE);
    }
    if (ui.sync_tempo != (int16_t)bpm_v) {
        ui.sync_tempo = (int16_t)bpm_v;
        plat_midi_send(0x0Bu | ((0xB0u | MIDI_CTL_CH) << 8) | (MIDI_CC_SYNC_TEMPO << 16) | ((uint32_t)bpm_v << 24), TO_USB | TO_BLE);
    }
    if (ui.sync_state != (int16_t)st_v) {
        ui.sync_state = (int16_t)st_v;
        plat_midi_send(0x0Bu | ((0xB0u | MIDI_CTL_CH) << 8) | (MIDI_CC_SYNC_STATE << 16) | ((uint32_t)st_v << 24), TO_USB | TO_BLE);
    }
    if (ui.sync_step != (int16_t)step_v) {
        ui.sync_step = (int16_t)step_v;
        plat_midi_send(0x0Bu | ((0xB0u | MIDI_CTL_CH) << 8) | (MIDI_CC_SYNC_STEP << 16) | ((uint32_t)step_v << 24), TO_USB | TO_BLE);
    }
}

static void ui_init(void)
{
    palette_set(2u);
    ui.view = VIEW_MAIN;
    ui.keys = 0;
    ui.btn = 0;
    ui.msg[0][0] = 0;
    ui.msg[1][0] = 0;
    ui.msg_until = 0;
    ui.idle_led_ms = 0;
    ui.last_master_cc = -1;
    ui.last_master_ms = 0;
    ui.sync_song = -1;
    ui.sync_mode = -1;
    ui.sync_tempo = -1;
    ui.sync_state = -1;
    ui.sync_step = -1;
    ui_need_redraw = 1;
    update_leds();
}

static void ui_frame(void)
{
    uint32_t now = plat_ms();
    ui_input_step();
    stars_flush_if_dirty();
    sync_state_midi();

    /* Auto-dim backlight sleep check */
    if (!is_asleep && cfg.sleep_idx > 0u && cfg.sleep_idx < NSLEEP
        && play_state == PLAY_IDLE && rec_state == REC_OFF) {
        uint32_t lim_ms = (uint32_t)SLEEP_MINS[cfg.sleep_idx] * 60000u;
        if ((now - last_activity_ms) >= lim_ms) {
            is_asleep = 1;
            plat_backlight(PLAT_BACKLIGHT_MIN);
            update_leds();
        }
    }

    /* Idle Wave LED refresh every ~90 ms after 15 s idle */
    if (cfg.idle_anim && !is_asleep && play_state == PLAY_IDLE && rec_state == REC_OFF
        && (now - last_activity_ms) >= 15000u && (now - ui.idle_led_ms) >= 90u) {
        ui.idle_led_ms = now;
        update_leds();
    }

    /* 30 FPS smooth animation when Falling Notes waterfall is actively scrolling or trails are rising */
    if (ui.view == VIEW_MAIN && !cfg.classic_view && !is_asleep) {
        int animating = (play_state == PLAY_DEMO || play_state == PLAY_ECHO_DEMO
                         || play_state == PLAY_FINISH_DEMO || play_state == PLAY_SIMON_DEMO)
                        || (play_state != PLAY_IDLE && (now - fall_step_ms) < 200u)
                        || (play_state == PLAY_IDLE && has_active_trails(now));
        if (animating && (now - ui.redraw_ms) >= 33u)
            ui_need_redraw = 1;
    }

    if (ui.msg_until && (int32_t)(ui.msg_until - now) <= 0) {
        ui.msg_until = 0;
        ui_need_redraw = 1;
    }
    if (ui.view == VIEW_BLE && (now - ui.redraw_ms) >= 350u)
        ui_need_redraw = 1;
    if (rec_state == REC_ARMED && (now - ui.redraw_ms) >= 250u)
        ui_need_redraw = 1;
    if (!ui_need_redraw)
        return;
    ui_need_redraw = 0;
    ui.redraw_ms = now;
    switch (ui.view) {
    case VIEW_FX:       draw_fx_view(); break;
    case VIEW_REC:      draw_rec_view(); break;
    case VIEW_BLE:      draw_ble_view(); break;
    case VIEW_PRACTICE: draw_practice_view(); break;
    default:            if (cfg.classic_view) draw_main_view(); else draw_falling_view(); break;
    }
    ann_tick(now);
}

static void ui_input_only(void)
{
    ui_input_step();
}
