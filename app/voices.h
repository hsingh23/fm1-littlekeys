/* SPDX-License-Identifier: MPL-2.0
 * Curated dry piano-like, keyboard, and mallet voices on Sonivox EAS (zero reverb/chorus). */
#pragma once
#include <stdint.h>

typedef struct {
    const char *name;
    const char *short_name;
    uint8_t gm_prog;                     /* General MIDI program 0..127 */
    uint16_t accent;                     /* UI accent color (RGB565) */
} piano_voice_t;

static const piano_voice_t VOICES[] = {
    {"Grand Piano",    "GRAND",   0,  RGB(255, 196, 64)},
    {"Bright Piano",   "BRIGHT",  1,  RGB(255, 224, 96)},
    {"Electric Grand", "E.GRAND", 2,  RGB(120, 210, 255)},
    {"Honky-Tonk",     "HONKY",   3,  RGB(255, 150, 80)},
    {"Rhodes EP",      "RHODES",  4,  RGB(140, 230, 170)},
    {"FM Electric",    "FM EP",   5,  RGB(110, 200, 240)},
    {"Harpsichord",    "HARPSI",  6,  RGB(230, 170, 255)},
    {"Clavinet",       "CLAV",    7,  RGB(255, 140, 110)},
    {"Celesta",        "CELESTA", 8,  RGB(170, 230, 255)},
    {"Music Box",      "MUS BOX", 10, RGB(255, 175, 215)},
    {"Glockenspiel",   "GLOCK",   9,  RGB(255, 235, 130)},
    {"Vibraphone",     "VIBES",   11, RGB(130, 235, 220)},
    {"Marimba",        "MARIMBA", 12, RGB(240, 170, 100)},
    {"Xylophone",      "XYLO",    13, RGB(255, 120, 140)},
    {"Church Organ",   "ORGAN",   19, RGB(200, 180, 255)},
    {"Harp",           "HARP",    46, RGB(160, 240, 190)},
};

#define NVOICES ((uint32_t)(sizeof(VOICES) / sizeof(VOICES[0])))

/* Default sustain hold steps (ms) after key release — configurable via FX page or K3 */
static const uint16_t SUSTAIN_MS[] = {
    0, 100, 200, 300, 400, 500, 750, 1000, 1250, 1500, 2000, 2500, 3000
};
#define NSUSTAIN ((uint32_t)(sizeof(SUSTAIN_MS) / sizeof(SUSTAIN_MS[0])))
#define DEFAULT_SUSTAIN_IDX 5u           /* 500 ms: warm natural ring for toddler fingers */
