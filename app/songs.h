/* SPDX-License-Identifier: MPL-2.0
 * 22 classic songs arranged for a 3-year-old on the M-VAVE FM-1 (27 keys: F3..G5, MIDI 53..79).
 * Every single note lands cleanly on a physical key at octave 0 — no octave shifting needed! */
#pragma once
#include <stdint.h>

/* MIDI note numbers inside FM-1 range F3(53)..G5(79) */
enum {
    N_F3  = 53, N_FS3 = 54, N_G3  = 55, N_GS3 = 56, N_A3  = 57, N_AS3 = 58, N_B3  = 59,
    N_C4  = 60, N_CS4 = 61, N_D4  = 62, N_DS4 = 63, N_E4  = 64, N_F4  = 65, N_FS4 = 66,
    N_G4  = 67, N_GS4 = 68, N_A4  = 69, N_AS4 = 70, N_B4  = 71,
    N_C5  = 72, N_CS5 = 73, N_D5  = 74, N_DS5 = 75, N_E5  = 76, N_F5  = 77, N_FS5 = 78, N_G5 = 79
};

typedef struct {
    uint8_t note;                        /* MIDI note (53..79) */
    uint8_t dur;                         /* duration in eighth-note units (2 = quarter, 4 = half) */
} song_note_t;

typedef struct {
    const char *title;
    const char *tier;                    /* "EASY", "RHYME", "FUN", "BLK KEY" */
    uint8_t default_bpm;
    uint8_t icon;                        /* ICON_* picture badge */
    uint8_t count;
    const song_note_t *notes;
    uint8_t nphrases;                    /* musical phrase count (1..8) */
    uint8_t phrases[8];                  /* start note index of each musical phrase */
} song_t;

/* --- Tier 1: Starter Songs (3-4 notes) --- */
static const song_note_t S_HOT_CROSS_BUNS[] = {
    {N_E4,2},{N_D4,2},{N_C4,4},
    {N_E4,2},{N_D4,2},{N_C4,4},
    {N_C4,1},{N_C4,1},{N_C4,1},{N_C4,1},{N_D4,1},{N_D4,1},{N_D4,1},{N_D4,1},
    {N_E4,2},{N_D4,2},{N_C4,4}
};

static const song_note_t S_RAIN_RAIN[] = {
    {N_G4,2},{N_E4,2},{N_G4,1},{N_G4,1},{N_E4,2},
    {N_G4,1},{N_G4,1},{N_E4,1},{N_A4,1},{N_G4,1},{N_G4,1},{N_E4,2},
    {N_F4,1},{N_F4,1},{N_D4,2},{N_F4,1},{N_F4,1},{N_D4,2},
    {N_G4,1},{N_G4,1},{N_E4,1},{N_D4,1},{N_C4,4}
};

static const song_note_t S_MARY_LAMB[] = {
    {N_E4,2},{N_D4,2},{N_C4,2},{N_D4,2},{N_E4,2},{N_E4,2},{N_E4,4},
    {N_D4,2},{N_D4,2},{N_D4,4},{N_E4,2},{N_G4,2},{N_G4,4},
    {N_E4,2},{N_D4,2},{N_C4,2},{N_D4,2},{N_E4,2},{N_E4,2},{N_E4,2},{N_E4,2},
    {N_D4,2},{N_D4,2},{N_E4,2},{N_D4,2},{N_C4,6}
};

static const song_note_t S_BABY_SHARK[] = {
    {N_C4,2},{N_D4,2},{N_F4,1},{N_F4,1},{N_F4,1},{N_F4,1},{N_F4,1},{N_F4,1},
    {N_C4,1},{N_D4,1},{N_F4,1},{N_F4,1},{N_F4,1},{N_F4,1},{N_F4,1},{N_F4,1},
    {N_C4,1},{N_D4,1},{N_F4,1},{N_F4,1},{N_F4,1},{N_F4,1},{N_F4,1},{N_F4,1},
    {N_F4,2},{N_F4,2},{N_E4,4}
};

