#pragma once

#include <stdbool.h>

#include "app_paths.h"
#include "gfn_input.h"
#include "stream_profile.h"

#define SETTINGS_PATH APP_DATA_DIR "/settings.json"

typedef enum {
    DEADZONE_SMALL,
    DEADZONE_MEDIUM,
    DEADZONE_LARGE,
    DEADZONE_COUNT
} DeadzoneLevel;

enum { LID_PAUSE, LID_SLEEP, LID_KEEP_PLAYING, LID_MODE_COUNT };
enum { LOWER_PANEL_STATS, LOWER_PANEL_MAG2, LOWER_PANEL_MAG3, LOWER_PANEL_COUNT };
/* Where the extra buttons go (Settings > Controls on the Vita). */
enum { EXTRA_BUTTONS_REAR, EXTRA_BUTTONS_FRONT, EXTRA_BUTTONS_OFF, EXTRA_BUTTONS_COUNT };
/* Automatic diagnostic reports: not asked yet, yes, or no. */
enum { SHARE_ASK, SHARE_YES, SHARE_NO };
/* Bumped when what is shared changes, so everyone is asked again:
 * 2 = problem reports + session performance stats (beta.16). */
#define SHARE_CONSENT_VERSION 2

typedef struct {
    GfnButtonLayout button_layout;
    /* Show Xbox names (A, LB, RT, Menu) instead of PlayStation ones. */
    bool xbox_names;
    /* Settings > Controls > Button mapping: every game's map, unless a
     * game has its own (games.json) or its own layout. */
    bool has_map;
    GfnButtonMap map;
    DeadzoneLevel deadzone;
    bool swap_shoulders;
    /* Start Genshin Impact sessions in pointer mode for its PC login screen. */
    bool auto_pointer;
    bool show_stats;
    /* Experimental: gamepad state on an unordered, partially reliable
     * channel. Lower latency on lossy Wi-Fi, but unverified with NVIDIA's
     * WebRTC streamer, so it is off by default. */
    bool fast_input;
    /* Picture, applied at the next launch. */
    bool wide_video;
    StreamBitrateMode bitrate_mode;
    /* Test: 60 frames a second (the LCD's own rate) instead of 30. */
    bool fps60;
    /* NVIDIA encoder options, applied at the next launch. */
    bool sharpen;
    /* Kasumi's own picture filter on the GPU (Wide mode, live):
     * sharpening 0 = off ... 3 = strong, colour 0 = natural ... 2 = vivid+. */
    unsigned video_sharpen;
    unsigned video_color;
    /* The lower screen's middle panel in games (Wide): LOWER_PANEL_*. The
     * magnifier shows part of the picture larger (issue #11: minimaps). */
    unsigned lower_panel;
    GfnGyroMode gyro_mode;
    unsigned gyro_speed;
    /* C-Stick speed and inversion (GfnInputConfig). */
    unsigned camera_speed;
    unsigned camera_invert;
    /* Turn the camera on the lower screen: 0 off, 1 trackpad, 2 stick. On,
     * a C-STICK button by PS swaps the stats for the pad; whether the pad was
     * showing is kept for the next game. */
    unsigned touch_camera;
    bool touch_camera_shown;
    /* How far the touch C-stick pushes for full speed: 0 small, 1 medium,
     * 2 large. */
    unsigned touch_stick_size;
    /* Where the buttons a console lacks go (the Vita's L2 / R2 / L3 / R3):
     * EXTRA_BUTTONS_REAR, _FRONT or _OFF. */
    unsigned extra_buttons;
    /* The 3D slider in games (player suggestion): GFN_SLIDER_*, or a button
     * held while it is up (gfn_slider_choice_output). */
    unsigned slider;
    /* Appearance and audio. */
    unsigned theme;
    /* The language the screens use (Lang, i18n.h). */
    unsigned language;
    /* The Japanese line under button names and the small Japanese headings
     * (ui_set_kanji_labels). Off by default since 1.3; saved as "japanese_labels"
     * so the old always-saved "kanji_labels": true does not carry over. */
    bool kanji_labels;
    /* Stream volume in steps of 20 %: 0 = mute ... 5 = 100 %. */
    unsigned volume;
    bool mute_in_menus;
    /* Menu music (MenuMusicMode) and Tsumugi's voice lines. */
    unsigned music_mode;
    bool voice_cues;
    /* Menu sound effects (sfx.h). */
    bool sound_effects;
    /* Voice chat: the 3DS microphone in games (a MIC button mutes it). */
    bool mic;
    /* The one-time Discord invite card was shown (beta.35). */
    bool discord_seen;
    /* The one-time Steam Link note "on the PC desktop the left stick scrolls"
     * was shown (1.2: Steam Input's desktop layout applies there). */
    bool steam_desktop_tip_seen;
    /* Closing the lid mid-game (LID_*): pause with the connection kept,
     * sleep and reconnect on opening, or keep playing with the screens off. */
    unsigned lid_mode;
    /* Weak Wi-Fi or a phone hotspot: lower bitrate, bigger buffers. */
    bool net_weak;
    /* GeForce NOW server: "" auto (lowest ping), "nvidia", or a region name. */
    char server[40];
    /* GeForce NOW provider for the next sign-in: "" = NVIDIA's pick for this
     * country, or a provider code (provider.h). */
    char provider[12];
    /* Cloud service the library and launches use: false GeForce NOW, true
     * Xbox Cloud Gaming (xcloud.h). Each keeps its own login. */
    bool xbox_service;
    /* Steam Link (steam_link.h): stream from the player's own PC instead.
     * Wins over xbox_service, which older versions read alone. */
    bool steam_service;
    /* Send a report automatically when something goes wrong (SHARE_*). */
    unsigned share_reports;
    /* Anonymous performance summary after each session. */
    bool share_stats;
    /* The SHARE_CONSENT_VERSION last answered (0 = never asked). */
    unsigned share_consent;
    /* Random, made on this console: tells reports from one console apart.
     * Not linked to the NVIDIA account. */
    char install_id[20];
    /* The release whose What's new cards were seen ("1.2"): NEWS_RELEASE. */
    char news_seen[16];
    /* The first-run guide was finished or skipped, and which GUIDE_VERSION. */
    bool guide_done;
    unsigned guide_version;
    /* A service was picked on the hub at least once; until then Kasumi opens
     * on it instead of asking for an NVIDIA sign-in. */
    bool hub_done;
    /* Look for updates once or twice a day; include pre-releases (beta). */
    bool auto_update;
    bool update_beta;
} AppSettings;

void settings_defaults(AppSettings *settings);
bool settings_load(AppSettings *settings);
bool settings_save(const AppSettings *settings);
/* Save on a background thread, so leaving a menu never waits for the SD
 * card; nothing is written when nothing changed since the last save. */
void settings_save_async(const AppSettings *settings);
/* True once after a background save failed (the writer logs failures). */
bool settings_save_failed(void);
/* Finish any background save (before exiting). */
void settings_flush(void);
/* Push controller-related settings into the input encoder. */
void settings_apply_input(const AppSettings *settings);
/* Push the picture settings into the stream profile. */
void settings_apply_picture(const AppSettings *settings);
unsigned settings_deadzone_percent(DeadzoneLevel level);
/* How much of the picture's width the magnifier shows, as 1 / zoom. */
float settings_lower_panel_zoom(unsigned lower_panel);
