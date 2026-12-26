#!/usr/bin/env python3
import hashlib, re, sys, unicodedata
from pathlib import Path
EXPECTED_SHA256 = "1d8a944f88d7952f7ef7c5167fef3c67995bcae24543949710231b03a201acda"
MAX_EMOJI, SKIN, REG = (14, 0), set(range(0x1F3FB, 0x1F400)), set(range(0x1F1E6, 0x1F200))
SYMBOL_RANGES = (
    ("arrows", 0x2190, 0x21FF),
    ("circled_numbers_low", 0x2460, 0x2473),
    ("circled_numbers_high", 0x24EA, 0x24FE),
    ("shapes", 0x25A0, 0x25FF),
    ("misc_and_dingbats", 0x2600, 0x27BF),
)
TAG_FLAGS = {(0x1F3F4, 0xE0067, 0xE0062, a, b, c, 0xE007F) for a, b, c in ((0xE0065, 0xE006E, 0xE0067), (0xE0073, 0xE0063, 0xE0074), (0xE0077, 0xE006C, 0xE0073))}
LINE_RE = re.compile(r"^([0-9A-F ]+?)\s*;\s*([a-z-]+)\s*#\s*.+?\s+E(\d+\.\d+)\s+")
META = ("source_version", "source_sha256", "emoji_max", "symbols_version", "unicode_version")
DECLS = (
    ("drawnsigns_range", "drawnsigns_single_ranges", "drawnsigns_single_range_count"),
    ("drawnsigns_range", "drawnsigns_toned_ranges", "drawnsigns_toned_range_count"),
    ("uint16_t", "drawnsigns_flag_pairs", "drawnsigns_flag_pair_count"),
    ("uint32_t", "drawnsigns_join_parts", "drawnsigns_join_part_count"),
    ("drawnsigns_join_row", "drawnsigns_join_rows", "drawnsigns_join_row_count"),
    ("drawnsigns_compose_pair", "drawnsigns_compose_pairs", "drawnsigns_compose_pair_count"),
)
def in_bundle(code):
    return (0x2190 <= code <= 0x2BFF) or (0x1F000 <= code <= 0x1FAFF)
def symbol_points():
    points = set()
    for _, first, last in SYMBOL_RANGES:
        points.update(code for code in range(first, last + 1) if unicodedata.ucd_3_2_0.category(chr(code)) != "Cn")
    return points
def split_join(clean):
    parts, tones, mask = [], [], 0
    for code in clean:
        if code in SKIN:
            tones.append(code)
            mask |= 1 << (len(parts) - 1)
        elif code != 0x200D:
            parts.append(code)
    return tuple(parts), tuple(tones), mask
def to_ranges(codes):
    ordered = sorted(codes)
    ranges, first, last = [], ordered[0], ordered[0]
    for code in ordered[1:]:
        if code == last + 1:
            last = code
        else:
            ranges.append((first, last))
            first = last = code
    return ranges + [(first, last)]
def parse_file(path):
    raw = path.read_bytes()
    digest = hashlib.sha256(raw).hexdigest()
    if digest != EXPECTED_SHA256:
        raise SystemExit(f"sha256 mismatch: {digest} != {EXPECTED_SHA256}")
    text = raw.decode("utf-8")
    ver_match = re.search(r"^# Version: (\S+)$", text, re.MULTILINE)
    entries = []
    for line in text.splitlines():
        if line and not line.startswith("#"):
            match = LINE_RE.match(line)
            if not match:
                raise SystemExit(f"unparsed line: {line}")
            maj, minor = match.group(3).split(".")
            entries.append((tuple(int(p, 16) for p in match.group(1).split()), match.group(2), (int(maj), int(minor))))
    return (ver_match.group(1) if ver_match else "unknown"), digest, entries
