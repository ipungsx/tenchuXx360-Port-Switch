#!/usr/bin/env python3
"""Compare a shaders_dump folder against the containers a library was built from.

    python3 tenchu/tools/check_shader_coverage.py shaders_dump tenchu/out/sw/shaders_containers

The library is keyed by the container, so comparing containers is comparing what the game asks for against what
was translated. `shaders_dump` is what the console wrote (see tenchu/src/tz_shader_dump.cpp); anything it lists
that the library folder does not is a shader the game used and the library cannot serve. That is the only way to
know for certain: the disc and the XEX can be read exhaustively, but which of those the game actually loads is
only known by running it.

Exit code 0 when nothing is missing.
"""
import argparse
import hashlib
import os
import sys

MAGICS = (0x102A0E00, 0x102A1100)
TZMD = b"TZMD"


def container_hash(path):
    """The hash the library is keyed by: the whole container, or None if the file is not one."""
    with open(path, "rb") as f:
        data = f.read()
    if data[:4] == TZMD:
        return None, "tzmd"
    if len(data) < 24:
        return None, "short"
    signature = int.from_bytes(data[:4], "big")
    if (signature & ~1) not in MAGICS:
        return None, "not-a-container"
    virtual = int.from_bytes(data[4:8], "big")
    physical = int.from_bytes(data[8:12], "big")
    if virtual + physical != len(data):
        return None, "size-mismatch"
    return hashlib.blake2b(data, digest_size=16).hexdigest(), "vs" if signature & 1 else "ps"


def scan(folder):
    found, skipped = {}, {}
    for name in sorted(os.listdir(folder)):
        path = os.path.join(folder, name)
        if not os.path.isfile(path):
            continue
        digest, kind = container_hash(path)
        if digest is None:
            skipped.setdefault(kind, []).append(name)
            continue
        found[digest] = name
    return found, skipped


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("dump", help="folder the console wrote (shaders_dump)")
    ap.add_argument("library", help="folder of containers the library was built from")
    a = ap.parse_args()

    dump, dump_skipped = scan(a.dump)
    library, _ = scan(a.library)

    missing = {d: n for d, n in dump.items() if d not in library}
    extra = {d: n for d, n in library.items() if d not in dump}

    print(f"dump: {len(dump)} containers, {sum(len(v) for v in dump_skipped.values())} files skipped")
    for kind, names in sorted(dump_skipped.items()):
        print(f"  skipped ({kind}): {len(names)}, e.g. {names[0]}")
    print(f"library: {len(library)} containers")
    print(f"missing from the library: {len(missing)}")
    for name in sorted(missing.values()):
        print(f"  {name}")
    print(f"in the library but not loaded this session: {len(extra)}")
    if missing:
        print("\nBuild them in: shaders/build_library.sh <dump> <out> (the packager keeps the old entries).")
        return 1
    print("\nEvery shader the game loaded is in the library.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
