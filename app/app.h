/* SPDX-License-Identifier: MPL-2.0
 * Little Keys — Light-up piano teacher firmware for M-VAVE FM-1 (on tidelands/fm1-base). */
#pragma once
#include <stdint.h>
#include "plat.h"
#include "gm.h"

#define APP_NAME "LITTLE KEYS"
#define APP_TAGLINE "Light-up piano teacher"
#define APP_SPLASH_RGB RGB(64, 180, 255)
#define APP_BLOCK 256u                   /* 5.8 ms at 44.1 kHz (matches Sonivox EAS) */
#define APP_TICK                         /* 1 kHz tick for sustain, demo, metronome, idle, sleep */
#define APP_QUIET                        /* silence during BT radio boot trim */
#define APP_OVERLOAD                     /* shed synth polyphony if overloaded */
#define APP_SPLASH                       /* custom colorful toddler-friendly splash */
#define APP_TOUCH                        /* velocity from keys (fm1-base lib/touch.h) */
#define APP_BTDEV                        /* Bluetooth MIDI device scanner (fm1-base lib/btdev.h) */
#define APP_SYSEX                        /* SysEx custom song uploader + recording/stars export */
#define APP_BLE_AT_BOOT (!cfg.ble_off)

/* Persistent flash store layout (each object = A/B 8 KiB sector pair, safe on P25Q80 & UC25HQ80).
 * OBJ_PANEL (0xDC000) and OBJ_BLE (0xDE000) keep fm1-base's standard offsets. */
enum {
    OBJ_SETTINGS,
    OBJ_REC0,
    OBJ_REC1,
    OBJ_REC2,
    OBJ_REC3,
    OBJ_STARS,
    OBJ_CUSTOM0,
    OBJ_CUSTOM1,
    OBJ_CUSTOM2,
    OBJ_CUSTOM3,
    OBJ_PANEL,
    OBJ_BLE,
    OBJ_NOBJ
};
#define APP_STORE_MAP {0xFC000u, 0xD0000u, 0xD2000u, 0xD4000u, 0xD6000u, 0xD8000u, \
                       0xC0000u, 0xC2000u, 0xC4000u, 0xC6000u, 0xDC000u, 0xDE000u}

#define CFG_MAGIC_V1 0x4C4B5931u         /* "LKY1" (v0, auto-migrated) */
#define CFG_MAGIC_V2 0x4C4B5932u         /* "LKY2" (v1.0/1.1, auto-migrated) */
#define CFG_MAGIC    0x4C4B5933u         /* "LKY3" (v2.0) */
#define REC_MAGIC    0x4C4B5231u         /* "LKR1" */
#define STARS_MAGIC  0x4C4B5331u         /* "LKS1" */
#define CUST_MAGIC   0x4C4B4331u         /* "LKC1" */

#define NREC_SLOTS 4u
#define REC_MAX_EVENTS 256u
#define NCUSTOM_BANKS 4u
#define NCUSTOM_PER_BANK 4u
#define NCUSTOM_SONGS (NCUSTOM_BANKS * NCUSTOM_PER_BANK) /* 16 persistent custom uploaded songs */
#define CUSTOM_MAX_NOTES 96u
#define SIMON_MAX_LEN 32u

#define MIDI_BASE_KEY 53                 /* FM-1 physical key 0 = F3 (MIDI 53), key 26 = G5 (MIDI 79) */
#define MIDI_CTL_CH 15u                  /* MIDI Ch 16 (0-indexed): FM-1 panel buttons & encoders sync */
#define MIDI_CC_ENC0 16u                 /* Ch 16 CC 16..22: relative encoder deltas (64 + delta) */
#define MIDI_CC_MASTER 7u                /* Ch 16 CC 7: master volume knob (0..127) */
#define MIDI_CC_SYNC_SONG  24u           /* Ch 16 CC 24: current song index (0..41) -> companion app sync */
#define MIDI_CC_SYNC_MODE  25u           /* Ch 16 CC 25: current mode (0..5) -> companion app sync */
#define MIDI_CC_SYNC_TEMPO 26u           /* Ch 16 CC 26: tempo / 2 (25..80 -> 50..160 BPM) */
#define MIDI_CC_SYNC_STATE 27u           /* Ch 16 CC 27: play_state (0..12) */
#define MIDI_CC_SYNC_STEP  28u           /* Ch 16 CC 28: play_step (0..127) */

enum {
    MODE_LEARN  = 0,
    MODE_DEMO   = 1,
    MODE_ECHO   = 2,
    MODE_FINISH = 3,                     /* Call-and-Response "Finish the Line" */
    MODE_SIMON  = 4,                     /* Simon Says memory ear-training game */
    MODE_FREE   = 5,
    NMODES      = 6
};
enum { VIEW_MAIN = 0, VIEW_FX = 1, VIEW_REC = 2, VIEW_BLE = 3, VIEW_PRACTICE = 4, NVIEWS = 5 };
enum { PAT_FULL = 0, PAT_SHORT = 1, PAT_MED = 2, PAT_LONG = 3, PAT_GROW = 4, NPATS = 5 };
enum { TIMING_OFF = 0, TIMING_EASY = 1, TIMING_STRICT = 2, NTIMING = 3 };

