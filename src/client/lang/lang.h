#ifndef MCPSP_CLIENT_LANG_H
#define MCPSP_CLIENT_LANG_H

// Languages. The game is written in English; every other language is a
// file data/lang/<code>.txt of "English text=translation" lines (UTF-8).
// Text is translated where it is drawn (gpu/font.cpp), so call sites keep
// passing English. A '#' in a line stands for a number, so "Level #" also
// translates "Level 12". The translation is turned into the font's 8-bit
// code page (CP437 plus g/s with breve/cedilla, dotless/dotted i and
// Cyrillic letters drawn into unused slots 182-228).
enum { LANG_EN = 0, LANG_TR = 1, LANG_DE = 2, LANG_RU = 3, LANG_COUNT };

int         langCurrent();
void        langSet(int lang);        // loads the file and saves the choice
int         langCount();
const char* langName(int lang);       // in its own language, font encoded
void        langInit();               // reads the saved choice

// The text to draw for English source text (the same pointer when there is
// no translation). The result lives until a few more calls.
const char* langTr(const char* en);

#endif
