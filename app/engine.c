/* SPDX-License-Identifier: MPL-2.0
 * Little Keys — Musical engine: dry Sonivox EAS piano, software default sustain,
 * 22-song Learn/Demo/Echo player with sections & progressive pattern growth,
 * wrong-key & timing alerts, Memorize reveal-on-mistake, woodblock metronome,
 * 4-slot flash recorder, and BLE/USB/TRS MIDI. */

#include "voices.h"
#include "songs.h"

config_t cfg;
rec_slot_t rec_slots[NREC_SLOTS];
uint8_t cfg_dirty;

/* Runtime playback states shared between main loop and 1 kHz app_tick() */
enum {
    PLAY_IDLE = 0,
    PLAY_LEARN = 1,
    PLAY_DEMO = 2,
    PLAY_REC_PLAY = 3,
    PLAY_ECHO_DEMO = 4,                  /* Echo: FM-1 plays pattern once */
    PLAY_ECHO_GAP = 5,                   /* Echo: short pause ("YOUR TURN!") */
    PLAY_ECHO_WAIT = 6,                  /* Echo: user repeats pattern */
    PLAY_PASS_DONE = 7                   /* Brief pause before repeat / grow */
};
enum { REC_OFF = 0, REC_ARMED = 1, REC_ACTIVE = 2 };
enum { TIME_NONE = 0, TIME_GOOD = 1, TIME_EARLY = 2, TIME_LATE = 3 };
enum { PASS_NONE = 0, PASS_DONE = 1, PASS_GREW = 2, PASS_RETRY = 3, PASS_YOUR_TURN = 4 };

static volatile uint8_t in_tick;
static volatile uint8_t synth_ok;

/* Active note tracking for default sustain + LED display */
static uint8_t note_held[128];           /* 1 if physically held by user / MIDI in */
static uint16_t note_rel_ms[128];        /* ms remaining until delayed Note Off */
static uint8_t demo_held[128];           /* 1 if currently sounded by demo/rec playback */
static uint8_t ext_cc64;                 /* external sustain pedal state */

/* Playback, Section & Progressive Pattern state */
static uint8_t play_state;               /* PLAY_* */
static uint16_t play_step;               /* current note index (or rec event index in PLAY_REC_PLAY) */
static uint8_t sec_idx;                  /* selected section index 0..sec_count-1 */
static uint8_t grow_lvl;                 /* progressive growth level 0..3 (PAT_GROW) */
static uint16_t sec_start;               /* active section start note (inclusive) */
static uint16_t sec_end;                 /* active section end note (exclusive) */
static uint8_t sec_count;                /* number of sections in current song & pat_size */
static uint32_t play_timer_ms;           /* countdown ms to next demo/echo/rec event */
static int16_t demo_cur_note = -1;       /* currently lit/sounding demo note */
static uint16_t demo_gate_ms;            /* remaining gate time before demo note-off */
static uint8_t celebrate_step;           /* 0 = idle, 1..5 = celebration chime */
static uint16_t celebrate_ms;
static uint8_t pass_event;               /* PASS_* event for UI toast */
static uint8_t pass_next_state;          /* next play_state after PLAY_PASS_DONE */

/* Memorize, Wrong-Key, Correct-Flash & On-Time Alert state */
static uint8_t mem_revealed;             /* 1 = right key revealed after wrong press in Memorize mode */
static int16_t wrong_note = -1;          /* last wrong MIDI note pressed */
static uint16_t wrong_flash_ms;          /* ms remaining for wrong-key red flash & banner */
static uint16_t correct_flash_ms;        /* ms remaining for fast bright flash on correct key press */
static uint16_t section_mistakes;        /* wrong key count in current pass */
static uint16_t total_mistakes;          /* cumulative wrong keys since transport_start */
static uint8_t timing_armed;             /* 1 = timing clock running for next expected note */
static uint32_t step_anchor_ms;          /* plat_ms() when previous step was played */
static uint32_t step_expected_ms;        /* expected ms until current step */
static uint8_t late_alerted;             /* 1 = live late alert already fired for current step */
static uint8_t timing_status;            /* TIME_NONE / TIME_GOOD / TIME_EARLY / TIME_LATE */
static uint16_t timing_flash_ms;         /* ms remaining for timing badge on screen */
static uint16_t timing_red_ms;           /* ms remaining for brief red PLAY LED flash on off-beat */
static uint16_t section_on_time;         /* on-time note count in current pass */
static uint16_t section_timing_misses;   /* early/late note count in current pass */

/* Metronome state (Ch 10 woodblock + LFO LED beat pulse) */
static uint32_t metro_ms;                /* ms remaining until next beat */
static uint8_t metro_beat;               /* next beat index 0..3 */
static uint8_t metro_cur_beat;           /* currently lit beat 0..3 */
static uint16_t metro_led_ms;            /* ms remaining for LFO LED beat flash */
static uint32_t metro_ticks;             /* total metronome beats fired (for host tests) */

/* Recording state */
static uint8_t rec_state;                /* REC_OFF / REC_ARMED / REC_ACTIVE */
static uint32_t rec_last_ms;             /* plat_ms() of previous recorded event */
static rec_slot_t rec_work;              /* working buffer while recording */

/* Live MIDI / UI indicators + Ch 16 remote panel control (USB & Bluetooth MIDI) */
static volatile uint32_t midi_in_count;
static volatile uint32_t midi_in_last_ms;
static volatile uint8_t midi_in_last_port;
static uint32_t midi_btn_press;          /* pending virtual button presses from Ch 16 MIDI */
static int32_t midi_enc_delta[NE];       /* pending virtual encoder detents from Ch 16 MIDI */
static int16_t last_played_note = -1;
static uint8_t ui_need_redraw = 1;

