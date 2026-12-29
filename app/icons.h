/* SPDX-License-Identifier: MPL-2.0
 * Little Keys — 12x12 toddler-friendly pixel icons (scaled cleanly to 24x24 inside 28x28 badge)
 * and Rainbow Piano Sticker color palette (C=Red, D=Orange, E=Yellow, F=Green, G=Blue, A=Purple, B=Pink). */
#pragma once
#include <stdint.h>

/* Iconic shapes for non-reading 3-year-olds */
enum {
    ICON_BUN = 0,     /* Hot Cross Buns */
    ICON_RAIN,        /* Rain Rain Go Away */
    ICON_LAMB,        /* Mary Had a Lamb / Baa Baa */
    ICON_SHARK,       /* Baby Shark */
    ICON_MOUSE,       /* Three Blind Mice */
    ICON_STAR,        /* Twinkle Twinkle */
    ICON_ABC,         /* ABC Song */
    ICON_BELL,        /* Jingle Bells */
    ICON_BRIDGE,      /* London Bridge */
    ICON_BOAT,        /* Row Your Boat */
    ICON_NOTE,        /* Ode to Joy / Custom Song */
    ICON_FARM,        /* Old MacDonald */
    ICON_BUS,         /* Wheels on the Bus */
    ICON_SPIDER,      /* Itsy Bitsy Spider */
    ICON_MOON,        /* Are You Sleeping */
    ICON_SMILE,       /* If You're Happy */
    ICON_CAKE,        /* Happy Birthday */
    ICON_HEART,       /* Head & Shoulders / Ring Around Rosie */
    ICON_KEYS,        /* Black Key Songs */
    ICON_MIC,         /* User Recording */
    NICONS
};

/* Classic 7-color toddler piano dot sticker palette by pitch class (0=C..11=B) */
static const uint16_t STICKER_COL[12] = {
    RGB(255,  72,  72),  /* C  - Red */
    RGB(220, 110,  60),  /* C# - Deep Orange */
    RGB(255, 152,  48),  /* D  - Orange */
    RGB(240, 185,  50),  /* D# - Amber */
    RGB(255, 224,  54),  /* E  - Yellow */
    RGB( 72, 218, 112),  /* F  - Green */
    RGB( 56, 200, 176),  /* F# - Teal */
    RGB( 68, 178, 255),  /* G  - Blue */
    RGB(110, 130, 255),  /* G# - Indigo */
    RGB(178, 108, 255),  /* A  - Purple */
    RGB(225, 110, 235),  /* A# - Violet */
    RGB(255, 118, 196),  /* B  - Pink */
};

/* 12x12 compact 1-bit pixel bitmaps (12 uint16_t rows, bit 11 = left .. bit 0 = right, max 0x0FFF) */
typedef struct {
    uint16_t fg;
    uint16_t bg;
    uint16_t rows[12];
} icon12_t;

