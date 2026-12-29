/* SPDX-License-Identifier: MPL-2.0
 * Curated dry piano-like, sculpted acoustic, keyboard, and mallet voices on Sonivox EAS (zero reverb/chorus). */
#pragma once
#include <stdint.h>

/* Voice layering flags (multi-channel sculpting on EAS with zero extra flash!) */
enum {
    VFLAG_PLAIN   = 0,                   /* single dry GM program on Ch 0 */
    VFLAG_CONCERT = 1,                   /* rich stereo Concert Grand: Ch 0 + slightly warm Ch 2 layer */
    VFLAG_FELT    = 2,                   /* mellow Felt Piano: softer attack + warm low-pass brightness */
    VFLAG_TOY     = 3,                   /* Toy Piano: crisp Celesta + sparkling Glockenspiel octave layer */
};

typedef struct {
    const char *name;
    const char *short_name;
    uint8_t gm_prog;                     /* General MIDI program 0..127 */
    uint8_t flags;                       /* VFLAG_* */
    uint16_t accent;                     /* UI accent color (RGB565) */
} piano_voice_t;

static const piano_voice_t VOICES[] = {
    {"Grand Piano",    "GRAND",   0,  VFLAG_PLAIN,   RGB(255, 196, 64)},
    {"Concert Grand",  "CONCERT", 0,  VFLAG_CONCERT, RGB(255, 224, 110)},
    {"Felt Piano",     "FELT",    0,  VFLAG_FELT,    RGB(240, 188, 148)},
    {"Toy Piano",      "TOY PNO", 8,  VFLAG_TOY,     RGB(255, 150, 210)},
    {"Bright Piano",   "BRIGHT",  1,  VFLAG_PLAIN,   RGB(255, 224, 96)},
    {"Electric Grand", "E.GRAND", 2,  VFLAG_PLAIN,   RGB(120, 210, 255)},
    {"Honky-Tonk",     "HONKY",   3,  VFLAG_PLAIN,   RGB(255, 150, 80)},
    {"Rhodes EP",      "RHODES",  4,  VFLAG_PLAIN,   RGB(140, 230, 170)},
    {"FM Electric",    "FM EP",   5,  VFLAG_PLAIN,   RGB(110, 200, 240)},
    {"Harpsichord",    "HARPSI",  6,  VFLAG_PLAIN,   RGB(230, 170, 255)},
    {"Clavinet",       "CLAV",    7,  VFLAG_PLAIN,   RGB(255, 140, 110)},
    {"Celesta",        "CELESTA", 8,  VFLAG_PLAIN,   RGB(170, 230, 255)},
    {"Music Box",      "MUS BOX", 10, VFLAG_PLAIN,   RGB(255, 175, 215)},
    {"Glockenspiel",   "GLOCK",   9,  VFLAG_PLAIN,   RGB(255, 235, 130)},
    {"Vibraphone",     "VIBES",   11, VFLAG_PLAIN,   RGB(130, 235, 220)},
    {"Marimba",        "MARIMBA", 12, VFLAG_PLAIN,   RGB(240, 170, 100)},
    {"Xylophone",      "XYLO",    13, VFLAG_PLAIN,   RGB(255, 120, 140)},
    {"Church Organ",   "ORGAN",   19, VFLAG_PLAIN,   RGB(200, 180, 255)},
    {"Harp",           "HARP",    46, VFLAG_PLAIN,   RGB(160, 240, 190)},
};

#define NVOICES ((uint32_t)(sizeof(VOICES) / sizeof(VOICES[0])))

/* Duet companion voices for external keyboards (CME Xkey) on Ch 3 */
static const uint8_t DUET_GM_PROGS[] = { 4, 46, 0, 11, 12, 19 }; /* Rhodes, Harp, Grand, Vibes, Marimba, Organ */
static const char *const DUET_NAMES[] = { "OFF", "RHODES", "HARP", "PIANO", "VIBES", "MARIMBA", "ORGAN" };
#define NDUET_MODES 7u                   /* 0 = OFF (same voice as FM-1), 1..6 = companion voice on Ch 3 */

/* Auto-dim sleep timer options (minutes, 0 = OFF) */
static const uint8_t SLEEP_MINS[] = { 0, 2, 5, 10 };
static const char *const SLEEP_NAMES[] = { "OFF", "2m", "5m", "10m" };
#define NSLEEP 4u
#define DEFAULT_SLEEP_IDX 2u             /* 5 minutes */

/* Default sustain hold steps (ms) after key release — configurable via FX page or K3 */
static const uint16_t SUSTAIN_MS[] = {
    0, 100, 200, 300, 400, 500, 750, 1000, 1250, 1500, 2000, 2500, 3000
};
#define NSUSTAIN ((uint32_t)(sizeof(SUSTAIN_MS) / sizeof(SUSTAIN_MS[0])))
#define DEFAULT_SUSTAIN_IDX 5u           /* 500 ms: warm natural ring for toddler fingers */
