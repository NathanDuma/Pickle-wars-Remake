// pw_keys.c - key names for the redefine screen, indexed by scan code.
// The short names are the original game's own.
#include "pw_keys.h"

static const char *const k_names[PW_SC_COUNT] = {
    "",    "Esc", "1",   "2",   "3",   "4",   "5",   "6",     // 0x00
    "7",   "8",   "9",   "0",   "-",   "=",   "Bk",  "Tab",
    "Q",   "W",   "E",   "R",   "T",   "Y",   "U",   "I",     // 0x10
    "O",   "P",   "[",   "]",   "Cr",  "Ctl", "A",   "S",
    "D",   "F",   "G",   "H",   "J",   "K",   "L",   ";",     // 0x20
    "'",   "`",   "Lsh", "\\",  "Z",   "X",   "C",   "V",
    "B",   "N",   "M",   ",",   ".",   "/",   "Rsh", "*",     // 0x30
    "Alt", "Spc", "Cap", "F1",  "F2",  "F3",  "F4",  "F5",
    "F6",  "F7",  "F8",  "F9",  "F10", "Num", "Scl", "Hm",    // 0x40
    "Up",  "pUp", "-",   "Lft", "5",   "Rt",  "+",   "End",
    "Dn",  "pDn", "Ins", "Del", "",    "",    "",    "F11",   // 0x50
    "F12",
};

const char *pw_key_name(int scan)
{
    return (scan > 0 && scan < PW_SC_COUNT) ? k_names[scan] : "";
}