static uint32_t lock_enter(void) { return in_tick ? 0u : plat_lock(); }
static void lock_leave(uint32_t f) { if (!in_tick) plat_unlock(f); }

/* Low-level write to Sonivox EAS (must be called under lock or inside app_tick) */
static void eas_raw(uint32_t st, uint32_t d1, uint32_t d2)
{
    if (synth_ok)
        gm_midi(st, d1, d2);
}

static void apply_voice_locked(uint8_t voice_idx)
{
    uint8_t prog = VOICES[voice_idx % NVOICES].gm_prog;
    eas_raw(0xC0u, prog, 0u);
    eas_raw(0xB0u, 7u, 118u);            /* clean piano channel volume */
    eas_raw(0xB0u, 91u, 0u);             /* reverb send = 0 */
    eas_raw(0xB0u, 93u, 0u);             /* chorus send = 0 */
    eas_raw(0xB9u, 7u, 110u);            /* Ch 10 percussion (metronome + alert cues) */
    eas_raw(0xB9u, 91u, 0u);
    eas_raw(0xB9u, 93u, 0u);
}

static void apply_voice(uint8_t voice_idx)
{
    uint32_t f = lock_enter();
    apply_voice_locked(voice_idx);
    lock_leave(f);
}

static void clear_all_notes_locked(void)
{
    uint32_t i;
    for (i = 0; i < 128u; i++) {
        if (note_held[i] || note_rel_ms[i] || demo_held[i])
            eas_raw(0x80u, i, 0u);
        note_held[i] = 0;
        note_rel_ms[i] = 0;
        demo_held[i] = 0;
    }
    demo_cur_note = -1;
    demo_gate_ms = 0;
    ext_cc64 = 0;
    eas_raw(0xB0u, 64u, 0u);
    eas_raw(0xB0u, 123u, 0u);
}

static void clear_all_notes(void)
{
    uint32_t f = lock_enter();
    clear_all_notes_locked();
    lock_leave(f);
}

static void alert_wrong_sound_locked(void)
{
    if (cfg.wrong_sound)
        eas_raw(0x99u, 64u, 96u);        /* GM Low Conga: warm unmistakable "oops" bonk */
}

static void alert_timing_sound_locked(void)
{
    if (cfg.wrong_sound)
        eas_raw(0x99u, 75u, 78u);        /* GM Claves: crisp off-beat tap */
}

static void metronome_reset_locked(void)
{
    metro_beat = 0;
    metro_cur_beat = 0;
    metro_ms = 0;
    metro_led_ms = 0;
}

/* --- Song / Recording helpers --- */
static int song_is_rec(uint8_t song_idx)
{
    return song_idx >= NSONGS && song_idx < TOTAL_SONGS;
}

static uint16_t rec_note_on_count(uint8_t slot)
{
    uint16_t i, n = 0;
    if (slot >= NREC_SLOTS || rec_slots[slot].magic != REC_MAGIC)
        return 0;
    for (i = 0; i < rec_slots[slot].count && i < REC_MAX_EVENTS; i++) {
        if (rec_slots[slot].ev[i].vel > 0)
            n++;
    }
    return n;
}

static int16_t rec_nth_note_on(uint8_t slot, uint16_t idx)
{
    uint16_t i, n = 0;
    if (slot >= NREC_SLOTS || rec_slots[slot].magic != REC_MAGIC)
        return -1;
    for (i = 0; i < rec_slots[slot].count && i < REC_MAX_EVENTS; i++) {
        if (rec_slots[slot].ev[i].vel > 0) {
            if (n == idx)
                return (int16_t)rec_slots[slot].ev[i].note;
            n++;
        }
    }
    return -1;
}

/* Expected ms gap between note-on `idx` and note-on `idx+1` in a recorded slot */
static uint32_t rec_step_dur_ms(uint8_t slot, uint16_t idx)
{
    uint16_t i, n = 0;
    uint32_t acc = 0;
    int counting = 0;
    if (slot >= NREC_SLOTS || rec_slots[slot].magic != REC_MAGIC)
        return 500u;
    for (i = 0; i < rec_slots[slot].count && i < REC_MAX_EVENTS; i++) {
        const rec_ev_t *ev = &rec_slots[slot].ev[i];
        if (counting)
            acc += ev->dt_ms;
        if (ev->vel > 0) {
            if (counting) {
                if (acc < 150u) acc = 150u;
                if (acc > 4000u) acc = 4000u;
                return acc;
            }
            if (n == idx)
                counting = 1;
            n++;
        }
    }
    return 500u;
}

static uint16_t song_step_count(uint8_t song_idx)
{
    if (song_idx < NSONGS)
        return SONGS[song_idx].count;
    if (song_is_rec(song_idx))
        return rec_note_on_count((uint8_t)(song_idx - NSONGS));
    return 0;
}

static int16_t song_step_note(uint8_t song_idx, uint16_t step)
{
    if (song_idx < NSONGS) {
        if (step < SONGS[song_idx].count)
            return (int16_t)SONGS[song_idx].notes[step].note;
        return -1;
    }
    if (song_is_rec(song_idx))
        return rec_nth_note_on((uint8_t)(song_idx - NSONGS), step);
    return -1;
}

static uint32_t song_step_dur_ms(uint8_t song_idx, uint16_t step)
{
    uint32_t bpm = cfg.tempo ? (uint32_t)cfg.tempo : 100u;
    uint32_t eighth_ms = 30000u / bpm;
    if (song_idx < NSONGS) {
        if (step < SONGS[song_idx].count) {
            uint32_t dur = SONGS[song_idx].notes[step].dur;
            return eighth_ms * (dur ? dur : 2u);
        }
        return eighth_ms * 2u;
    }
    if (song_is_rec(song_idx))
        return rec_step_dur_ms((uint8_t)(song_idx - NSONGS), step);
    return eighth_ms * 2u;
}

