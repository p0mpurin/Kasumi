#pragma once

#include <stdbool.h>

/* The app's life under the Wii U's system (source/wiiu/system.c), called by
 * ui.c, the first thing main() starts and the last it stops. */

/* Registers with the HOME Menu and mounts the SD card. */
bool system_wiiu_start(void);
/* Kasumi quit by itself: back to the Wii U Menu. Returns once the system
 * has taken the screen (at once if the player closed Kasumi there). */
void system_wiiu_leave(void);
void system_wiiu_stop(void);
