/* SPDX-License-Identifier: MPL-2.0
 * Host simulator checks for Little Keys v2.0 (used by tests/piano.txt). */

int app_expect(const char *what, int *got)
{
    int g;
    if (!strcmp(what, "song"))
        g = (int)cfg.song;
    else if (!strcmp(what, "voice"))
        g = (int)cfg.voice;
    else if (!strcmp(what, "mode"))
        g = (int)cfg.mode;
    else if (!strcmp(what, "sustain_idx"))
        g = (int)cfg.sustain_idx;
    else if (!strcmp(what, "sustain_ms"))
        g = (int)SUSTAIN_MS[cfg.sustain_idx];
    else if (!strcmp(what, "tempo"))
        g = (int)cfg.tempo;
    else if (!strcmp(what, "view"))
        g = (int)ui.view;
    else if (!strcmp(what, "playing"))
        g = (int)play_state;
    else if (!strcmp(what, "step"))
        g = (int)play_step;
    else if (!strcmp(what, "target"))
        g = (int)active_target_note();
    else if (!strcmp(what, "rec_state"))
        g = (int)rec_state;
    else if (!strcmp(what, "rec_notes"))
        g = (int)rec_note_on_count(cfg.rec_slot);
    else if (!strcmp(what, "voices"))
        g = (int)gm_voices;
    else if (!strcmp(what, "gm_prog"))
        g = (int)gm_program[0];
    else if (!strcmp(what, "dirty"))
        g = (int)cfg_dirty;
    else if (!strcmp(what, "last_note"))
        g = (int)last_played_note;
    else if (!strcmp(what, "ble_off"))
        g = (int)cfg.ble_off;
    else if (!strcmp(what, "memory_mode"))
        g = (int)cfg.memory_mode;
    else if (!strcmp(what, "mem_revealed"))
        g = (int)mem_revealed;
    else if (!strcmp(what, "mistakes"))
        g = (int)section_mistakes;
    else if (!strcmp(what, "wrong_flash"))
        g = (wrong_flash_ms > 0u) ? 1 : 0;
    else if (!strcmp(what, "correct_flash"))
        g = (correct_flash_ms > 0u) ? 1 : 0;
    else if (!strcmp(what, "demo_next"))
        g = (int)next_demo_note();
    else if (!strcmp(what, "timing_mode"))
        g = (int)cfg.timing_mode;
    else if (!strcmp(what, "timing_status"))
        g = (int)timing_status;
    else if (!strcmp(what, "on_time"))
        g = (int)section_on_time;
    else if (!strcmp(what, "timing_misses"))
        g = (int)section_timing_misses;
    else if (!strcmp(what, "metronome"))
        g = (int)cfg.metronome;
    else if (!strcmp(what, "metro_ticks"))
        g = (int)metro_ticks;
    else if (!strcmp(what, "pat_size"))
        g = (int)cfg.pat_size;
    else if (!strcmp(what, "sec_idx"))
        g = (int)sec_idx;
    else if (!strcmp(what, "sec_count"))
        g = (int)sec_count;
    else if (!strcmp(what, "sec_start"))
        g = (int)sec_start;
    else if (!strcmp(what, "sec_end"))
        g = (int)sec_end;
    else if (!strcmp(what, "grow_lvl"))
        g = (int)grow_lvl;
    else if (!strcmp(what, "loop_sec"))
        g = (int)cfg.loop_sec;
    /* v2.0 checks */
    else if (!strcmp(what, "chords"))
        g = (int)cfg.chords;
    else if (!strcmp(what, "color_stickers"))
        g = (int)cfg.color_stickers;
    else if (!strcmp(what, "duet_mode"))
        g = (int)cfg.duet_mode;
    else if (!strcmp(what, "idle_anim"))
        g = (int)cfg.idle_anim;
    else if (!strcmp(what, "sleep_idx"))
        g = (int)cfg.sleep_idx;
    else if (!strcmp(what, "asleep"))
        g = (int)is_asleep;
    else if (!strcmp(what, "simon_len"))
        g = (int)simon_len;
    else if (!strcmp(what, "simon_best"))
        g = (int)stars.simon_best;
    else if (!strcmp(what, "song_stars"))
        g = (cfg.song < 64u) ? (int)stars.song_stars[cfg.song] : 0;
    else if (!strcmp(what, "total_stars"))
        g = (int)stars_total();
    else if (!strcmp(what, "custom_count"))
        g = (int)custom_song_count_used();
    else if (!strcmp(what, "streak"))
        g = (int)cur_streak;
    else if (!strcmp(what, "best_streak"))
        g = (int)stars.best_streak;
    else if (!strcmp(what, "icon"))
        g = (int)song_icon_id(cfg.song);
    else if (!strcmp(what, "classic_view"))
        g = (int)cfg.classic_view;
    else
        return 0;
    *got = g;
    return 1;
}

void app_host_reboot(void)
{
    play_state = PLAY_IDLE;
    sec_idx = 0;
    grow_lvl = 0;
    refresh_section_locked();
    play_step = sec_start;
    rec_state = REC_OFF;
    celebrate_step = 0;
    pass_event = PASS_NONE;
    simon_len = 0;
    simon_pos = 0;
    simon_misses = 0;
    cur_streak = 0;
    is_asleep = 0;
    demo_step_dur_ms = 0;
    fall_step_ms = 0;
    fall_step_dur_ms = 0;
    {
        uint32_t ti;
        for (ti = 0; ti < NFREE_TRAILS; ti++)
            free_trails[ti].active = 0;
    }
    last_activity_ms = plat_ms();
    reset_pass_feedback_locked();
    metro_ticks = 0;
    clear_all_notes_locked();
}