static const icon12_t ICONS[NICONS] = {
    /* ICON_BUN: Hot Cross Bun (round bun with cross cut) */
    { RGB(255, 204, 110), RGB(76, 46, 24), {
        0x00F0, 0x03FC, 0x079E, 0x0F9F, 0x0F9F, 0x0000, 0x0000, 0x0F9F, 0x0F9F, 0x079E, 0x03FC, 0x00F0
    }},
    /* ICON_RAIN: Cloud + Raindrops */
    { RGB(110, 205, 255), RGB(26, 46, 74), {
        0x00E0, 0x03F8, 0x07FC, 0x0FFE, 0x0FFE, 0x07FC, 0x0000, 0x0444, 0x0444, 0x0222, 0x0222, 0x0000
    }},
    /* ICON_LAMB: Fluffy Lamb */
    { RGB(248, 248, 255), RGB(44, 62, 54), {
        0x01E0, 0x07F8, 0x0FFC, 0x0FFE, 0x0F3E, 0x0FFE, 0x07FC, 0x03F8, 0x0210, 0x0210, 0x0210, 0x0000
    }},
    /* ICON_SHARK: Shark Fin & Wave */
    { RGB(120, 210, 255), RGB(18, 44, 72), {
        0x0020, 0x0060, 0x00E0, 0x01E0, 0x03E0, 0x07F0, 0x07F8, 0x0FF8, 0x0000, 0x0E73, 0x039C, 0x0000
    }},
    /* ICON_MOUSE: Mouse with Big Ears */
    { RGB(215, 205, 230), RGB(46, 38, 62), {
        0x071C, 0x0FBE, 0x0FBE, 0x07FC, 0x03F8, 0x06D8, 0x07FC, 0x03F8, 0x01F0, 0x00E0, 0x0040, 0x0000
    }},
    /* ICON_STAR: Bright 5-Point Star */
    { RGB(255, 224, 64), RGB(48, 38, 16), {
        0x0060, 0x0060, 0x00F0, 0x01F8, 0x0FFF, 0x07FE, 0x03FC, 0x01F8, 0x03FC, 0x079E, 0x0E07, 0x0000
    }},
    /* ICON_ABC: Block "A" */
    { RGB(255, 130, 110), RGB(62, 26, 26), {
        0x00E0, 0x01F0, 0x0318, 0x060C, 0x060C, 0x07FC, 0x07FC, 0x060C, 0x060C, 0x060C, 0x0000, 0x0000
    }},
    /* ICON_BELL: Jingle Bell */
    { RGB(255, 214, 70), RGB(58, 44, 16), {
        0x0060, 0x01F8, 0x03FC, 0x03FC, 0x07FE, 0x07FE, 0x07FE, 0x0FFF, 0x0FFF, 0x00F0, 0x0060, 0x0000
    }},
    /* ICON_BRIDGE: Arch Bridge */
    { RGB(255, 168, 96), RGB(56, 34, 24), {
        0x0000, 0x0402, 0x0E07, 0x0FFF, 0x0FFF, 0x0E77, 0x0C33, 0x0C03, 0x0C03, 0x0FFF, 0x0000, 0x0000
    }},
    /* ICON_BOAT: Sailboat */
    { RGB(104, 232, 184), RGB(20, 52, 58), {
        0x0040, 0x0060, 0x00E0, 0x01E0, 0x03E0, 0x07E0, 0x0040, 0x0FFF, 0x07FE, 0x03FC, 0x0000, 0x0E73
    }},
    /* ICON_NOTE: Music Note */
    { RGB(196, 146, 255), RGB(42, 28, 66), {
        0x003F, 0x003F, 0x0033, 0x0033, 0x0033, 0x0033, 0x03B3, 0x07F3, 0x07F3, 0x03E0, 0x0000, 0x0000
    }},
    /* ICON_FARM: Barn */
    { RGB(255, 98, 92), RGB(60, 22, 24), {
        0x0060, 0x01F8, 0x07FE, 0x0FFF, 0x0FFF, 0x07FE, 0x079E, 0x079E, 0x079E, 0x07FE, 0x07FE, 0x0000
    }},
    /* ICON_BUS: School Bus */
    { RGB(255, 214, 52), RGB(56, 46, 16), {
        0x0000, 0x07FE, 0x0FFF, 0x0DB3, 0x0DB3, 0x0FFF, 0x0FFF, 0x0FFF, 0x079E, 0x030C, 0x0000, 0x0000
    }},
    /* ICON_SPIDER: Friendly Spider */
    { RGB(180, 145, 255), RGB(34, 26, 56), {
        0x0060, 0x0060, 0x0462, 0x09F9, 0x07FE, 0x0FFF, 0x07FE, 0x03FC, 0x0999, 0x0402, 0x0000, 0x0000
    }},
    /* ICON_MOON: Crescent Moon */
    { RGB(255, 232, 130), RGB(24, 30, 62), {
        0x00F0, 0x03E0, 0x0780, 0x0F00, 0x0F00, 0x0F00, 0x0F00, 0x0780, 0x03E0, 0x00F0, 0x0000, 0x0000
    }},
    /* ICON_SMILE: Happy Face */
    { RGB(255, 220, 64), RGB(54, 44, 18), {
        0x01F0, 0x07FC, 0x0FFE, 0x0CE6, 0x0CE6, 0x0FFE, 0x0FFE, 0x0B3A, 0x0C06, 0x07FC, 0x01F0, 0x0000
    }},
    /* ICON_CAKE: Birthday Cake */
    { RGB(255, 148, 210), RGB(62, 26, 48), {
        0x0248, 0x0248, 0x0248, 0x07FE, 0x0FFF, 0x0FFF, 0x0AAB, 0x0FFF, 0x0FFF, 0x0FFF, 0x0000, 0x0000
    }},
    /* ICON_HEART: Heart */
    { RGB(255, 110, 152), RGB(62, 24, 38), {
        0x0000, 0x071C, 0x0FBE, 0x0FFF, 0x0FFF, 0x0FFF, 0x07FE, 0x03FC, 0x01F8, 0x00F0, 0x0060, 0x0000
    }},
    /* ICON_KEYS: Black Keys */
    { RGB(130, 225, 255), RGB(24, 42, 60), {
        0x0FFF, 0x0FFF, 0x0DB7, 0x0DB7, 0x0DB7, 0x0DB7, 0x0FFF, 0x0EEE, 0x0EEE, 0x0EEE, 0x0FFF, 0x0000
    }},
    /* ICON_MIC: Recording Mic */
    { RGB(255, 102, 92), RGB(60, 24, 24), {
        0x01E0, 0x03F0, 0x03F0, 0x03F0, 0x03F0, 0x09F2, 0x07FC, 0x03F8, 0x00C0, 0x00C0, 0x03F0, 0x0000
    }},
};
