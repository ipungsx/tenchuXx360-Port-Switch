#!/usr/bin/env python3
"""Rewrite unresolved guest branches into gotos when the target label exists.

Codegen gives up on a branch whose target it never registered as a block start,
even when the block itself was emitted (the merge of a split tail, a chunk, a
jump table). The label is in scope in those cases, so the branch is expressible
as a goto and the generated body stays correct.

    fix_unresolved_branches.py <generated-dir> [--dry-run]

Only touches a branch when `loc_<target>:` is inside the same function, so a
genuinely missing block is still reported by the compiler. Idempotent.
"""

import pathlib
import re
import sys

FATAL = re.compile(
    r'^(?P<indent>\s*)if \((?P<cond>[^)]*)\)\s*'
    r'REX_FATAL\("Unresolved branch from 0x(?P<from>[0-9A-Fa-f]+) to 0x(?P<to>[0-9A-Fa-f]+)"\);\s*$'
)
FUNC = re.compile(r"^DEFINE_REX_FUNC\((?P<name>\w+)\)")


def fix_file(path, dry_run):
    lines = path.read_text().splitlines(keepends=True)
    func_bounds = [(i, m.group("name")) for i, line in enumerate(lines) if (m := FUNC.match(line))]

    def function_at(index):
        current = None
        for start, name in func_bounds:
            if start <= index:
                current = (start, name)
            else:
                break
        return current

    labels_by_function = {}
    for i, line in enumerate(lines):
        stripped = line.strip()
        if stripped.startswith("loc_") and stripped.endswith(":"):
            owner = function_at(i)
            if owner:
                labels_by_function.setdefault(owner[1], set()).add(stripped[:-1])

    rewritten = 0
    for i, line in enumerate(lines):
        match = FATAL.match(line)
        if not match:
            continue
        owner = function_at(i)
        if not owner:
            continue
        target = "loc_" + match.group("to").upper()
        if target not in labels_by_function.get(owner[1], set()):
            continue
        lines[i] = f"{match.group('indent')}if ({match.group('cond')}) goto {target};\n"
        rewritten += 1

    if rewritten and not dry_run:
        path.write_text("".join(lines))
    return rewritten


def main(argv):
    if not argv:
        print(__doc__)
        return 1
    root = pathlib.Path(argv[0])
    dry_run = "--dry-run" in argv
    total = 0
    for path in sorted(root.rglob("*.cpp")):
        count = fix_file(path, dry_run)
        if count:
            print(f"{path.name}: {count} branch(es) -> goto")
            total += count
    print(f"{'would rewrite' if dry_run else 'rewrote'} {total} unresolved branch(es)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