typedef struct {
    uint32_t magic;
    uint8_t song;                        /* 0..NSONGS-1 built-in, +NCUSTOM_SONGS custom, +NREC_SLOTS recs */
    uint8_t voice;                       /* 0..NVOICES-1 curated piano-like voice */
    uint8_t mode;                        /* MODE_LEARN / DEMO / ECHO / FINISH / SIMON / FREE */
    uint8_t sustain_idx;                 /* index into SUSTAIN_MS[] */
    uint8_t tempo;                       /* 50..160 BPM */
    int8_t octave;                       /* -2..+2 (default 0: F3..G5) */
    uint8_t ble_off;                     /* 0 = Bluetooth MIDI on (default), 1 = off */
    uint8_t touch_vel;                   /* 0 = kid-friendly fixed loud vel (110), 1 = touch velocity */
    uint8_t rec_slot;                    /* active recording slot 0..NREC_SLOTS-1 */
    uint8_t guide_next;                  /* 1 = show half-bright LED on upcoming note */
    uint8_t memory_mode;                 /* 0 = show keys, 1 = memorize (hide keys until wrong press) */
    uint8_t metronome;                   /* 0 = off, 1 = on (woodblock click + LFO LED beat) */
    uint8_t timing_mode;                 /* TIMING_OFF / TIMING_EASY (+-42%) / TIMING_STRICT (+-24%) */
    uint8_t pat_size;                    /* PAT_FULL / PAT_SHORT / PAT_MED / PAT_LONG / PAT_GROW */
    uint8_t loop_sec;                    /* 1 = repeat pattern after playing once */
    uint8_t wrong_sound;                 /* 1 = audio alert on wrong key / off-beat timing */
    /* v2.0 additions (auto-initialized on LKY1/LKY2 upgrade) */
    uint8_t chords;                      /* 1 = gentle backing chords on right melody notes */
    uint8_t color_stickers;              /* 1 = rainbow key sticker dots on screen */
    uint8_t duet_mode;                   /* 0 = off, 1..6 = separate companion voice for external MIDI/Xkey */
    uint8_t idle_anim;                   /* 1 = gentle breathing wave across keys when idle */
    uint8_t sleep_idx;                   /* 0=OFF, 1=2m, 2=5m, 3=10m auto-dim backlight */
    uint8_t classic_view;                /* 0 = Falling Notes waterfall (default), 1 = Classic big-note card */
    uint8_t rsv[2];
} config_t;

/* Compact recorded event (4 bytes -> 256 events = 1024 B, fits easily in 3840 B flash sector) */
typedef struct {
    uint16_t dt_ms;                      /* delta time since previous event, clamped 0..60000 ms */
    uint8_t note;                        /* MIDI note 0..127 */
    uint8_t vel;                         /* >0 = Note On velocity, 0 = Note Off */
} rec_ev_t;

typedef struct {
    uint32_t magic;
    uint16_t count;                      /* number of valid events in ev[] */
    uint8_t voice;                       /* voice used when recording */
    uint8_t rsv;
    rec_ev_t ev[REC_MAX_EVENTS];
} rec_slot_t;

/* Persistent star ratings (0..3 stars per song) & Simon Says best score */
typedef struct {
    uint32_t magic;
    uint8_t simon_best;
    uint8_t best_streak;
    uint16_t total_completed;
    uint8_t song_stars[64];              /* index = song_idx (0..TOTAL_SONGS-1), value 0..3 */
} stars_t;

/* Persistent browser-uploaded custom song (216 B each -> 4 per 8 KiB A/B sector bank = 868 B) */
typedef struct {
    char title[20];
    uint8_t bpm;
    uint8_t count;                       /* 0 = empty slot, 1..CUSTOM_MAX_NOTES */
    uint8_t icon;                        /* ICON_* */
    uint8_t rsv;
    uint8_t notes[CUSTOM_MAX_NOTES];     /* MIDI note 53..79 */
    uint8_t durs[CUSTOM_MAX_NOTES];      /* eighth-note units 1..8 */
} custom_song_t;

typedef struct {
    uint32_t magic;
    custom_song_t songs[NCUSTOM_PER_BANK];
} custom_bank_t;

extern config_t cfg;
extern rec_slot_t rec_slots[NREC_SLOTS];
extern stars_t stars;
extern custom_bank_t custom_banks[NCUSTOM_BANKS];
extern uint8_t cfg_dirty;

/* Platform contract */
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t gain_q12);
void app_quiet(int32_t *lr, uint32_t n);
void app_overload(void);
void app_panic(void);
void app_tick(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);
void app_splash(void);
int app_sysex(const uint8_t *p, uint32_t n);

#define APP_GAIN(m) (((m) * (m)) >> 12)

/* Host simulator checks & commands */
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
#define APP_HOST_REBOOT
void app_host_reboot(void);
