/* Offline name keys shared by alphabetical sorting and phonetic search.
   The tables live only in pinyin.c, so every user shares one copy. */
#ifndef SC_PINYIN_H
#define SC_PINYIN_H
#define SC_PINYIN_CAP (SC_NAME_CAP*6)
typedef struct {
    wchar_t name[SC_NAME_CAP],full[SC_PINYIN_CAP],initials[SC_NAME_CAP];
} SC_PinyinKey;
/* full: pinyin syllables for Han characters, other characters unchanged.
   initials: first letter of each syllable, other characters unchanged. */
void SC_PinyinBuild(SC_PinyinKey *key,const wchar_t *name);
#endif