static uint32_t timing_tol_ms(uint32_t exp_ms)
{
    uint32_t tol;
    if (cfg.timing_mode == TIMING_STRICT) {
        tol = (exp_ms * 24u) / 100u;
        if (tol < 80u) tol = 80u;
        if (tol > 320u) tol = 320u;
        return tol;
    }
    if (cfg.timing_mode == TIMING_EASY) {
        tol = (exp_ms * 42u) / 100u;
        if (tol < 140u) tol = 140u;
        if (tol > 550u) tol = 550u;
        return tol;
    }
    return 0u;
}

/* --- Musical Section & Progressive Pattern Slicing --- */
#define MAX_SHORT_SECS 24u

static void compute_section_bounds(uint8_t song_idx, uint8_t pat_size, uint8_t grow,
                                   uint8_t *io_sec, uint16_t *out_s, uint16_t *out_e, uint8_t *out_n)
{
    uint16_t total = song_step_count(song_idx);
    uint16_t phr[17];
    uint8_t np = 0;
    uint16_t sh_s[MAX_SHORT_SECS], sh_e[MAX_SHORT_SECS];
    uint8_t nsh = 0;
    uint8_t i, s;

    if (total == 0) {
        *io_sec = 0;
        *out_s = 0;
        *out_e = 0;
        *out_n = 1;
        return;
    }

    /* 1. Gather musical phrase boundaries */
    if (song_idx < NSONGS && SONGS[song_idx].nphrases > 0) {
        np = SONGS[song_idx].nphrases;
        if (np > 8u) np = 8u;
        for (i = 0; i < np; i++)
            phr[i] = SONGS[song_idx].phrases[i];
        phr[np] = total;
    } else {
        uint16_t pos = 0;
        while (pos < total && np < 16u) {
            phr[np++] = pos;
            pos = (uint16_t)(pos + 8u);
        }
        phr[np] = total;
    }

    /* 2. Subdivide longer phrases (>5 notes) into bite-sized 3..5 note short patterns */
    for (i = 0; i < np && nsh < MAX_SHORT_SECS; i++) {
        uint16_t a = phr[i];
        uint16_t b = phr[i + 1u];
        uint16_t len = (b > a) ? (uint16_t)(b - a) : 0u;
        if (len == 0)
            continue;
        if (len <= 5u) {
            sh_s[nsh] = a;
            sh_e[nsh] = b;
            nsh++;
        } else if (len <= 10u && nsh + 1u < MAX_SHORT_SECS) {
            uint16_t mid = (uint16_t)(a + (len + 1u) / 2u);
            sh_s[nsh] = a;
            sh_e[nsh] = mid;
            nsh++;
            sh_s[nsh] = mid;
            sh_e[nsh] = b;
            nsh++;
        } else {
            uint16_t cur = a;
            while (cur < b && nsh < MAX_SHORT_SECS) {
                uint16_t nxt = (uint16_t)(cur + 4u);
                if (nxt > b || (b - nxt) < 2u || nsh + 1u == MAX_SHORT_SECS)
                    nxt = b;
                sh_s[nsh] = cur;
                sh_e[nsh] = nxt;
                nsh++;
                cur = nxt;
            }
        }
    }
    if (nsh == 0) {
        sh_s[0] = 0;
        sh_e[0] = total;
        nsh = 1;
    }

    /* 3. Compute section slice based on pattern size */
    if (pat_size == PAT_FULL) {
        *io_sec = 0;
        *out_s = 0;
        *out_e = total;
        *out_n = 1;
    } else if (pat_size == PAT_SHORT) {
        s = *io_sec < nsh ? *io_sec : (uint8_t)(nsh - 1u);
        *io_sec = s;
        *out_s = sh_s[s];
        *out_e = sh_e[s];
        *out_n = nsh;
    } else if (pat_size == PAT_MED) {
        s = *io_sec < np ? *io_sec : (uint8_t)(np - 1u);
        *io_sec = s;
        *out_s = phr[s];
        *out_e = phr[s + 1u];
        *out_n = np;
    } else if (pat_size == PAT_LONG) {
        uint8_t nl = (uint8_t)((np + 1u) / 2u);
        uint8_t p0, p1;
        if (nl == 0) nl = 1;
        s = *io_sec < nl ? *io_sec : (uint8_t)(nl - 1u);
        p0 = (uint8_t)(s * 2u);
        p1 = (uint8_t)(p0 + 2u);
        if (p1 > np) p1 = np;
        *io_sec = s;
        *out_s = phr[p0];
        *out_e = phr[p1];
        *out_n = nl;
    } else {
        /* PAT_GROW: starts short at selected section and expands 1 -> 2 -> 4 -> ALL chunks */
        static const uint8_t SPAN[4] = {1, 2, 4, 24};
        uint8_t sp = SPAN[grow < 4u ? grow : 3u];
        uint8_t end_i;
        s = *io_sec < nsh ? *io_sec : (uint8_t)(nsh - 1u);
        end_i = (uint8_t)(s + sp - 1u);
        if (end_i >= nsh)
            end_i = (uint8_t)(nsh - 1u);
        *io_sec = s;
        *out_s = sh_s[s];
        *out_e = (grow >= 3u) ? total : sh_e[end_i];
        *out_n = nsh;
    }
}

static void refresh_section_locked(void)
{
    compute_section_bounds(cfg.song, cfg.pat_size, grow_lvl, &sec_idx, &sec_start, &sec_end, &sec_count);
}

