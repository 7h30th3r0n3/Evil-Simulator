#!/usr/bin/env python3
"""Rewrites the key tests of the build/fw copy so the simulator knows which keys each screen listens to (see shim/sim_keys.h).
Nothing changes in what the firmware does. The submodule is only read."""
import os, re, sys
MARK = '// key hints v3\n'
CH = r"'(?:\\.|[^'\\])'"

def block(s, i):
    """end index of the {...} that opens at i, skipping strings, characters and comments"""
    d = 0
    for m in re.compile(r'"(?:\\.|[^"\\\n])*"|' + CH + r'|//[^\n]*|/\*.*?\*/|[{}]', re.S).finditer(s, i):
        t = m.group()
        if t == '{': d += 1
        elif t == '}':
            d -= 1
            if not d: return m.end()
    return len(s)

def patch(s, name):
    # locals and struct members that hold a typed key
    s = re.sub(r'\bchar(\s+\w+\s*=\s*(?:ctx\.key|cx\.key|[\w.()]+(?:->|\.)nextChar\(\)|in ?\? ?in->nextChar\(\)))', r'SimKey\1', s)
    s = re.sub(r'\bchar(\s+(?:c|k|kk|key)\s*;\s*while\s*\(\(\w+\s*=\s*\w+->nextChar\(\)\)\))', r'SimKey\1', s)
    s = re.sub(r'\{ ?Nav nav; char ch; ?\}', '{ Nav nav; SimKey ch; }', s)
    s = re.sub(r'\bchar(\s+lastChar_)', r'SimKey\1', s)
    s = re.sub(r"\b((?:ctx\.key|c|k|kk|ch|k\.ch))\s*>=\s*(" + CH + r")\s*&&\s*\1\s*<=\s*(" + CH + r")", r'simRange(\1, \2, \3)', s)
    s = re.sub(r'((?:\(ctx\.key \| 0x20\)|nextChar\(\))\s*:\s*)0;', r'\1SimKey(0);', s)
    # switch on a direction or on the key: declare every case
    out, pos = '', 0
    for m in re.finditer(r'\bswitch\s*\((ctx\.nav|ctx\.key|n|nav|nv|k|c|k\.nav|k\.ch)\)\s*\{', s):
        body = s[m.end() - 1:block(s, m.end() - 1)]; navs = sorted(set(re.findall(r'\bcase\s+Nav::(\w+)', body)) - {'NONE'})
        chars = sorted(set(re.findall(r'\bcase\s+(' + CH + ')', body))) if m.group(1) in ('ctx.key', 'k.ch') else []
        calls = [f'simWantNav((uint8_t)Nav::{n})' for n in navs] + ([f"simWantAll({', '.join(chars)})"] if chars else [])
        if calls: out += s[pos:m.start(1)] + '(' + ', '.join(calls) + ', ' + m.group(1) + ')'; pos = m.end(1)
    s = out + s[pos:]
    # tests hidden behind "if (ctx.key) {...}" never run while idle: declare them up front
    out, pos = '', 0
    for m in re.finditer(r'\bif\s*\((ctx\.key)(?=\)\s*\{| && )', s):
        o = s.find('{', m.end())
        if o < 0 or '\n' in s[m.end():o]: continue
        body = s[o:block(s, o)]; chars = sorted(set(re.findall(r'ctx\.key\s*==\s*(' + CH + ')', body)))
        if chars: out += s[pos:m.start(1)] + f"(simWantAll({', '.join(chars)}), ctx.key)"; pos = m.end(1)
    return out + s[pos:]

def special(s, rel):
    def sub(a, b, n=1):
        nonlocal s
        if a not in s: sys.exit(f'key-hints: {rel}: not found: {a}')
        s = s.replace(a, b, n)
    if rel == 'src/core/input.h':
        sub('#include <cstdint>', '#include <cstdint>\n#include "sim_keys.h"'); sub('virtual char nextChar()', 'virtual SimKey nextChar()')
        sub('// A text entry request', '''inline bool operator==(Nav a, Nav b) { if ((uint8_t)b) simWantNav((uint8_t)b); return (uint8_t)a == (uint8_t)b; }
struct SimQuiet {}; inline bool operator!=(Nav a, SimQuiet) { return (uint8_t)a != 0; }   // the kernel's own loop
inline bool operator!=(Nav a, Nav b) { simWantNav((uint8_t)b ? (uint8_t)b : 7); return (uint8_t)a != (uint8_t)b; }

// A text entry request''')
    elif rel == 'src/core/module.h':
        sub('  char     key; ', '  SimKey   key; '); sub('bool     fn = false;', 'SimMod   fn{false, \'f\'};'); sub('bool     ctrl = false;', 'SimMod   ctrl{false, \'c\'};')
    elif rel == 'cardputer/board_cardputer.cpp':
        sub('char nextChar() override', 'SimKey nextChar() override'); sub('    M5Cardputer.update();\n    uint32_t now', '    M5Cardputer.update(); simKeyPoll(textMode_);\n    uint32_t now')
        i = s.index('class CardputerInput'); s = s[:i] + re.sub(r'\bn (==|!=) (heldNav_|Nav::\w+)', r'(uint8_t)n \1 (uint8_t)\2', s[i:])
    elif rel == 'src/core/kernel.cpp':
        s = s.replace('!= Nav::NONE', '!= SimQuiet{}')
        sub('  if (ch && s_menu) s_menu->handleChar(ch);', '  if (s_menu) s_menu->simKeys();\n  if (ch && s_menu) s_menu->handleChar(ch);')
    elif rel == 'src/core/ui.h':
        sub('  virtual void handleChar(char c) = 0;', '  virtual void simKeys() {}\n  virtual void handleChar(char c) = 0;')
        s = re.sub(r'(  void\s+handleChar\(char c\) override;)', r'''  void simKeys() override {
    for (Nav n : {Nav::UP, Nav::DOWN, Nav::LEFT, Nav::RIGHT, Nav::SELECT}) simWantNav((uint8_t)n);
    if (search_) { simWantNav((uint8_t)Nav::BACK); simWantText(); } else simWantAll('s', 'z');
  }
\1''', s)
    elif rel == 'src/core/catmenu.h':
        sub('  void handleChar(char c) override {', '''  void simKeys() override {
    simWantNav((uint8_t)Nav::UP); simWantNav((uint8_t)Nav::DOWN); simWantNav((uint8_t)Nav::SELECT);
    if (search_) { simWantNav((uint8_t)Nav::BACK); simWantText(); return; }
    simWantAll('s', 'z'); if (level_ == 0) simWantNav((uint8_t)Nav::RIGHT); else { simWantNav((uint8_t)Nav::LEFT); simWantNav((uint8_t)Nav::BACK); }
  }
  void handleChar(char c) override {''')
    return s

def main():
    for root, dst in (('firmware/src', 'build/fw/src'), ('firmware/boards/cardputer', 'build/fw/cardputer')):
        for d, _, fs in os.walk(root):
            for f in fs:
                if not f.endswith(('.h', '.cpp')): continue
                p = os.path.join(d, f); q = os.path.join(dst, os.path.relpath(p, root))
                if not os.path.exists(q): continue
                if '--force' not in sys.argv and open(q, encoding='utf-8').readline() == MARK: continue
                s = open(p, encoding='utf-8').read(); rel = os.path.relpath(q, 'build/fw'); t = special(patch(s, rel), rel)
                if t != s: open(q, 'w', encoding='utf-8').write(MARK + t)
main()
