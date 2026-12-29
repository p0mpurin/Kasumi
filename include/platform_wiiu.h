#pragma once

/* Wii U types behind platform.h. The coreinit headers stay out of shared
 * code: locks and events carry their own storage and are set up on first
 * use, so a static PlatLock needs no init call (as on the 3DS). */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;
typedef int64_t s64;

/* An OSMutex (44 bytes, always recursive), made the first time it is
 * locked. */
typedef struct {
    volatile int state;
    u32 work[11];
} PlatLock;
#define PLAT_LOCK_INIT { 0, { 0 } }
typedef PlatLock PlatRecursiveLock;
/* An OSEvent (36 bytes). */
typedef struct {
    u32 work[9];
} PlatEvent;
typedef struct PlatThreadImpl *PlatThread;

/* plat_ticks counts microseconds. */
#define PLAT_TICKS_PER_SEC 1000000
/* Priorities follow the 3DS's numbers (0x30 is the main thread). */
#define PLAT_PRIO_LOWEST 0x3F
#define PLAT_MODEL_FAMILY "wiiu"

/* Sticks are scaled to +-127 at the rim (some never quite reach it). */
#define PLAT_LSTICK_REACH 120
#define PLAT_RSTICK_REACH 120
/* The GamePad's touch screen, in the units screens.c lays out in (the
 * Vita's 960x544); the panel itself is 854x480. */
#define PLAT_TOUCH_WIDTH 960
#define PLAT_TOUCH_HEIGHT 544
/* 960 across 137 mm is 7 a millimetre, against the 3DS's 5.2. */
#define PLAT_TOUCH_SCALE 1.35f

/* The mixer's bookkeeping for a queued buffer. */
typedef struct {
    volatile u32 status;
    void *next;
    u32 position;
} PlatAudioVoice;
/* The GamePad's microphone records at 32 kHz. */
#define PLAT_MIC_RATE 32000.0f

/* What this console has, for the menus: no 3D slider, lid or HOME Menu
 * theme; one video mode with no GPU filter; lettered face buttons, and
 * every button a game needs (ZL / ZR and stick clicks). */
#define PLAT_HAS_3D_SLIDER 0
#define PLAT_HAS_LID 0
#define PLAT_HAS_HOME_THEME 0
#define PLAT_HAS_WIDE_MODE 0
#define PLAT_HAS_VIDEO_FILTER 0
#define PLAT_PS_BUTTONS 0
#define PLAT_HAS_EXTRA_BUTTONS 0