static const song_note_t S_THREE_BLIND_MICE[] = {
    {N_E4,2},{N_D4,2},{N_C4,4},
    {N_E4,2},{N_D4,2},{N_C4,4},
    {N_G4,2},{N_F4,1},{N_F4,1},{N_E4,4},
    {N_G4,2},{N_F4,1},{N_F4,1},{N_E4,4}
};

/* --- Tier 2: Nursery Rhymes (5-6 notes) --- */
static const song_note_t S_TWINKLE[] = {
    {N_C4,2},{N_C4,2},{N_G4,2},{N_G4,2},{N_A4,2},{N_A4,2},{N_G4,4},
    {N_F4,2},{N_F4,2},{N_E4,2},{N_E4,2},{N_D4,2},{N_D4,2},{N_C4,4},
    {N_G4,2},{N_G4,2},{N_F4,2},{N_F4,2},{N_E4,2},{N_E4,2},{N_D4,4},
    {N_G4,2},{N_G4,2},{N_F4,2},{N_F4,2},{N_E4,2},{N_E4,2},{N_D4,4},
    {N_C4,2},{N_C4,2},{N_G4,2},{N_G4,2},{N_A4,2},{N_A4,2},{N_G4,4},
    {N_F4,2},{N_F4,2},{N_E4,2},{N_E4,2},{N_D4,2},{N_D4,2},{N_C4,4}
};

static const song_note_t S_ABC_SONG[] = {
    {N_C4,2},{N_C4,2},{N_G4,2},{N_G4,2},{N_A4,2},{N_A4,2},{N_G4,4},
    {N_F4,2},{N_F4,2},{N_E4,2},{N_E4,2},{N_D4,1},{N_D4,1},{N_D4,1},{N_D4,1},{N_C4,4},
    {N_G4,2},{N_G4,2},{N_F4,4},{N_E4,2},{N_E4,2},{N_D4,4},
    {N_G4,2},{N_G4,2},{N_F4,4},{N_E4,2},{N_E4,2},{N_D4,4},
    {N_C4,2},{N_C4,2},{N_G4,2},{N_G4,2},{N_A4,2},{N_A4,2},{N_G4,4},
    {N_F4,2},{N_F4,2},{N_E4,2},{N_E4,2},{N_D4,2},{N_D4,2},{N_C4,4}
};

static const song_note_t S_BAA_BAA[] = {
    {N_C4,2},{N_C4,2},{N_G4,2},{N_G4,2},{N_A4,1},{N_A4,1},{N_A4,1},{N_A4,1},{N_G4,4},
    {N_F4,2},{N_F4,2},{N_E4,2},{N_E4,2},{N_D4,2},{N_D4,2},{N_C4,4}
};

static const song_note_t S_JINGLE_BELLS[] = {
    {N_E4,2},{N_E4,2},{N_E4,4},{N_E4,2},{N_E4,2},{N_E4,4},
    {N_E4,2},{N_G4,2},{N_C4,3},{N_D4,1},{N_E4,6},
    {N_F4,2},{N_F4,2},{N_F4,3},{N_F4,1},{N_F4,2},{N_E4,2},{N_E4,2},{N_E4,1},{N_E4,1},
    {N_E4,2},{N_D4,2},{N_D4,2},{N_E4,2},{N_D4,4},{N_G4,4},
    {N_E4,2},{N_E4,2},{N_E4,4},{N_E4,2},{N_E4,2},{N_E4,4},
    {N_E4,2},{N_G4,2},{N_C4,3},{N_D4,1},{N_E4,6},
    {N_F4,2},{N_F4,2},{N_F4,3},{N_F4,1},{N_F4,2},{N_E4,2},{N_E4,2},{N_E4,1},{N_E4,1},
    {N_G4,2},{N_G4,2},{N_F4,2},{N_D4,2},{N_C4,6}
};

static const song_note_t S_LONDON_BRIDGE[] = {
    {N_G4,3},{N_A4,1},{N_G4,2},{N_F4,2},{N_E4,2},{N_F4,2},{N_G4,4},
    {N_D4,2},{N_E4,2},{N_F4,4},{N_E4,2},{N_F4,2},{N_G4,4},
    {N_G4,3},{N_A4,1},{N_G4,2},{N_F4,2},{N_E4,2},{N_F4,2},{N_G4,4},
    {N_D4,4},{N_G4,4},{N_E4,2},{N_C4,4}
};

