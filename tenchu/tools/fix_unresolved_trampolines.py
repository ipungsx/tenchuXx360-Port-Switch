#!/usr/bin/env python3
"""Resolve remaining REX_FATAL("Unresolved call/branch ...") sites in a
ReXGlue generated tree by adding `uint32_t entry` switch trampolines
(`__rex_enter_<H>`) to each host function owning a target address.

Usage:
  fix_unresolved_trampolines.py <generated-dir> [extra.cpp ...]
"""
import glob
import os
import re
import sys
from collections import defaultdict

if len(sys.argv) < 2:
    sys.exit("usage: fix_unresolved_trampolines.py <generated-dir> [extra.cpp ...]")

gen_dir = sys.argv[1]
extra_files = sys.argv[2:]

FUNC_RE = re.compile(r'^DEFINE_REX_FUNC\((sub_([0-9A-F]{8}))\) \{')
LABEL_RE = re.compile(r'^(loc_([0-9A-F]{8})):')
FATAL_CALL_RE = re.compile(r'^(\s*)REX_FATAL\("Unresolved call from 0x([0-9A-F]+) to 0x([0-9A-F]+)"\);\s*$')
FATAL_BRANCH_RE = re.compile(r'^(\s*)(if \([^\n]+\)) REX_FATAL\("Unresolved branch from 0x([0-9A-F]+) to 0x([0-9A-F]+)"\);\s*$')
LOCAL_DECLS = {
    'REX_FUNC_PROLOGUE();',
    'PPCRegister temp{};',
    'PPCVRegister vTemp{};',
    'uint32_t ea{};',
}

gen_files = sorted(glob.glob(os.path.join(gen_dir, 'tenchu_recomp.*.cpp')))
all_files = gen_files + [p for p in extra_files if os.path.exists(p)]
lines_of = {p: open(p, encoding='utf-8', errors='replace').read().splitlines() for p in all_files}

sites = []
for path in all_files:
    for idx, line in enumerate(lines_of[path]):
        fc = FATAL_CALL_RE.match(line)
        if fc:
            sites.append((path, idx, 'call', fc.group(2), fc.group(3)))
            continue
        fb = FATAL_BRANCH_RE.match(line)
        if fb:
            sites.append((path, idx, 'branch', fb.group(3), fb.group(4)))

if not sites:
    print("fix_unresolved_trampolines: 0 unresolved sites")
    sys.exit(0)

needed_dsts = sorted({s[4] for s in sites})
funcs = {}
dst_owner = {}

for path in gen_files:
    lines = lines_of[path]
    i = 0
    while i < len(lines):
        m = FUNC_RE.match(lines[i])
        if m:
            hfn = m.group(1)
            j = i + 1
            while j < len(lines) and lines[j] != '}':
                j += 1
            funcs[hfn] = (path, i, j)
            for k in range(i + 1, j):
                lm = LABEL_RE.match(lines[k])
                if lm and '_in_' not in lines[k] and '_entry' not in lines[k]:
                    d = lm.group(2)
                    if d in needed_dsts and d not in dst_owner:
                        dst_owner[d] = (hfn, path, None)
            i = j
        i += 1

missing_dsts = {d for d in needed_dsts if d not in dst_owner}
if missing_dsts:
    for hfn, (path, start, end) in funcs.items():
        lines = lines_of[path]
        cur_addr = int(hfn[4:], 16)
        brace_depth = 1
        for k in range(start + 1, end):
            line = lines[k]
            lm = LABEL_RE.match(line)
            if lm:
                cur_addr = int(lm.group(2), 16) if ('_in_' not in line and '_entry' not in line) else None
                continue
            if cur_addr is not None and brace_depth == 1:
                if line.startswith('\t// ') and not line.startswith('\t// ERROR:') and not line.startswith('\t// FATAL:'):
                    d_hex = f'{cur_addr:08X}'
                    if d_hex in missing_dsts and d_hex not in dst_owner:
                        dst_owner[d_hex] = (hfn, path, k)
                    cur_addr += 4
            brace_depth += line.count('{') - line.count('}')

externs_needed = defaultdict(set)
modified_files = set()
patched = 0

for path, idx, kind, _, dst_hex in sites:
    if dst_hex not in dst_owner:
        continue
    hfn, _, _ = dst_owner[dst_hex]
    lines = lines_of[path]
    line = lines[idx]
    if kind == 'call':
        fc = FATAL_CALL_RE.match(line)
        indent = fc.group(1)
        nxt = idx + 1
        has_ret = (nxt < len(lines) and lines[nxt].strip() == 'return;')
        lines[idx] = (
            f'{indent}__rex_enter_{hfn}(ctx, base, 0x{dst_hex});'
            if has_ret
            else f'{indent}{{ __rex_enter_{hfn}(ctx, base, 0x{dst_hex}); return; }}'
        )
    else:
        fb = FATAL_BRANCH_RE.match(line)
        lines[idx] = f'{fb.group(1)}{fb.group(2)} {{ __rex_enter_{hfn}(ctx, base, 0x{dst_hex}); return; }}'
    externs_needed[path].add(hfn)
    modified_files.add(path)
    patched += 1

host_targets = defaultdict(list)
for dst_hex, (hfn, _, ins_line) in dst_owner.items():
    host_targets[hfn].append((dst_hex, ins_line))

hosts_by_file = defaultdict(list)
for hfn, tlist in host_targets.items():
    path, start, end = funcs[hfn]
    hosts_by_file[path].append((start, end, hfn, sorted(tlist)))

for path, hlist in hosts_by_file.items():
    lines = lines_of[path]
    for start, end, hfn, tlist in sorted(hlist, reverse=True):
        body = list(lines[start + 1 : end])
        inserts = sorted([(ins - (start + 1), dst) for dst, ins in tlist if ins is not None], reverse=True)
        for rel_idx, dst in inserts:
            body.insert(rel_idx, f'loc_{dst}:')
        decl_end = 0
        while decl_end < len(body) and body[decl_end].strip() in LOCAL_DECLS:
            decl_end += 1
        switch_lines = ['\tswitch (entry) {', '\t\tcase 0: break;']
        switch_lines += [f'\t\tcase 0x{dst}: goto loc_{dst};' for dst, _ in tlist]
        switch_lines.append('\t}')
        body[decl_end:decl_end] = switch_lines
        lines[start : end + 1] = [
            f'void __rex_enter_{hfn}(PPCContext& ctx, uint8_t* base, uint32_t entry) {{',
            *body,
            '}',
            f'DEFINE_REX_FUNC({hfn}) {{',
            f'\t__rex_enter_{hfn}(ctx, base, 0);',
            '}',
        ]
        modified_files.add(path)

for path in sorted(modified_files):
    lines = lines_of[path]
    need = sorted(externs_needed.get(path, set()))
    if need:
        existing = '\n'.join(lines[:120])
        to_add = [
            f'extern void __rex_enter_{h}(PPCContext& ctx, uint8_t* base, uint32_t entry);'
            for h in need
            if f'__rex_enter_{h}(' not in existing
        ]
        if to_add:
            at = 0
            for idx, line in enumerate(lines[:100]):
                if line.startswith('#include') or line.startswith('DECLARE_REX_FUNC(') or line.startswith('extern void __rex_enter_'):
                    at = idx + 1
            lines[at:at] = to_add
    open(path, 'w', encoding='utf-8').write('\n'.join(lines) + '\n')

print(f"fix_unresolved_trampolines: patched {patched}/{len(sites)} sites across {len(host_targets)} host functions")
