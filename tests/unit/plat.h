/* SPDX-License-Identifier: MPL-2.0
 * The part of fm1-base's plat.h the app uses, for tests/unit/engine_test.c: no submodule needed. */
#pragma once
#include <stdint.h>

#define PLAT_POOL
#define RGB(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
#define C_WHITE RGB(255, 255, 255)

enum { B_FX, B_SEL, B_ENV, B_LFO, B_EDIT, B_GLO, B_HOME, B_SAVE, B_ARP, B_SEQ, B_PLAY, B_REC,
       B_OCTDN, B_OCTUP, NB };
enum { EN_SELECT, EN_ALGO, EN_PRESET, EN_K1, EN_K2, EN_K3, EN_K4, NE };
#define NKEYS 27
#define PLAT_WHITE_KEYS {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26}
#define PLAT_BLACK_KEYS {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25}
#define LED_PLAY_GREEN (1u << NB)
#define PLAT_BACKLIGHT_FULL 16u
#define PLAT_BACKLIGHT_MIN 1u
#define TO_USB 1u
#define TO_BLE 2u
#define FM1B_BLE 1
#define BLE_OFF 0
#define FM1B_BLE_CENTRAL 1

uint32_t plat_ms(void);
int plat_midi_in(uint32_t *pkt, int *port);
void plat_midi_send(uint32_t pkt, uint32_t to);
int plat_sysex_send(const uint8_t *frame, uint32_t n);
int plat_store_load(uint32_t obj, void *dst, uint32_t max);
int plat_store_save(uint32_t obj, const void *src, uint32_t len);
uint32_t plat_buttons(void);
int plat_enc(int k);
uint32_t touch_keys(void);

static inline uint32_t plat_lock(void) { return 0; }
static inline void plat_unlock(uint32_t f) { (void)f; }
static inline int32_t clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline uint32_t plat_master(void) { return 4096; }
static inline int plat_battery(void) { return 100; }
static inline void plat_backlight(uint32_t level) { (void)level; }
static inline void plat_lights(uint32_t b, uint32_t k, uint32_t db, uint32_t dk, int on)
{ (void)b; (void)k; (void)db; (void)dk; (void)on; }
static inline void plat_lights_mid(uint32_t b, uint32_t k) { (void)b; (void)k; }
static inline int plat_ble_connected(void) { return 0; }
static inline int plat_ble_state(void) { return 0; }
static inline void plat_ble_enable(int on) { (void)on; }
static inline void touch_poll(void) {}
static inline uint32_t touch_vel(uint32_t k) { (void)k; return 100; }

enum { BTDEV_NONE, BTDEV_CONNECTING, BTDEV_CONNECTED };
static inline void btdev_page(int on) { (void)on; }
static inline int btdev_event(void) { return BTDEV_NONE; }
static inline const char *btdev_word(int ev) { (void)ev; return ""; }
static inline const char *btdev_name(void) { return ""; }
static inline int btdev_count(void) { return 0; }
static inline int btdev_pick(void) { return 0; }
static inline void btdev_choose(int i) { (void)i; }
static inline int btdev_ready(void) { return 0; }
static inline int btdev_save(void) { return BTDEV_NONE; }
static inline void btdev_title(char *t) { t[0] = 0; }
static inline int btdev_found(int i, char *name, int *rssi) { (void)i; (void)name; (void)rssi; return 0; }

enum { ANN_NOW };
static inline int ann_on(void) { return 0; }
static inline void ann_say(const char *t, uint32_t at, int how) { (void)t; (void)at; (void)how; }
static inline void ann_tick(uint32_t now) { (void)now; }

typedef struct { int h; } font_t;
static const font_t FONT_L, FONT_S, FONT_XS, FONT_T;
static inline int32_t text_w(const font_t *f, const char *s) { (void)f; (void)s; return 0; }
static inline void palette_set(uint32_t p) { (void)p; }
static inline void lcd_fill(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{ (void)x; (void)y; (void)w; (void)h; (void)c; }
static inline void cv_begin(int32_t w, int32_t h, uint16_t c) { (void)w; (void)h; (void)c; }
static inline void cv_blit(int32_t x, int32_t y) { (void)x; (void)y; }
static inline void cv_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{ (void)x; (void)y; (void)w; (void)h; (void)c; }
static inline void cv_text(int32_t x, int32_t y, const font_t *f, const char *s, uint16_t c)
{ (void)x; (void)y; (void)f; (void)s; (void)c; }
