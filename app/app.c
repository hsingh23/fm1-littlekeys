/* SPDX-License-Identifier: MPL-2.0
 * Little Keys — Unity entry point for M-VAVE FM-1 (on tidelands/fm1-base). */
#include "engine.c"
#include "ui.c"

void app_init(void)
{
    config_load();
    if (!synth_ok)
        synth_ok = (uint8_t)(gm_init() == 0);
    apply_voice(cfg.voice);
}

void app_render(int32_t *lr, uint32_t n, uint32_t gain_q12)
{
    gm_render(lr, n, gain_q12);
}

void app_quiet(int32_t *lr, uint32_t n)
{
    gm_skip(lr, n);
}

void app_overload(void)
{
    gm_overload();
}

void app_panic(void)
{
    transport_stop();
    gm_panic();
}

void app_tick(void)
{
    in_tick = 1;
    engine_tick_1khz();
    in_tick = 0;
}

void app_ui_init(void)
{
    ui_init();
}

void app_frame(void)
{
    ui_frame();
}

void app_input_only(void)
{
    ui_input_only();
}

void app_say(const char *a, const char *b)
{
    ui_say(a, b);
}

int app_sysex(const uint8_t *p, uint32_t n)
{
    return engine_sysex(p, n);
}

void app_splash(void)
{
    lcd_fill(0, 0, 240, 240, BG_DARK);
    cv_begin(240, 96, BG_DARK);
    {
        int32_t w = text_w(&FONT_L, APP_NAME);
        cv_text((240 - w) / 2, 10, &FONT_L, APP_NAME, COL_GOLD);
        cv_rect((240 - w) / 2, 48, w, 3, COL_SKY);
        w = text_w(&FONT_S, APP_TAGLINE);
        cv_text((240 - w) / 2, 60, &FONT_S, APP_TAGLINE, C_WHITE);
    }
    cv_blit(0, 72);
}

#ifdef PLAT_HOST
#include "host.c"
#endif