static int16_t next_demo_note(void)
{
    if (play_state == PLAY_DEMO || play_state == PLAY_ECHO_DEMO) {
        if (play_step < sec_end)
            return song_step_note(cfg.song, play_step);
        if (play_state == PLAY_DEMO && cfg.loop_sec && cfg.pat_size != PAT_FULL && sec_start < sec_end)
            return song_step_note(cfg.song, sec_start);
        return -1;
    }
    if (play_state == PLAY_REC_PLAY && song_is_rec(cfg.song)) {
        uint8_t slot = (uint8_t)(cfg.song - NSONGS);
        const rec_slot_t *r = &rec_slots[slot];
        uint16_t i;
        for (i = play_step; i < r->count && i < REC_MAX_EVENTS; i++) {
            if (r->ev[i].vel > 0u)
                return (int16_t)r->ev[i].note;
        }
    }
    return -1;
}

static void reset_pass_feedback_locked(void)
{
    mem_revealed = 0;
    wrong_note = -1;
    wrong_flash_ms = 0;
    correct_flash_ms = 0;
    section_mistakes = 0;
    timing_armed = 0;
    late_alerted = 0;
    timing_status = TIME_NONE;
    timing_flash_ms = 0;
    timing_red_ms = 0;
    section_on_time = 0;
    section_timing_misses = 0;
}

static void song_title_text(uint8_t song_idx, char *dst, uint32_t max_len)
{
    uint32_t i = 0;
    if (song_idx < NSONGS) {
        const char *s = SONGS[song_idx].title;
        while (s[i] && i + 1u < max_len) {
            dst[i] = s[i];
            i++;
        }
        dst[i] = 0;
    } else {
        uint8_t r = (uint8_t)(song_idx - NSONGS);
        uint16_t n = rec_note_on_count(r);
        static const char PFX[] = "My Song ";
        while (PFX[i] && i + 1u < max_len) {
            dst[i] = PFX[i];
            i++;
        }
        if (i + 1u < max_len)
            dst[i++] = (char)('1' + r);
        if (n == 0 && i + 8u < max_len) {
            static const char EMP[] = " (Empty)";
            uint32_t j = 0;
            while (EMP[j] && i + 1u < max_len)
                dst[i++] = EMP[j++];
        }
        dst[i] = 0;
    }
}

/* --- Recording capture --- */
static void rec_capture_locked(uint8_t note, uint8_t vel)
{
    uint32_t now;
    uint32_t dt;
    if (rec_state == REC_OFF)
        return;
    if (rec_state == REC_ARMED) {
        if (vel == 0)
            return;                      /* ignore stray note-offs before first note */
        rec_state = REC_ACTIVE;
        rec_last_ms = plat_ms();
        rec_work.count = 0;
        rec_work.voice = cfg.voice;
        rec_work.magic = REC_MAGIC;
        dt = 0;
    } else {
        now = plat_ms();
        dt = now - rec_last_ms;
        if (dt > 60000u)
            dt = 60000u;
        rec_last_ms = now;
    }
    if (rec_work.count < REC_MAX_EVENTS) {
        rec_work.ev[rec_work.count].dt_ms = (uint16_t)dt;
        rec_work.ev[rec_work.count].note = note;
        rec_work.ev[rec_work.count].vel = vel;
        rec_work.count++;
    }
    ui_need_redraw = 1;
}

/* --- Finish a Learn / Echo pass (called under lock) --- */
static void finish_play_pass_locked(void)
{
    uint16_t total = song_step_count(cfg.song);
    int full_done = (sec_start == 0 && sec_end >= total);
    int grew = 0;

    timing_armed = 0;
    late_alerted = 0;
    mem_revealed = 0;

    if (cfg.pat_size == PAT_GROW) {
        if (section_mistakes == 0 && sec_end < total) {
            grow_lvl++;
            refresh_section_locked();
            grew = 1;
            pass_event = PASS_GREW;
        } else if (section_mistakes > 0) {
            pass_event = PASS_RETRY;
        } else {
            /* Completed full grown song cleanly! */
            pass_event = PASS_DONE;
            if (cfg.loop_sec) {
                grow_lvl = 0;
                refresh_section_locked();
            }
        }
    } else if (section_mistakes == 0) {
        pass_event = PASS_DONE;
    } else {
        pass_event = PASS_RETRY;
    }

    /* Celebration chime: full 4-note fanfare when finishing whole song cleanly, else gentle 2-note chime */
    if (section_mistakes == 0 && (full_done || grew)) {
        celebrate_step = 1;
        celebrate_ms = 220u;
    } else if (section_mistakes == 0) {
        celebrate_step = 3;              /* quick 2-note ding */
        celebrate_ms = 180u;
    }

    if (grew || cfg.loop_sec) {
        play_state = PLAY_PASS_DONE;
        play_timer_ms = (full_done && section_mistakes == 0) ? 950u : 650u;
        pass_next_state = (cfg.mode == MODE_ECHO) ? PLAY_ECHO_DEMO : PLAY_LEARN;
        play_step = sec_start;
    } else {
        play_state = PLAY_IDLE;
        play_step = sec_start;
    }
    ui_need_redraw = 1;
}

