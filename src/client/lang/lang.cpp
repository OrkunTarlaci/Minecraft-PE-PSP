#include "client/lang/lang.h"
#include "platform/path.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

struct LangInfo { const char* code; const char* name; };
// names are font encoded: "T\x81rk\x87" + "e" = Türkçe
const LangInfo kLangs[LANG_COUNT] = {
    { "en", "English" },
    { "tr", "T\x81rk\x87" "e" },
    { "de", "Deutsch" },
    { "ru", "Pycc\xd3" "\xd1" "\xd2" },
};

int s_lang = LANG_EN;

// open hash of English -> translation, both stored in one pool
const int TABLE = 4096;               // power of two, > 2x the line count
struct Slot { const char* key; const char* val; };
Slot  s_table[TABLE];
char* s_pool = 0;
bool  s_any = false;

unsigned int hashStr(const char* s) {
    unsigned int h = 2166136261u;
    while (*s) { h ^= (unsigned char)*s++; h *= 16777619u; }
    return h;
}

// UTF-8 to the font's code page, in place (never grows).
void encode(char* s) {
    unsigned char* in = (unsigned char*)s;
    unsigned char* out = in;
    while (*in) {
        unsigned int c = *in;
        int n = 0;
        if (c < 0x80) n = 0;
        else if ((c & 0xE0) == 0xC0 && in[1]) { c = ((c & 0x1F) << 6) | (in[1] & 0x3F); n = 1; }
        else if ((c & 0xF0) == 0xE0 && in[1] && in[2]) { c = ((c & 0x0F) << 12) | ((in[1] & 0x3F) << 6) | (in[2] & 0x3F); n = 2; }
        else { in++; continue; }
        in += n + 1;
        unsigned char o;
        switch (c) {
            case 0xC7: o = 128; break; case 0xFC: o = 129; break; case 0xE9: o = 130; break;
            case 0xE2: o = 131; break; case 0xE4: o = 132; break; case 0xE0: o = 133; break;
            case 0xE5: o = 134; break; case 0xE7: o = 135; break; case 0xEA: o = 136; break;
            case 0xEB: o = 137; break; case 0xE8: o = 138; break; case 0xEF: o = 139; break;
            case 0xEE: o = 140; break; case 0xEC: o = 141; break; case 0xC4: o = 142; break;
            case 0xC5: o = 143; break; case 0xC9: o = 144; break; case 0xF4: o = 147; break;
            case 0xF6: o = 148; break; case 0xF2: o = 149; break; case 0xFB: o = 150; break;
            case 0xF9: o = 151; break; case 0xD6: o = 153; break; case 0xDC: o = 154; break;
            case 0xE1: o = 160; break; case 0xED: o = 161; break; case 0xF3: o = 162; break;
            case 0xFA: o = 163; break; case 0xF1: o = 164; break; case 0xD1: o = 165; break;
            case 0xDF: o = 225; break;
            case 0x11F: o = 176; break; case 0x11E: o = 177; break;   // g breve
            case 0x15F: o = 178; break; case 0x15E: o = 179; break;   // s cedilla
            case 0x131: o = 180; break; case 0x130: o = 181; break;   // dotless i, dotted I
            // Cyrillic: look-alikes reuse Latin, the rest live in free slots
            case 0x410: o = 'A'; break;
            case 0x412: o = 'B'; break;
            case 0x415: o = 'E'; break;
            case 0x401: o = 'E'; break;
            case 0x41A: o = 'K'; break;
            case 0x41C: o = 'M'; break;
            case 0x41D: o = 'H'; break;
            case 0x41E: o = 'O'; break;
            case 0x420: o = 'P'; break;
            case 0x421: o = 'C'; break;
            case 0x422: o = 'T'; break;
            case 0x425: o = 'X'; break;
            case 0x430: o = 'a'; break;
            case 0x435: o = 'e'; break;
            case 0x43E: o = 'o'; break;
            case 0x440: o = 'p'; break;
            case 0x441: o = 'c'; break;
            case 0x443: o = 'y'; break;
            case 0x445: o = 'x'; break;
            case 0x451: o = 137; break;   // yo
            case 0x411: o = 182; break;
            case 0x413: o = 183; break;
            case 0x414: o = 184; break;
            case 0x416: o = 185; break;
            case 0x417: o = 186; break;
            case 0x418: o = 187; break;
            case 0x419: o = 188; break;
            case 0x41B: o = 189; break;
            case 0x41F: o = 190; break;
            case 0x423: o = 191; break;
            case 0x424: o = 192; break;
            case 0x426: o = 193; break;
            case 0x427: o = 194; break;
            case 0x428: o = 195; break;
            case 0x429: o = 196; break;
            case 0x42A: o = 197; break;
            case 0x42B: o = 198; break;
            case 0x42C: o = 199; break;
            case 0x42D: o = 200; break;
            case 0x42E: o = 201; break;
            case 0x42F: o = 202; break;
            case 0x431: o = 203; break;
            case 0x432: o = 204; break;
            case 0x433: o = 205; break;
            case 0x434: o = 206; break;
            case 0x436: o = 207; break;
            case 0x437: o = 208; break;
            case 0x438: o = 209; break;
            case 0x439: o = 210; break;
            case 0x43A: o = 211; break;
            case 0x43B: o = 212; break;
            case 0x43C: o = 213; break;
            case 0x43D: o = 214; break;
            case 0x43F: o = 215; break;
            case 0x442: o = 216; break;
            case 0x444: o = 217; break;
            case 0x446: o = 218; break;
            case 0x447: o = 219; break;
            case 0x448: o = 220; break;
            case 0x449: o = 221; break;
            case 0x44A: o = 222; break;
            case 0x44B: o = 223; break;
            case 0x44C: o = 224; break;
            case 0x44D: o = 226; break;
            case 0x44E: o = 227; break;
            case 0x44F: o = 228; break;
            case 0x2014: case 0x2013: o = '-'; break;
            default: o = c < 0x80 ? (unsigned char)c : '?'; break;
        }
        *out++ = o;
    }
    *out = 0;
}

