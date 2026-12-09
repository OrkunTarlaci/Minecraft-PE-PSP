"""Lists the English text the game draws, for translation files.

    python tools/extract_strings.py > strings.txt

Collects string literals from src/ that look like player-facing text (skips
paths, sound names, format-only strings and identifiers). Each line is the
text, a tab, and the files it comes from. Use it to see what a
data/lang/<code>.txt still misses: pass the lang file as an argument and only
the untranslated strings are listed.
"""
import glob
import os
import re
import sys

STR = re.compile(r'"((?:[^"\\]|\\.)*)"')
SKIP = re.compile(r'^(data/|random\.|mob\.|step\.|damage\.|dig\.|tile\.|liquid\.|ambient\.|fire\.|%[-0-9.]*[sdfux]$)')
IDENT = re.compile(r'[a-z_.0-9]+')
WORDS = re.compile(r'[A-Za-z]{2}')
SKIP_DIRS = ('/gpu/', '/platform/', '/nbt/', '/util/', '/levelgen/', '/storage/')


def collect():
    found = {}
    for f in glob.glob('src/**/*.cpp', recursive=True) + glob.glob('src/**/*.h', recursive=True):
        f = f.replace('\\', '/')
        if any(d in f for d in SKIP_DIRS):
            continue
        src = open(f, encoding='utf-8', errors='ignore').read()
        src = re.sub(r'//[^\n]*', '', src)
        src = re.sub(r'#include[^\n]*', '', src)
        src = re.sub(r'(printf|fprintf|sscanf|fopen|putInt|getInt|putShort|getShort|putFloat|getFloat|putString|getString|putLong|getLong|putByte|getByte|getCompound|getList|contains|soundPlay|playSound)\s*\([^;]*;', '', src)
        for m in STR.finditer(src):
            s = m.group(1)
            if len(s) < 2 or not WORDS.search(s) or SKIP.match(s) or IDENT.fullmatch(s):
                continue
            if '\\x' in s or s.endswith('.png') or s.endswith('.txt'):
                continue
            found.setdefault(s, set()).add(os.path.basename(f))
    return found


def main():
    have = set()
    if len(sys.argv) > 1:
        for line in open(sys.argv[1], encoding='utf-8-sig'):
            if '=' in line and not line.startswith(';'):
                have.add(line.split('=', 1)[0])
    for s, files in sorted(collect().items()):
        if s in have:
            continue
        print(f'{s}\t{",".join(sorted(files))}')


if __name__ == '__main__':
    main()