/* --- Piano Note On / Off (with Default Sustain + Alerts + Memorize + Echo + Recording) --- */
static void piano_note_on(uint8_t note, uint8_t vel, uint8_t send_midi)
{
    uint32_t f;
    uint32_t now = plat_ms();
    if (note > 127u)
        return;
    if (vel == 0)
        vel = 100;
    f = lock_enter();
    if (note_held[note] || note_rel_ms[note])
        eas_raw(0x80u, note, 0u);        /* clean re-strike without voice buildup */
    note_held[note] = 1;
    note_rel_ms[note] = 0;
    eas_raw(0x90u, note, vel);
    rec_capture_locked(note, vel);
    last_played_note = (int16_t)note;

    /* Active interactive play (LEARN or ECHO YOUR-TURN) */
    if (play_state == PLAY_LEARN || play_state == PLAY_ECHO_WAIT) {
        int16_t target = song_step_note(cfg.song, play_step);
        if (target >= 0 && (int16_t)note == target) {
            /* RIGHT KEY! Trigger fast celebratory LED flash & evaluate rhythm timing if armed */
            wrong_flash_ms = 0;
            wrong_note = -1;
            correct_flash_ms = 270u;     /* 3 rapid bright flashes (45ms on / 45ms off) */
            mem_revealed = 0;

            if (cfg.timing_mode != TIMING_OFF && timing_armed) {
                uint32_t elapsed = now - step_anchor_ms;
                uint32_t tol = timing_tol_ms(step_expected_ms);
                if (elapsed + tol < step_expected_ms) {
                    timing_status = TIME_EARLY;
                    timing_flash_ms = 750u;
                    timing_red_ms = 220u;
                    section_timing_misses++;
                    alert_timing_sound_locked();
                } else if (elapsed > step_expected_ms + tol) {
                    timing_status = TIME_LATE;
                    timing_flash_ms = 750u;
                    timing_red_ms = 220u;
                    section_timing_misses++;
                    if (!late_alerted)
                        alert_timing_sound_locked();
                } else {
                    timing_status = TIME_GOOD;
                    timing_flash_ms = 600u;
                    section_on_time++;
                }
            }

            /* Prepare timing clock for the NEXT note before incrementing play_step */
            if (play_step + 1u < sec_end) {
                step_expected_ms = song_step_dur_ms(cfg.song, play_step);
                step_anchor_ms = now;
                timing_armed = 1;
                late_alerted = 0;
                play_step++;
            } else {
                play_step = sec_end;
                finish_play_pass_locked();
            }
            ui_need_redraw = 1;
        } else if (target >= 0) {
            /* WRONG KEY! Sound alert, flash red, and reveal right key in Memorize mode! */
            wrong_note = (int16_t)note;
            wrong_flash_ms = 700u;
            section_mistakes++;
            total_mistakes++;
            if (cfg.memory_mode)
                mem_revealed = 1;        /* show the right key we were supposed to play! */
            alert_wrong_sound_locked();
            ui_need_redraw = 1;
        }
    }
    lock_leave(f);

    if (send_midi)
        plat_midi_send(0x09u | (0x90u << 8) | ((uint32_t)note << 16) | ((uint32_t)vel << 24), TO_USB | TO_BLE);
}

static void piano_note_off(uint8_t note, uint8_t send_midi)
{
    uint32_t f;
    uint16_t sus;
    if (note > 127u)
        return;
    f = lock_enter();
    note_held[note] = 0;
    rec_capture_locked(note, 0);
    sus = SUSTAIN_MS[cfg.sustain_idx < NSUSTAIN ? cfg.sustain_idx : DEFAULT_SUSTAIN_IDX];
    if (sus == 0u) {
        note_rel_ms[note] = 0;
        eas_raw(0x80u, note, 0u);
    } else {
        note_rel_ms[note] = sus;         /* hold note cleanly for default sustain duration */
    }
    lock_leave(f);

    if (send_midi)
        plat_midi_send(0x08u | (0x80u << 8) | ((uint32_t)note << 16), TO_USB | TO_BLE);
}

/* --- Transport controls (main loop) --- */
static void transport_stop(void)
{
    uint32_t f = lock_enter();
    play_state = PLAY_IDLE;
    refresh_section_locked();
    play_step = sec_start;
    play_timer_ms = 0;
    celebrate_step = 0;
    celebrate_ms = 0;
    pass_event = PASS_NONE;
    reset_pass_feedback_locked();
    clear_all_notes_locked();
    lock_leave(f);
    ui_need_redraw = 1;
}

static void transport_start(void)
{
    uint32_t f;
    uint16_t n = song_step_count(cfg.song);
    if (rec_state != REC_OFF)
        return;
    if (n == 0) {
        app_say("EMPTY SLOT", "PRESS REC FIRST");
        return;
    }
    f = lock_enter();
    clear_all_notes_locked();
    refresh_section_locked();
    reset_pass_feedback_locked();
    total_mistakes = 0;
    celebrate_step = 0;
    celebrate_ms = 0;
    pass_event = PASS_NONE;
    if (cfg.metronome)
        metronome_reset_locked();

    if (cfg.mode == MODE_LEARN) {
        play_state = PLAY_LEARN;
        play_step = sec_start;
        play_timer_ms = 0;
    } else if (cfg.mode == MODE_ECHO) {
        play_state = PLAY_ECHO_DEMO;
        play_step = sec_start;
        play_timer_ms = 10u;
    } else if (song_is_rec(cfg.song) && cfg.pat_size == PAT_FULL) {
        play_state = PLAY_REC_PLAY;
        play_step = 0;
        play_timer_ms = 10u;
    } else {
        play_state = PLAY_DEMO;
        play_step = sec_start;
        play_timer_ms = 10u;
    }
    lock_leave(f);
    ui_need_redraw = 1;
}

static void rec_start(void)
{
    uint32_t f;
    transport_stop();
    f = lock_enter();
    rec_work.magic = REC_MAGIC;
    rec_work.count = 0;
    rec_work.voice = cfg.voice;
    rec_work.rsv = 0;
    rec_state = REC_ARMED;
    lock_leave(f);
    app_say("REC READY", "PLAY ANY KEY");
    ui_need_redraw = 1;
}