void clearTable() {
    memset(s_table, 0, sizeof(s_table));
    free(s_pool); s_pool = 0;
    s_any = false;
}

void put(const char* key, const char* val) {
    unsigned int i = hashStr(key) & (TABLE - 1);
    for (int n = 0; n < TABLE; n++, i = (i + 1) & (TABLE - 1)) {
        if (!s_table[i].key) { s_table[i].key = key; s_table[i].val = val; s_any = true; return; }
        if (strcmp(s_table[i].key, key) == 0) { s_table[i].val = val; return; }
    }
}

const char* find(const char* key) {
    unsigned int i = hashStr(key) & (TABLE - 1);
    for (int n = 0; n < TABLE; n++, i = (i + 1) & (TABLE - 1)) {
        if (!s_table[i].key) return 0;
        if (strcmp(s_table[i].key, key) == 0) return s_table[i].val;
    }
    return 0;
}

void loadFile(int lang) {
    clearTable();
    if (lang <= LANG_EN || lang >= LANG_COUNT) return;
    char rel[64];
    snprintf(rel, sizeof(rel), "data/lang/%s.txt", kLangs[lang].code);
    FILE* f = fopen(assetPath(rel), "rb");
    if (!f) f = fopen(rel, "rb");
    if (!f) return;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    s_pool = (char*)malloc(n + 1);
    if (!s_pool) { fclose(f); return; }
    n = (long)fread(s_pool, 1, n, f);
    fclose(f);
    s_pool[n] = 0;
    char* p = s_pool;
    if ((unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF) p += 3;
    while (*p) {
        char* line = p;
        char* end = line + strcspn(line, "\r\n");
        p = *end ? end + 1 : end;
        if (*end) { *end = 0; while (*p == '\r' || *p == '\n') p++; }
        if (!line[0] || line[0] == ';') continue;
        // "key=value"; a key may itself hold '=' as "\=" (rare): keep simple,
        // split at the last " = "-free '=' that is followed by text
        char* eq = strchr(line, '=');
        if (!eq || eq == line) continue;
        *eq = 0;
        char* val = eq + 1;
        encode(val);
        put(line, val);
    }
}

const char* settingsFile() { return savePath("language.txt"); }

}

int langCurrent() { return s_lang; }
int langCount() { return LANG_COUNT; }
const char* langName(int lang) { return (lang >= 0 && lang < LANG_COUNT) ? kLangs[lang].name : ""; }

void langSet(int lang) {
    if (lang < 0 || lang >= LANG_COUNT) lang = LANG_EN;
    s_lang = lang;
    loadFile(lang);
    if (FILE* f = fopen(settingsFile(), "w")) { fprintf(f, "%s\n", kLangs[lang].code); fclose(f); }
}

void langInit() {
    int lang = LANG_EN;
    if (FILE* f = fopen(settingsFile(), "r")) {
        char code[16] = "";
        if (fgets(code, sizeof(code), f)) {
            code[strcspn(code, "\r\n ")] = 0;
            for (int i = 0; i < LANG_COUNT; i++) if (strcmp(code, kLangs[i].code) == 0) lang = i;
        }
        fclose(f);
    }
    s_lang = lang;
    loadFile(lang);
}

const char* langTr(const char* en) {
    if (!s_any || !en || !*en) return en;
    if (const char* t = find(en)) return t;
    // numbers: "Level 12" looks up "Level #" and the 12 goes back in
    char key[160];
    long nums[8]; int nn = 0;
    const char* s = en;
    size_t k = 0;
    bool hadDigit = false;
    while (*s && k < sizeof(key) - 2) {
        if (*s >= '0' && *s <= '9') {
            hadDigit = true;
            long v = 0;
            while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0');
            if (nn < 8) nums[nn++] = v;
            key[k++] = '#';
        } else key[k++] = *s++;
    }
    if (*s || !hadDigit) return en;
    key[k] = 0;
    const char* t = find(key);
    if (!t) return en;
    static char ring[8][192];
    static int ri = 0;
    char* out = ring[ri = (ri + 1) & 7];
    size_t o = 0; int ni = 0;
    for (const char* q = t; *q && o < sizeof(ring[0]) - 12; q++) {
        if (*q == '#' && ni < nn) o += snprintf(out + o, sizeof(ring[0]) - o, "%ld", nums[ni++]);
        else out[o++] = *q;
    }
    out[o] = 0;
    return out;
}
