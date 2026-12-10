/*
 * pw_keys.h - PC scan codes and the key names of the keyboard redefine
 * screen (pointer table DS:35D6, strings DS:3BD3.. in PW1.EXE).
 */
#ifndef PW_KEYS_H
#define PW_KEYS_H

#define PW_SC_ESC    0x01
#define PW_SC_E      0x12
#define PW_SC_R      0x13
#define PW_SC_A      0x1E
#define PW_SC_L      0x26
#define PW_SC_LSHIFT 0x2A
#define PW_SC_C      0x2E
#define PW_SC_M      0x32
#define PW_SC_J      0x24
#define PW_SC_UP     0x48
#define PW_SC_LEFT   0x4B
#define PW_SC_RIGHT  0x4D
#define PW_SC_DOWN   0x50
#define PW_SC_MAX    0x59      /* the redefine screen takes scan codes below this */

/* name of a scan code for the redefine screen ("" if none) */
const char *pw_key_name(int scan);

#endif /* PW_KEYS_H */