static void rec_stop_and_save(void)
{
    uint32_t f;
    uint8_t slot = cfg.rec_slot < NREC_SLOTS ? cfg.rec_slot : 0u;
    uint16_t cnt;
    f = lock_enter();
    rec_state = REC_OFF;
    cnt = rec_work.count;
    if (cnt > 0)
        rec_slots[slot] = rec_work;
    lock_leave(f);

    if (cnt > 0) {
        int ok = plat_store_save((uint32_t)(OBJ_REC0 + slot), &rec_slots[slot], sizeof rec_slots[slot]);
        cfg.song = (uint8_t)(NSONGS + slot);
        sec_idx = 0;
        grow_lvl = 0;
        f = lock_enter();
        refresh_section_locked();
        lock_leave(f);
        cfg_dirty = 1;
        app_say(ok == 0 ? "REC SAVED" : "REC IN RAM", "PRESS PLAY");
    } else {
        app_say("REC STOPPED", "NO NOTES");
    }
    ui_need_redraw = 1;
}

static void rec_clear_slot(uint8_t slot)
{
    uint32_t f;
    if (slot >= NREC_SLOTS)
        return;
    transport_stop();
    f = lock_enter();
    rec_slots[slot].magic = 0;
    rec_slots[slot].count = 0;
    refresh_section_locked();
    lock_leave(f);
    plat_store_save((uint32_t)(OBJ_REC0 + slot), &rec_slots[slot], sizeof rec_slots[slot]);
    app_say("SLOT CLEARED", "");
    ui_need_redraw = 1;
}

/* --- Incoming MIDI from Bluetooth, USB, and TRS --- */
static void poll_midi_in(void)
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu;
        uint32_t d1 = (pkt >> 16) & 0x7Fu;
        uint32_t d2 = (pkt >> 24) & 0x7Fu;
        uint32_t hi = st & 0xF0u;
        uint32_t ch = st & 0x0Fu;
        if (st == 0xF8u || st == 0xFEu)
            continue;
        midi_in_count++;
        midi_in_last_ms = plat_ms();
        midi_in_last_port = (uint8_t)(port < NPORTS ? port : 0);

        /* Ch 16 (index 15): remote FM-1 panel buttons & knobs over USB / Bluetooth MIDI
         * (kept separate from Ch 1..15 so external keyboards like CME Xkey never collide!) */
        if (ch == MIDI_CTL_CH) {
            if (hi == 0x90u && d2 > 0u && d1 < NB) {
                midi_btn_press |= 1u << d1;
                ui_need_redraw = 1;
            } else if (hi == 0xB0u && d1 >= MIDI_CC_ENC0 && d1 < MIDI_CC_ENC0 + NE) {
                int32_t delta = (int32_t)d2 - 64;
                if (delta != 0) {
                    midi_enc_delta[d1 - MIDI_CC_ENC0] += delta;
                    ui_need_redraw = 1;
                }
            } else if (hi == 0xB0u && d1 == 64u) {
                uint32_t f = lock_enter();
                ext_cc64 = (uint8_t)(d2 >= 64u);
                eas_raw(0xB0u, 64u, d2);
                lock_leave(f);
            }
            continue;
        }

        /* Ch 1..15: external MIDI keyboards (CME Xkey 37/Air, stock FM-1 V14/V15/V16, etc.) */
        if (hi == 0x90u && d2 > 0u) {
            piano_note_on((uint8_t)d1, (uint8_t)d2, 0u);
        } else if (hi == 0x80u || (hi == 0x90u && d2 == 0u)) {
            piano_note_off((uint8_t)d1, 0u);
        } else if (hi == 0xC0u) {
            uint32_t vi;
            uint8_t found = (uint8_t)(d1 % NVOICES);
            for (vi = 0; vi < NVOICES; vi++) {
                if (VOICES[vi].gm_prog == d1) {
                    found = (uint8_t)vi;
                    break;
                }
            }
            cfg.voice = found;
            apply_voice(cfg.voice);
            ui_need_redraw = 1;
        } else if (hi == 0xB0u) {
            if (d1 == 64u) {
                uint32_t f = lock_enter();
                ext_cc64 = (uint8_t)(d2 >= 64u);
                eas_raw(0xB0u, 64u, d2);
                lock_leave(f);
            } else if (d1 == 120u || d1 == 123u) {
                clear_all_notes();
            }
        }
    }
}