def build_tables(entries):
    singles, toned, flags, joins = set(), set(), set(), {}
    for codes, status, ver in entries:
        if ver > MAX_EMOJI or status == "component" or 0x20E3 in codes or 0xE007F in codes:
            continue
        clean = tuple(c for c in codes if c != 0xFE0F)
        if 0x200D in clean:
            parts, tones, mask = split_join(clean)
            joins.setdefault(parts, {}).setdefault(mask, set()).add(tones)
        elif len(clean) == 2 and all(c in REG for c in clean):
            flags.add(((clean[0] - 0x1F1E6) << 8) | (clean[1] - 0x1F1E6))
        elif len(clean) == 1 and in_bundle(clean[0]):
            singles.add(clean[0])
        elif len(clean) == 2 and clean[1] in SKIN and in_bundle(clean[0]):
            toned.add(clean[0])
    singles.update(symbol_points())
    jparts, jrows = [], []
    for parts in sorted(joins, key=lambda seq: (len(seq), seq)):
        by_mask = joins[parts]
        bits = 0x10 if 0 in by_mask else 0
        for mask, tone_sets in by_mask.items():
            bits |= mask | (0x20 if mask.bit_count() == 2 and len(tone_sets) == 20 else 0)
        jrows.append((len(jparts), len(parts), bits))
        jparts.extend(parts)
    compose = sorted(
        (int(d[0], 16), int(d[1], 16), c) for c in list(range(0x00C0, 0x0180)) + list(range(0x0400, 0x0460))
        if len(d := unicodedata.decomposition(chr(c)).split()) == 2 and not d[0].startswith("<")
    )
    return to_ranges(singles), to_ranges(toned), sorted(flags), jparts, jrows, compose
def render(version, digest, tables):
    sr, tr, flags, jparts, jrows, compose = tables
    wrap = lambda items, n: "\n".join(f"    {', '.join(items[i:i + n])}," for i in range(0, len(items), n))
    externs = [f"extern const char drawnsigns_table_{name}[];" for name in META]
    externs += [f"extern const {k} {a}[];\nextern const uint32_t {c};" for k, a, c in DECLS]
    hdr = "\n".join([
        "#ifndef LIB_VIEW_DRAWNSIGNS_SRC_DRAWNSIGNS_TABLE_H", "#define LIB_VIEW_DRAWNSIGNS_SRC_DRAWNSIGNS_TABLE_H", "",
        "#include <stdint.h>", '#include "lib/view/drawnsigns/drawnsigns.h"', "",
        "enum {\n    DRAWNSIGNS_JOIN_PLAIN_BIT = 0x10,\n    DRAWNSIGNS_JOIN_DIFF_BIT = 0x20,\n    DRAWNSIGNS_JOIN_POS_MASK = 0x0F\n};",
        "typedef struct drawnsigns_join_row {\n    uint16_t offset;\n    uint8_t count;\n    uint8_t tone_flags;\n} drawnsigns_join_row;",
        "typedef struct drawnsigns_compose_pair {\n    uint16_t base;\n    uint16_t mark;\n    uint8_t utf8[2];\n} drawnsigns_compose_pair;",
        "", *externs, "", "#endif", "",
    ])
    fmt = [([f"{{0x{a:X}, 0x{b:X}}}" for a, b in sr], 4), ([f"{{0x{a:X}, 0x{b:X}}}" for a, b in tr], 4),
           ([f"0x{p:04X}" for p in flags], 12), ([f"0x{c:X}" for c in jparts], 8),
           ([f"{{{o}, {n}, 0x{f:02X}}}" for o, n, f in jrows], 5), ([f"{{0x{a:04X}, 0x{b:04X}, {{0x{chr(c).encode()[0]:02X}, 0x{chr(c).encode()[1]:02X}}}}}" for a, b, c in compose], 3)]
    vals = [version, digest, f"{MAX_EMOJI[0]}.{MAX_EMOJI[1]}", unicodedata.ucd_3_2_0.unidata_version, unicodedata.unidata_version]
    head = ['#include "lib/view/drawnsigns/src/drawnsigns_table.h"', ""]
    head += [f'const char drawnsigns_table_{n}[] =\n    "{v}";' if n == "source_sha256" else f'const char drawnsigns_table_{n}[] = "{v}";' for n, v in zip(META, vals)]
    body = [f"\nconst {k} {a}[] = {{\n{wrap(items, n)}\n}};\nconst uint32_t {c} = {len(items)};" for (k, a, c), (items, n) in zip(DECLS, fmt)]
    return hdr, "\n".join(head + body) + "\n"
