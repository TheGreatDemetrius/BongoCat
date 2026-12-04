#pragma once

// Timers.
#define IDT_TICK        1
#define IDT_PAW         2
#define IDT_BLINK_FRAME 3
#define IDT_SAVE        4
#define IDT_TRAY_RETRY  5
#define IDT_SESSION_RECHECK 6
#define IDT_FULLSCREEN_RECHECK 7

// Application icon.
#define IDI_APP         100

// Menu commands.
#define IDM_TOGGLE      200
#define IDM_AUTOSTART   201
#define IDM_EXIT        202

// Menu command range reserved for skins: IDM_SKIN_FIRST + skin index.
#define IDM_SKIN_FIRST  300
#define IDM_SKIN_LAST   399

// Frame bitmaps (RCDATA), 6 skins x 4 frames.
// The ID formula lives in src\core\Skins.h: 101 + skin * 4 + frame.
// Frame order: Rest, Left, Right, Blink.
#define IDR_FRAME_MARSHMALLOW_REST   101
#define IDR_FRAME_MARSHMALLOW_LEFT   102
#define IDR_FRAME_MARSHMALLOW_RIGHT  103
#define IDR_FRAME_MARSHMALLOW_BLINK  104

#define IDR_FRAME_MOCHI_REST         105
#define IDR_FRAME_MOCHI_LEFT         106
#define IDR_FRAME_MOCHI_RIGHT        107
#define IDR_FRAME_MOCHI_BLINK        108

#define IDR_FRAME_TOFFEE_REST        109
#define IDR_FRAME_TOFFEE_LEFT        110
#define IDR_FRAME_TOFFEE_RIGHT       111
#define IDR_FRAME_TOFFEE_BLINK       112

#define IDR_FRAME_HONEY_REST         113
#define IDR_FRAME_HONEY_LEFT         114
#define IDR_FRAME_HONEY_RIGHT        115
#define IDR_FRAME_HONEY_BLINK        116

#define IDR_FRAME_LATTE_REST         117
#define IDR_FRAME_LATTE_LEFT         118
#define IDR_FRAME_LATTE_RIGHT        119
#define IDR_FRAME_LATTE_BLINK        120

#define IDR_FRAME_TREACLE_REST       121
#define IDR_FRAME_TREACLE_LEFT       122
#define IDR_FRAME_TREACLE_RIGHT      123
#define IDR_FRAME_TREACLE_BLINK      124

// Localized strings.
#define IDS_HIDE        1001
#define IDS_SHOW        1002
#define IDS_COUNTER     1003
#define IDS_SKINS       1004
#define IDS_AUTOSTART   1005
#define IDS_EXIT        1006
#define IDS_FIRST_RUN   1007
#define IDS_NEW_SKIN    1008
#define IDS_FULLSCREEN  1009