static const song_note_t S_ROW_BOAT[] = {
    {N_C4,3},{N_C4,3},{N_C4,2},{N_D4,1},{N_E4,3},
    {N_E4,2},{N_D4,1},{N_E4,2},{N_F4,1},{N_G4,6},
    {N_C5,1},{N_C5,1},{N_C5,1},{N_G4,1},{N_G4,1},{N_G4,1},
    {N_E4,1},{N_E4,1},{N_E4,1},{N_C4,1},{N_C4,1},{N_C4,1},
    {N_G4,2},{N_F4,1},{N_E4,2},{N_D4,1},{N_C4,6}
};

static const song_note_t S_ODE_TO_JOY[] = {
    {N_E4,2},{N_E4,2},{N_F4,2},{N_G4,2},{N_G4,2},{N_F4,2},{N_E4,2},{N_D4,2},
    {N_C4,2},{N_C4,2},{N_D4,2},{N_E4,2},{N_E4,3},{N_D4,1},{N_D4,4},
    {N_E4,2},{N_E4,2},{N_F4,2},{N_G4,2},{N_G4,2},{N_F4,2},{N_E4,2},{N_D4,2},
    {N_C4,2},{N_C4,2},{N_D4,2},{N_E4,2},{N_D4,3},{N_C4,1},{N_C4,4}
};

/* --- Tier 3: One-Octave Favorites (G3..A4) --- */
static const song_note_t S_OLD_MACDONALD[] = {
    {N_C4,2},{N_C4,2},{N_C4,2},{N_G3,2},{N_A3,2},{N_A3,2},{N_G3,4},
    {N_E4,2},{N_E4,2},{N_D4,2},{N_D4,2},{N_C4,6},{N_G3,2},
    {N_C4,2},{N_C4,2},{N_C4,2},{N_G3,2},{N_A3,2},{N_A3,2},{N_G3,4},
    {N_E4,2},{N_E4,2},{N_D4,2},{N_D4,2},{N_C4,6}
};

static const song_note_t S_WHEELS_BUS[] = {
    {N_G3,2},{N_C4,2},{N_C4,1},{N_C4,1},{N_C4,2},{N_E4,2},{N_G4,2},{N_E4,2},{N_C4,4},
    {N_D4,2},{N_B3,2},{N_G3,4},{N_C4,2},{N_E4,2},{N_G4,2},{N_E4,2},{N_C4,4},
    {N_G3,2},{N_C4,2},{N_C4,1},{N_C4,1},{N_C4,2},{N_E4,2},{N_G4,2},{N_E4,2},{N_C4,4},
    {N_D4,2},{N_G3,2},{N_G3,2},{N_C4,6}
};

static const song_note_t S_ITSY_SPIDER[] = {
    {N_G3,1},{N_C4,2},{N_C4,1},{N_C4,2},{N_D4,1},{N_E4,3},{N_E4,2},
    {N_E4,1},{N_D4,2},{N_C4,1},{N_D4,2},{N_E4,1},{N_C4,4},
    {N_E4,2},{N_E4,1},{N_F4,2},{N_G4,3},{N_G4,2},{N_F4,1},{N_E4,2},{N_F4,1},{N_G4,2},{N_E4,4},
    {N_C4,2},{N_C4,1},{N_D4,2},{N_E4,3},{N_E4,2},{N_D4,1},{N_C4,2},{N_D4,1},{N_E4,2},{N_C4,4},
    {N_G3,1},{N_G3,1},{N_C4,2},{N_C4,1},{N_C4,2},{N_D4,1},{N_E4,3},{N_E4,2},
    {N_E4,1},{N_D4,2},{N_C4,1},{N_D4,2},{N_E4,1},{N_C4,4}
};

static const song_note_t S_ARE_YOU_SLEEPING[] = {
    {N_C4,2},{N_D4,2},{N_E4,2},{N_C4,2},{N_C4,2},{N_D4,2},{N_E4,2},{N_C4,2},
    {N_E4,2},{N_F4,2},{N_G4,4},{N_E4,2},{N_F4,2},{N_G4,4},
    {N_G4,1},{N_A4,1},{N_G4,1},{N_F4,1},{N_E4,2},{N_C4,2},
    {N_G4,1},{N_A4,1},{N_G4,1},{N_F4,1},{N_E4,2},{N_C4,2},
    {N_C4,2},{N_G3,2},{N_C4,4},{N_C4,2},{N_G3,2},{N_C4,4}
};

