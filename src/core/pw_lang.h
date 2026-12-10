/*
 * pw_lang.h - languages (not in the original): English (the game's own text)
 * and Romanian (lang/ro in the repo, packed into the pak as LANG/RO/...).
 *
 * Short texts (menus, messages, cinematic captions) go through pw_tr(): the
 * English string is hashed (FNV-1a, 32 bit) and looked up in LANG/RO/STRINGS
 * ("XXXXXXXX<tab>text" per line), so the repo holds no English game text.
 * Long texts (mail, help, About, Ordering) have whole Romanian files with
 * the same line layout: pw_lang_asset() finds them.
 *
 * Romanian letters are bytes 0x80..0x89 (ă â î ș ț Ă Â Î Ș Ț); build_pak.py
 * converts the UTF-8 files and pw_font draws them (see pw_font.h).
 */
#ifndef PW_LANG_H
#define PW_LANG_H

#include "pw_types.h"

#define PW_LANG_AUTO     0      /* Romanian in the festive season, else English */
#define PW_LANG_ENGLISH  1
#define PW_LANG_ROMANIAN 2

void        pw_lang_init(void);             /* loads the catalog from the pak */
void        pw_lang_set(int setting);       /* PW_LANG_* */
int         pw_lang_setting(void);
pw_bool     pw_lang_romanian(void);         /* the language in use */

/* The Romanian text of s, or s itself. */
const char *pw_tr(const char *s);

/* Asset index of the Romanian version of a text file ("PW1.MIS/PW1.15" ->
 * "LANG/RO/PW1.15"), or -1 when English is in use or there is none. */
int         pw_lang_asset(const char *name);

#endif /* PW_LANG_H */
