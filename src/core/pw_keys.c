/*
 * pw_keys.c - key names for the keyboard redefine screen, by scan code
 * (PW1.EXE pointer table DS:35D6).
 */
#include "pw_keys.h"

static const char *const k_names[PW_SC_MAX] = {
    "", "Esc", "1", "2", "3", "4", "5", "6",
    "7", "8", "9", "0", "-", "=", "Bk", "Tab",
    "Q", "W", "E", "R", "T", "Y", "U", "I",
    "O", "P", "[", "]", "Cr", "Ctl", "A", "S",
    "D", "F", "G", "H", "J", "K", "L", ";",
    "'", "`", "Lsh", "\\", "Z", "X", "C", "V",
    "B", "N", "M", ",", ".", "/", "Rsh", "*",
    "Alt", "Spc", "Cap", "F1", "F2", "F3", "F4", "F5",
    "F6", "F7", "F8", "F9", "F10", "Num", "Scl", "Hm",
    "Up", "pUp", "-", "Lft", "5", "Rt", "+", "End",
    "Dn", "pDn", "Ins", "Del", "", "", "", "F11",
    "F12"
};

const char *pw_key_name(int scan)
{
    return (scan > 0 && scan < PW_SC_MAX) ? k_names[scan] : "";
}