static const song_note_t S_IF_YOURE_HAPPY[] = {
    {N_G3,1},{N_G3,1},{N_C4,2},{N_C4,2},{N_C4,2},{N_C4,2},{N_C4,2},{N_B3,2},{N_C4,2},{N_D4,4},
    {N_G3,1},{N_G3,1},{N_D4,2},{N_D4,2},{N_D4,2},{N_D4,2},{N_D4,2},{N_C4,2},{N_D4,2},{N_E4,4},
    {N_E4,1},{N_E4,1},{N_F4,2},{N_F4,2},{N_F4,2},{N_A4,2},{N_A4,2},{N_F4,2},{N_F4,2},{N_E4,2},
    {N_E4,2},{N_D4,2},{N_D4,2},{N_C4,4}
};

static const song_note_t S_HAPPY_BIRTHDAY[] = {
    {N_G3,1},{N_G3,1},{N_A3,2},{N_G3,2},{N_C4,2},{N_B3,4},
    {N_G3,1},{N_G3,1},{N_A3,2},{N_G3,2},{N_D4,2},{N_C4,4},
    {N_G3,1},{N_G3,1},{N_G4,2},{N_E4,2},{N_C4,2},{N_B3,2},{N_A3,4},
    {N_F4,1},{N_F4,1},{N_E4,2},{N_C4,2},{N_D4,2},{N_C4,4}
};

static const song_note_t S_HEAD_SHOULDERS[] = {
    {N_C4,2},{N_C4,1},{N_D4,1},{N_E4,2},{N_C4,2},{N_E4,2},{N_D4,4},
    {N_C4,2},{N_C4,1},{N_D4,1},{N_E4,2},{N_C4,2},{N_D4,4},
    {N_C4,2},{N_C4,1},{N_D4,1},{N_E4,2},{N_C4,2},{N_F4,2},{N_E4,2},{N_D4,2},
    {N_G3,2},{N_A3,2},{N_B3,2},{N_C4,4}
};

static const song_note_t S_RING_ROSIE[] = {
    {N_G4,2},{N_G4,2},{N_E4,2},{N_A4,2},{N_G4,4},{N_E4,4},
    {N_F4,2},{N_G4,2},{N_E4,2},{N_A4,2},{N_G4,4},{N_E4,4},
    {N_G4,2},{N_E4,2},{N_G4,2},{N_E4,2},{N_G4,2},{N_E4,2},{N_C4,4}
};

/* --- Tier 4: All Black Keys Bonus --- */
static const song_note_t S_MARY_BLACK[] = {
    {N_AS4,2},{N_GS4,2},{N_FS4,2},{N_GS4,2},{N_AS4,2},{N_AS4,2},{N_AS4,4},
    {N_GS4,2},{N_GS4,2},{N_GS4,4},{N_AS4,2},{N_CS5,2},{N_CS5,4},
    {N_AS4,2},{N_GS4,2},{N_FS4,2},{N_GS4,2},{N_AS4,2},{N_AS4,2},{N_AS4,2},{N_AS4,2},
    {N_GS4,2},{N_GS4,2},{N_AS4,2},{N_GS4,2},{N_FS4,6}
};

static const song_note_t S_OLD_MAC_BLACK[] = {
    {N_FS4,2},{N_FS4,2},{N_FS4,2},{N_CS4,2},{N_DS4,2},{N_DS4,2},{N_CS4,4},
    {N_AS4,2},{N_AS4,2},{N_GS4,2},{N_GS4,2},{N_FS4,6}
};

#define SONG_ENTRY(t, tr, bpm, ic, arr, np, ...) \
    { t, tr, bpm, ic, (uint8_t)(sizeof(arr) / sizeof((arr)[0])), arr, np, { __VA_ARGS__ } }

