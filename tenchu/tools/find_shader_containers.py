#!/usr/bin/env python3
"""Find the Xenos shader containers inside the game's files and write them as a shaders_dump folder.

    python3 tenchu/tools/find_shader_containers.py game -o shaders_dump

Tenchu Z keeps its shaders in the DATA/*.FXO effect files (and in the XEX), as 2005-format containers:
signature 0x102A0E00 (pixel) or 0x102A0E01 (vertex) big-endian, then the size of the virtual part and of the
physical part, both big-endian, and `virtual + physical` is the whole container. The physical size is a multiple
of 4 and the virtual part is at least 24 bytes, which is what makes a random 0x102A0E00 in data unlikely to pass.

Writes `{vs,ps}_{xxh3}_{physical}.bin` per unique container, the layout the console dumper
(tenchu/src/tz_shader_dump.cpp) uses and the one `shaders/ds_hlsl` reads: the container bytes as they are on
disc, no wrapper. The physical address is not known without running the game, so it is 00000000.
"""
import argparse
import hashlib
import os
import struct
import sys

MAGICS = {0x102A0E00: False, 0x102A0E01: True, 0x102A1100: False, 0x102A1101: True}
MIN_VIRTUAL = 24
MAX_CONTAINER = 1 << 20


def xxh3(data: bytes) -> int:
    """XXH3-64, the hash the console dumper names the files with (xxhash module if present)."""
    try:
        import xxhash

        return xxhash.xxh3_64(data).intdigest()
    except ImportError:
        return int.from_bytes(hashlib.blake2b(data, digest_size=8).digest(), "little")


def containers_in(blob: bytes):
    """Every container the blob holds, in file order, without overlaps."""
    i, n = 0, len(blob)
    while True:
        i = min((p for p in (blob.find(struct.pack(">I", m), i) for m in MAGICS) if p >= 0), default=-1)
        if i < 0:
            return
        if i + 12 > n:
            return
        virtual, physical = struct.unpack_from(">II", blob, i + 4)
        total = virtual + physical
        if (virtual >= MIN_VIRTUAL and physical and physical % 4 == 0
                and total <= MAX_CONTAINER and i + total <= n):
            yield i, total, bool(MAGICS[struct.unpack_from(">I", blob, i)[0]])
            i += total
        else:
            i += 4


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("root", help="game folder to scan")
    ap.add_argument("-o", "--out", default="shaders_dump")
    ap.add_argument("--only", action="append", default=[], metavar="GLOB",
                    help="scan only paths containing this substring (repeatable)")
    ap.add_argument("-q", "--quiet", action="store_true")
    a = ap.parse_args()

    os.makedirs(a.out, exist_ok=True)
    seen, written, scanned = set(), 0, 0
    for dirpath, _, names in os.walk(a.root):
        for name in sorted(names):
            path = os.path.join(dirpath, name)
            if a.only and not any(g.lower() in path.lower() for g in a.only):
                continue
            try:
                with open(path, "rb") as f:
                    blob = f.read()
            except OSError:
                continue
            scanned += 1
            hits = 0
            for offset, size, vs in containers_in(blob):
                data = blob[offset:offset + size]
                digest = xxh3(data)
                if digest in seen:
                    continue
                seen.add(digest)
                stage = "vs" if vs else "ps"
                dst = os.path.join(a.out, f"{stage}_{digest:016x}_00000000.bin")
                with open(dst, "wb") as w:
                    w.write(data)
                written += 1
                hits += 1
            if hits and not a.quiet:
                print(f"{os.path.relpath(path, a.root)}: {hits}")
    print(f"{written} containers from {scanned} files -> {a.out}")
    if not written:
        sys.exit("no shader containers found")


if __name__ == "__main__":
    main()