def knows(codes, tables):
    sr, tr, flags, jparts, jrows, _ = tables
    if codes in TAG_FLAGS:
        return True
    clean = tuple(c for c in codes if c != 0xFE0F)
    if 0x200D in clean:
        parts, tones, mask = split_join(clean)
        row = next(((o, n, b) for o, n, b in jrows if tuple(jparts[o:o + n]) == parts), None)
        return row is not None and (bool(row[2] & 0x10) if not tones else (mask == (row[2] & 0x0F) and (not (row[2] & 0x20) or tones[0] != tones[1])))
    if len(clean) == 2 and all(c in REG for c in clean):
        return (((clean[0] - 0x1F1E6) << 8) | (clean[1] - 0x1F1E6)) in set(flags)
    return (any(lo <= clean[0] <= hi for lo, hi in sr) if len(clean) == 1
            else len(clean) == 2 and clean[1] in SKIN and any(lo <= clean[0] <= hi for lo, hi in tr))
def digest_from_entries(entries):
    singles, toned, flags, joins = set(), set(), set(), {}
    for codes, status, ver in entries:
        if ver > MAX_EMOJI or status == "component" or 0x20E3 in codes or 0xE007F in codes:
            continue
        clean = tuple(c for c in codes if c != 0xFE0F)
        if 0x200D in clean:
            joins.setdefault(tuple(c for c in clean if c != 0x200D and c not in SKIN), set()).add(clean)
        elif len(clean) == 2 and all(c in REG for c in clean):
            flags.add(clean)
        elif len(clean) == 1 and in_bundle(clean[0]):
            singles.add(clean[0])
        elif len(clean) == 2 and clean[1] in SKIN and in_bundle(clean[0]):
            toned.add(clean[0])
    singles.update(symbol_points())
    hasher = hashlib.sha256()
    for code in sorted(singles):
        hasher.update(chr(code).encode("utf-8") + b"\n")
    for base in sorted(toned):
        for tone in range(0x1F3FB, 0x1F400):
            hasher.update((chr(base) + chr(tone)).encode("utf-8") + b"\n")
    for first, second in sorted(flags):
        hasher.update((chr(first) + chr(second)).encode("utf-8") + b"\n")
    for parts in sorted(joins, key=lambda seq: (len(seq), seq)):
        for seq in sorted(joins[parts], key=lambda item: (any(c in SKIN for c in item), item)):
            hasher.update("".join(chr(c) for c in seq).encode("utf-8") + b"\n")
    for seq in sorted(TAG_FLAGS):
        hasher.update("".join(chr(c) for c in seq).encode("utf-8") + b"\n")
    return hasher.hexdigest()
def main():
    check, paths = "--check" in sys.argv[1:], [a for a in sys.argv[1:] if a != "--check"]
    root = Path(__file__).resolve().parent
    version, digest, entries = parse_file(Path(paths[0]) if paths else root.parents[2] / "unicode-input" / "emoji-test.txt")
    tables = build_tables(entries)
    out_hdr, out_src = render(version, digest, tables)
    if any(len(t.splitlines()) > 500 or any(len(l) > 120 for l in t.splitlines()) for t in (out_hdr, out_src)):
        raise SystemExit("output exceeds line limit")
    sr, tr, flags, jparts, jrows, compose = tables
    size = len(sr) * 8 + len(tr) * 8 + len(flags) * 2 + len(jparts) * 4 + len(jrows) * 4 + len(compose) * 6
    if size > 24576:
        raise SystemExit(f"table too large: {size}")
    hdr_path, src_path = root / "src" / "drawnsigns_table.h", root / "src" / "drawnsigns_table.c"
    table_sha = digest_from_entries(entries)
    if not check:
        hdr_path.write_text(out_hdr, "utf-8")
        src_path.write_text(out_src, "utf-8")
        return print(f"wrote sr={len(sr)} tr={len(tr)} flags={len(flags)} joins={len(jrows)} compose={len(compose)} bytes={size} sha256={table_sha}")
    if hdr_path.read_text("utf-8") != out_hdr or src_path.read_text("utf-8") != out_src:
        raise SystemExit("generated files differ")
    shown = refused = 0
    for codes, status, ver in entries:
        if status != "component":
            if ver > MAX_EMOJI:
                if knows(codes, tables):
                    raise SystemExit(f"leaked >14.0 entry: {codes}")
                refused += 1
            elif 0x20E3 not in codes and all(in_bundle(c) for c in codes if c not in (0xFE0F, 0x200D) and not (0xE0020 <= c <= 0xE007F)):
                if not knows(codes, tables):
                    raise SystemExit(f"missing <=14.0 entry: {codes}")
                shown += 1
    print(f"ok shown={shown} refused={refused} bytes={size} sha256={table_sha}")
if __name__ == "__main__":
    main()