/* --- 1 kHz Engine Tick (runs from platform timer ISR) --- */
void engine_tick_1khz(void)
{
    uint32_t i;
    uint32_t now = plat_ms();

    /* 1. Per-note default sustain release countdowns */
    for (i = 0; i < 128u; i++) {
        if (note_rel_ms[i] > 0u) {
            if (--note_rel_ms[i] == 0u && !note_held[i])
                eas_raw(0x80u, i, 0u);
        }
    }

    /* 2. Visual alert & celebratory flash countdowns */
    if (wrong_flash_ms > 0u) {
        if (--wrong_flash_ms == 0u) {
            wrong_note = -1;
            ui_need_redraw = 1;
        }
    }
    if (correct_flash_ms > 0u) {
        if (--correct_flash_ms == 0u)
            ui_need_redraw = 1;
    }
    if (timing_flash_ms > 0u) {
        if (--timing_flash_ms == 0u) {
            timing_status = TIME_NONE;
            ui_need_redraw = 1;
        }
    }
    if (timing_red_ms > 0u)
        timing_red_ms--;

    /* 3. Woodblock Metronome (runs across Learn, Echo, Demo, Free, and Rec when enabled) */
    if (cfg.metronome) {
        if (metro_led_ms > 0u) {
            if (--metro_led_ms == 0u)
                ui_need_redraw = 1;
        }
        if (metro_ms > 0u) {
            metro_ms--;
        } else {
            uint32_t bpm = cfg.tempo ? (uint32_t)cfg.tempo : 100u;
            uint32_t beat_ms = 60000u / bpm;
            metro_cur_beat = metro_beat;
            eas_raw(0x99u, metro_beat == 0u ? 76u : 77u, metro_beat == 0u ? 108u : 76u);
            metro_led_ms = metro_beat == 0u ? 130u : 85u;
            metro_beat = (uint8_t)((metro_beat + 1u) & 3u);
            metro_ms = beat_ms > 1u ? beat_ms - 1u : 1u;
            metro_ticks++;
            ui_need_redraw = 1;
        }
    } else {
        metro_led_ms = 0;
    }

    /* 4. Live "TOO SLOW!" timing alert while waiting for next note */
    if ((play_state == PLAY_LEARN || play_state == PLAY_ECHO_WAIT)
        && cfg.timing_mode != TIMING_OFF && timing_armed && !late_alerted) {
        uint32_t elapsed = now - step_anchor_ms;
        uint32_t tol = timing_tol_ms(step_expected_ms);
        if (elapsed > step_expected_ms + tol) {
            late_alerted = 1;
            timing_status = TIME_LATE;
            timing_flash_ms = 900u;
            timing_red_ms = 260u;
            alert_timing_sound_locked();
            ui_need_redraw = 1;
        }
    }

    /* 5. Celebration chime when finishing a song or growing a pattern */
    if (celebrate_step > 0u) {
        static const uint8_t CHIME[4] = {N_C5, N_E5, N_G5, 84u};
        if (celebrate_ms > 0u) {
            celebrate_ms--;
        } else if (celebrate_step <= 4u) {
            uint8_t n = CHIME[celebrate_step - 1u];
            if (celebrate_step > 1u)
                eas_raw(0x80u, CHIME[celebrate_step - 2u], 0u);
            eas_raw(0x90u, n, 92u);
            celebrate_step++;
            celebrate_ms = (celebrate_step == 5u) ? 400u : 105u;
        } else {
            eas_raw(0x80u, CHIME[3], 0u);
            celebrate_step = 0;
        }
    }

    /* 6. Auto-Play for DEMO and ECHO Listen-Phase (works on built-in songs & sectioned recs) */
    if (play_state == PLAY_DEMO || play_state == PLAY_ECHO_DEMO) {
        if (demo_gate_ms > 0u) {
            if (--demo_gate_ms == 0u && demo_cur_note >= 0) {
                eas_raw(0x80u, (uint32_t)demo_cur_note, 0u);
                demo_held[demo_cur_note] = 0;
                demo_cur_note = -1;
                ui_need_redraw = 1;
            }
        }
        if (play_timer_ms > 0u) {
            play_timer_ms--;
        } else {
            if (play_step >= sec_end) {
                if (demo_cur_note >= 0) {
                    eas_raw(0x80u, (uint32_t)demo_cur_note, 0u);
                    demo_held[demo_cur_note] = 0;
                    demo_cur_note = -1;
                }
                if (play_state == PLAY_ECHO_DEMO) {
                    /* Demo finished once -> short breath -> YOUR TURN! */
                    uint32_t bpm = cfg.tempo ? (uint32_t)cfg.tempo : 100u;
                    uint32_t gap = 60000u / bpm;
                    if (gap < 350u) gap = 350u;
                    if (gap > 750u) gap = 750u;
                    play_state = PLAY_ECHO_GAP;
                    play_step = sec_start;
                    play_timer_ms = gap;
                    pass_event = PASS_YOUR_TURN;
                } else if (cfg.loop_sec && cfg.pat_size != PAT_FULL) {
                    /* Loop sectioned demo */
                    play_state = PLAY_PASS_DONE;
                    play_timer_ms = 550u;
                    pass_next_state = PLAY_DEMO;
                    play_step = sec_start;
                } else {
                    play_state = PLAY_IDLE;
                    play_step = sec_start;
                }
                ui_need_redraw = 1;
            } else {
                int16_t n = song_step_note(cfg.song, play_step);
                uint32_t step_ms = song_step_dur_ms(cfg.song, play_step);
                uint32_t gate = (step_ms * 82u) / 100u;
                if (gate < 60u) gate = 60u;
                if (demo_cur_note >= 0) {
                    eas_raw(0x80u, (uint32_t)demo_cur_note, 0u);
                    demo_held[demo_cur_note] = 0;
                }
                if (n >= 0 && n < 128) {
                    eas_raw(0x90u, (uint32_t)n, 104u);
                    demo_held[n] = 1;
                    demo_cur_note = n;
                    demo_gate_ms = (uint16_t)(gate > 65000u ? 65000u : gate);
                }
                play_timer_ms = step_ms;
                play_step++;
                ui_need_redraw = 1;
            }
        }
    }

    /* 7. Echo gap -> hand over to player ("YOUR TURN!") */
    if (play_state == PLAY_ECHO_GAP) {
        if (play_timer_ms > 0u) {
            play_timer_ms--;
        } else {
            reset_pass_feedback_locked();
            play_state = PLAY_ECHO_WAIT;
            play_step = sec_start;
            ui_need_redraw = 1;
        }
    }

    /* 8. Pass-done pause -> repeat pattern (or start newly grown pattern!) */
    if (play_state == PLAY_PASS_DONE) {
        if (play_timer_ms > 0u) {
            play_timer_ms--;
        } else {
            reset_pass_feedback_locked();
            play_state = pass_next_state;
            play_step = sec_start;
            play_timer_ms = (play_state == PLAY_ECHO_DEMO || play_state == PLAY_DEMO) ? 10u : 0u;
            if (cfg.metronome && (play_state == PLAY_ECHO_DEMO || play_state == PLAY_DEMO))
                metronome_reset_locked();
            ui_need_redraw = 1;
        }
    }

    /* 9. Playback of saved full recording slot (exact captured timing + LEDs!) */
    if (play_state == PLAY_REC_PLAY && song_is_rec(cfg.song)) {
        uint8_t slot = (uint8_t)(cfg.song - NSONGS);
        const rec_slot_t *r = &rec_slots[slot];
        if (play_timer_ms > 0u) {
            play_timer_ms--;
        } else {
            while (play_step < r->count && play_step < REC_MAX_EVENTS) {
                const rec_ev_t *ev = &r->ev[play_step];
                if (ev->vel > 0u) {
                    eas_raw(0x90u, ev->note, ev->vel);
                    demo_held[ev->note] = 1;
                    demo_cur_note = (int16_t)ev->note;
                } else {
                    eas_raw(0x80u, ev->note, 0u);
                    demo_held[ev->note] = 0;
                }
                play_step++;
                ui_need_redraw = 1;
                if (play_step < r->count && play_step < REC_MAX_EVENTS) {
                    uint16_t next_dt = r->ev[play_step].dt_ms;
                    if (next_dt > 0u) {
                        play_timer_ms = next_dt;
                        break;
                    }
                }
            }
            if (play_step >= r->count || play_step >= REC_MAX_EVENTS) {
                clear_all_notes_locked();
                play_state = PLAY_IDLE;
                play_step = 0;
                ui_need_redraw = 1;
            }
        }
    }
}

