#ifndef UI_COLORS_H
#define UI_COLORS_H

/* Shared UI color tokens (compile-time only) */
#define COLOR_BG_APP            0x000000
#define COLOR_ACCENT            0xF00F66   /* heart rate; QR close button */
#define COLOR_ACCENT_PRESSED    0xBD0C50   /* close button pressed */
#define COLOR_POWER             0x7A5AF8
#define COLOR_POWER_DARK        0x322566   /* power row disconnected */
#define COLOR_CADENCE           0x0E7FA3
#define COLOR_CADENCE_DARK      0x0A2933   /* cadence row disconnected */
#define COLOR_CADENCE_LIGHT     0x25ADD3   /* cadence icon in the screensaver */
#define COLOR_WHITE             0xFFFFFF
#define COLOR_FAN_UNCONFIGURED  0x303132
#define COLOR_MODAL_BG          0x000000
#define COLOR_MODAL_CARD        0x1E1E2A   /* also the dark control fields */
#define COLOR_CONTROL_PRESSED   0x2F2F42   /* plus / minus pressed */
#define COLOR_CONTROL_INACTIVE  0x56565F   /* plus / minus at HR hard limit */
#define COLOR_QR_AREA           0x1E2733
#define COLOR_GREEN             0x06BB60   /* fan on, badge connected */
#define COLOR_WARNING           0xFC9300   /* fan error, badge lost */
#define COLOR_BADGE_GREY        0x3D4F67
#define COLOR_BADGE_VRC_OFF     0x1E2733   /* "VRC Off", and "VRC Touch" / "VRC Karoo" without an app */
#define COLOR_BADGE_VRC_OFF_TEXT 0x7E7E7E  /* "VRC Off" text */
#define COLOR_BADGE_VRC_TOUCH   0x05B3F3   /* "VRC Touch" with an app, black text */
#define COLOR_BADGE_VRC_KAROO   0xAF06BB   /* "VRC Karoo" with an app, white text */
#define COLOR_DISCONNECTED      0x999999

#endif /* UI_COLORS_H */
