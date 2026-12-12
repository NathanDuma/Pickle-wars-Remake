// pw_lang.h - languages: English (the game's own text) and Romanian.
//
// Romanian is not in the original. Its text lives in assets/lang/ro and is
// packed into the pak as LANG/RO/...:
//   - Short texts (menus, messages, cinematic captions) go through pw_tr().
//     The English string is hashed (32-bit FNV-1a) and looked up in
//     LANG/RO/STRINGS, a file of "XXXXXXXX<tab>text" lines, so the repo holds
//     no English game text.
//   - Long texts (mail, help, About, Ordering) have whole Romanian files with
//     the same line layout as the originals; pw_lang_asset() finds them.
// Romanian letters are bytes 0x80..0x89 (see pw_font.h); build_pak.py
// converts the UTF-8 files.
#ifndef PW_LANG_H
#define PW_LANG_H

#include <stdbool.h>

// The language setting, as stored in CONFIG.PW1.
enum {
    PW_LANG_AUTO     = 0,          // an older setting; now means English
    PW_LANG_ENGLISH  = 1,
    PW_LANG_ROMANIAN = 2,
};

void pw_lang_init(void);           // loads the Romanian strings from the pak
void pw_lang_set(int setting);
int  pw_lang_setting(void);
bool pw_lang_romanian(void);       // is Romanian in use?

// The Romanian text for s when Romanian is in use and there is one; else s.
const char *pw_tr(const char *s);

// The asset index of the Romanian version of a text file ("PW1.MIS/PW1.15"
// -> "LANG/RO/PW1.15"), or -1 when English is in use or there is none.
int pw_lang_asset(const char *name);

#endif // PW_LANG_H