/* --- Settings & Recordings persistence --- */
static void config_defaults(void)
{
    cfg.magic = CFG_MAGIC;
    cfg.song = 0;                        /* Hot Cross Buns */
    cfg.voice = 0;                       /* Grand Piano */
    cfg.mode = MODE_LEARN;               /* Light-up Learn mode */
    cfg.sustain_idx = DEFAULT_SUSTAIN_IDX; /* 500 ms */
    cfg.tempo = 96;                      /* matches Hot Cross Buns default */
    cfg.octave = 0;
    cfg.ble_off = 0;                     /* Bluetooth MIDI ON by default */
    cfg.touch_vel = 0;                   /* Consistent loud toddler velocity by default */
    cfg.rec_slot = 0;
    cfg.guide_next = 1;                  /* Dim LED preview on next key */
    cfg.memory_mode = 0;                 /* Start with keys lit; toggle with ENV */
    cfg.metronome = 0;                   /* Toggle with LFO */
    cfg.timing_mode = TIMING_EASY;       /* Friendly rhythm timing alerts ON */
    cfg.pat_size = PAT_FULL;             /* Full song default; switch to SHORT/MED/LONG/GROW via ARP */
    cfg.loop_sec = 1;                    /* Repeat pattern after playing once */
    cfg.wrong_sound = 1;                 /* Audio alert on wrong key / bad timing */
    cfg_dirty = 0;
}

static void config_load(void)
{
    uint32_t i;
    int loaded = (plat_store_load(OBJ_SETTINGS, &cfg, sizeof cfg) == (int)sizeof cfg);
    if (loaded && cfg.magic == CFG_MAGIC_V1) {
        /* Seamless upgrade from Little Keys v0/LKY1: keep existing settings, init new fields */
        cfg.magic = CFG_MAGIC;
        if (cfg.mode == 2u) cfg.mode = MODE_FREE; /* LKY1 MODE_FREE=2 -> LKY2 MODE_FREE=3 */
        cfg.memory_mode = 0;
        cfg.metronome = 0;
        cfg.timing_mode = TIMING_EASY;
        cfg.pat_size = PAT_FULL;
        cfg.loop_sec = 1;
        cfg.wrong_sound = 1;
        cfg_dirty = 0;
    } else if (!loaded || cfg.magic != CFG_MAGIC) {
        config_defaults();
    } else {
        if (cfg.song >= TOTAL_SONGS) cfg.song = 0;
        if (cfg.voice >= NVOICES) cfg.voice = 0;
        if (cfg.mode >= NMODES) cfg.mode = MODE_LEARN;
        if (cfg.sustain_idx >= NSUSTAIN) cfg.sustain_idx = DEFAULT_SUSTAIN_IDX;
        if (cfg.tempo < 50u || cfg.tempo > 160u) cfg.tempo = 100u;
        if (cfg.octave < -2 || cfg.octave > 2) cfg.octave = 0;
        if (cfg.ble_off > 1u) cfg.ble_off = 0;
        if (cfg.touch_vel > 1u) cfg.touch_vel = 0;
        if (cfg.rec_slot >= NREC_SLOTS) cfg.rec_slot = 0;
        if (cfg.guide_next > 1u) cfg.guide_next = 1;
        if (cfg.memory_mode > 1u) cfg.memory_mode = 0;
        if (cfg.metronome > 1u) cfg.metronome = 0;
        if (cfg.timing_mode >= NTIMING) cfg.timing_mode = TIMING_EASY;
        if (cfg.pat_size >= NPATS) cfg.pat_size = PAT_FULL;
        if (cfg.loop_sec > 1u) cfg.loop_sec = 1;
        if (cfg.wrong_sound > 1u) cfg.wrong_sound = 1;
        cfg_dirty = 0;
    }
    for (i = 0; i < NREC_SLOTS; i++) {
        if (plat_store_load((uint32_t)(OBJ_REC0 + i), &rec_slots[i], sizeof rec_slots[i])
                != (int)sizeof rec_slots[i]
            || rec_slots[i].magic != REC_MAGIC
            || rec_slots[i].count > REC_MAX_EVENTS) {
            rec_slots[i].magic = 0;
            rec_slots[i].count = 0;
            rec_slots[i].voice = 0;
        }
    }
    sec_idx = 0;
    grow_lvl = 0;
    refresh_section_locked();
}

static int config_save(void)
{
    int r = plat_store_save(OBJ_SETTINGS, &cfg, sizeof cfg);
    if (r == 0)
        cfg_dirty = 0;
    return r;
}