static const song_t SONGS[] = {
    SONG_ENTRY("Hot Cross Buns",     "EASY",    96,  ICON_BUN,    S_HOT_CROSS_BUNS,   4,  0, 3, 6, 14),
    SONG_ENTRY("Rain Rain Go Away",  "EASY",    100, ICON_RAIN,   S_RAIN_RAIN,        4,  0, 5, 12, 18),
    SONG_ENTRY("Mary Had a Lamb",    "EASY",    104, ICON_LAMB,   S_MARY_LAMB,        4,  0, 7, 13, 21),
    SONG_ENTRY("Baby Shark",         "EASY",    112, ICON_SHARK,  S_BABY_SHARK,       4,  0, 8, 16, 24),
    SONG_ENTRY("Three Blind Mice",   "EASY",    100, ICON_MOUSE,  S_THREE_BLIND_MICE, 4,  0, 3, 6, 10),
    SONG_ENTRY("Twinkle Twinkle",    "RHYME",   96,  ICON_STAR,   S_TWINKLE,          6,  0, 7, 14, 21, 28, 35),
    SONG_ENTRY("ABC Song",           "RHYME",   96,  ICON_ABC,    S_ABC_SONG,         6,  0, 7, 16, 22, 28, 35),
    SONG_ENTRY("Baa Baa Blk Sheep",  "RHYME",   96,  ICON_LAMB,   S_BAA_BAA,          2,  0, 9),
    SONG_ENTRY("Jingle Bells",       "RHYME",   112, ICON_BELL,   S_JINGLE_BELLS,     8,  0, 6, 11, 20, 26, 32, 37, 46),
    SONG_ENTRY("London Bridge",      "RHYME",   108, ICON_BRIDGE, S_LONDON_BRIDGE,    4,  0, 7, 13, 20),
    SONG_ENTRY("Row Row Your Boat",  "RHYME",   96,  ICON_BOAT,   S_ROW_BOAT,         5,  0, 5, 10, 16, 22),
    SONG_ENTRY("Ode to Joy",         "RHYME",   104, ICON_NOTE,   S_ODE_TO_JOY,       4,  0, 8, 15, 23),
    SONG_ENTRY("Old MacDonald",      "FUN",     108, ICON_FARM,   S_OLD_MACDONALD,    4,  0, 7, 12, 20),
    SONG_ENTRY("Wheels on the Bus",  "FUN",     112, ICON_BUS,    S_WHEELS_BUS,       4,  0, 9, 17, 26),
    SONG_ENTRY("Itsy Bitsy Spider",  "FUN",     100, ICON_SPIDER, S_ITSY_SPIDER,      6,  0, 7, 13, 23, 33, 41),
    SONG_ENTRY("Are You Sleeping",   "FUN",     104, ICON_MOON,   S_ARE_YOU_SLEEPING, 7,  0, 4, 8, 11, 14, 20, 26),
    SONG_ENTRY("If You're Happy",    "FUN",     112, ICON_SMILE,  S_IF_YOURE_HAPPY,   7,  0, 5, 10, 15, 20, 26, 30),
    SONG_ENTRY("Happy Birthday",     "FUN",     96,  ICON_CAKE,   S_HAPPY_BIRTHDAY,   4,  0, 6, 12, 19),
    SONG_ENTRY("Head & Shoulders",   "FUN",     104, ICON_HEART,  S_HEAD_SHOULDERS,   4,  0, 7, 13, 21),
    SONG_ENTRY("Ring Around Rosie",  "FUN",     108, ICON_HEART,  S_RING_ROSIE,       3,  0, 6, 12),
    SONG_ENTRY("Mary (Black Keys)",  "BLK KEY", 100, ICON_KEYS,   S_MARY_BLACK,       4,  0, 7, 13, 21),
    SONG_ENTRY("Old Mac (Black)",    "BLK KEY", 104, ICON_KEYS,   S_OLD_MAC_BLACK,    2,  0, 7),
};

#define NSONGS ((uint32_t)(sizeof(SONGS) / sizeof(SONGS[0])))
#define CUSTOM_SONG_BASE (NSONGS)
#define REC_SONG_BASE (NSONGS + NCUSTOM_SONGS)
#define TOTAL_SONGS (NSONGS + NCUSTOM_SONGS + NREC_SLOTS)
