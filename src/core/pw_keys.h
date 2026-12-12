// pw_keys.h - PC keyboard scan codes, and key names for the redefine screen.
//
// The original game reads the keyboard by scan code (the number the keyboard
// sends for each physical key), so the cheats and the redefine screen do too.
// Each platform turns its own key events into these codes.
#ifndef PW_KEYS_H
#define PW_KEYS_H

enum {
    PW_SC_ESC    = 0x01,
    PW_SC_E      = 0x12,
    PW_SC_R      = 0x13,
    PW_SC_J      = 0x24,
    PW_SC_L      = 0x26,
    PW_SC_LSHIFT = 0x2A,
    PW_SC_A      = 0x1E,
    PW_SC_C      = 0x2E,
    PW_SC_M      = 0x32,
    PW_SC_UP     = 0x48,
    PW_SC_LEFT   = 0x4B,
    PW_SC_RIGHT  = 0x4D,
    PW_SC_DOWN   = 0x50,
    PW_SC_COUNT  = 0x59,       // the redefine screen offers keys below this (up to F12)
};

// The name the redefine screen shows for a scan code ("" if it has none).
const char *pw_key_name(int scan);

#endif // PW_KEYS_H
