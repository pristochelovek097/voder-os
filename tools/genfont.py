#!/usr/bin/env python3
"""Генерирует kernel/font8x16.h из консольного PSF-шрифта с кириллицей.

Раскладка глифов в таблице:
    0..127    ASCII (U+0000..U+007F)
    128..191  Кириллица U+0410..U+044F (А..я)
    192       U+0401 (Ё)
    193       U+0451 (ё)

Остальные индексы пустые. Такой же порядок использует unicode_to_glyph()
в kernel/kernel_preemptive.c.
"""

import gzip
import sys

SRC = "/usr/share/kbd/consolefonts/Cyr_a8x16.psfu.gz"
DST = "/home/bogdan/voder/kernel/font8x16.h"

GLYPH_W = 8
GLYPH_H = 16
TOTAL = 256


def load_psf(path):
    with gzip.open(path, "rb") as fh:
        data = fh.read()

    if data[:2] == b"\x36\x04":  # PSF1
        mode = data[2]
        charsize = data[3]
        count = 512 if mode & 1 else 256
        header = 4
        wide_codes = True   # PSF1: UTF-16LE
    elif data[:4] == b"\x72\xb5\x4a\x86":  # PSF2
        header = int.from_bytes(data[8:12], "little")
        flags = int.from_bytes(data[12:16], "little")
        count = int.from_bytes(data[16:20], "little")
        charsize = int.from_bytes(data[20:24], "little")
        mode = 2 if flags & 1 else 0
        wide_codes = False  # PSF2: UTF-8
    else:
        raise SystemExit(f"неизвестный формат шрифта: {path}")

    glyphs = []
    pos = header
    for _ in range(count):
        glyphs.append(data[pos:pos + charsize])
        pos += charsize

    mapping = {}
    if mode & 2:  # есть unicode-таблица
        for index in range(count):
            codes = []
            while pos < len(data):
                if wide_codes:
                    if pos + 1 >= len(data):
                        break
                    value = data[pos] | (data[pos + 1] << 8)
                    pos += 2
                    if value == 0xFFFF:
                        break
                else:
                    value = data[pos]
                    pos += 1
                    if value == 0xFF:
                        break
                    if value == 0xFE:
                        continue
                    # PSF2: коды записаны в UTF-8
                    if value >= 0xC0:
                        extra = 1 if value < 0xE0 else (2 if value < 0xF0 else 3)
                        cp = value & (0x7F >> (extra + 1))
                        for _ in range(extra):
                            if pos >= len(data):
                                break
                            cp = (cp << 6) | (data[pos] & 0x3F)
                            pos += 1
                        value = cp
                codes.append(value)
            if codes:
                mapping.setdefault(codes[0], index)

    return glyphs, mapping, charsize


def glyph_bytes(glyphs, mapping, codepoint):
    if codepoint not in mapping:
        return [0x00] * GLYPH_H
    raw = glyphs[mapping[codepoint]]
    # PSF хранит строки по 8 бит, у нас тоже 8x16
    return list(raw[:GLYPH_H]) + [0] * max(0, GLYPH_H - len(raw))


def main():
    glyphs, mapping, charsize = load_psf(SRC)
    if charsize < GLYPH_H:
        raise SystemExit(f"шрифт слишком низкий: {charsize}")

    table = []
    for cp in range(0x00, 0x80):
        table.append(glyph_bytes(glyphs, mapping, cp))
    for cp in range(0x0410, 0x0450):
        table.append(glyph_bytes(glyphs, mapping, cp))
    table.append(glyph_bytes(glyphs, mapping, 0x0401))
    table.append(glyph_bytes(glyphs, mapping, 0x0451))
    while len(table) < TOTAL:
        table.append([0x00] * GLYPH_H)

    missing = [cp for cp in range(0x0410, 0x0450) if cp not in mapping]
    if missing:
        print(f"внимание: нет глифов для {len(missing)} символов", file=sys.stderr)

    with open(DST, "w", encoding="utf-8") as out:
        out.write("/* Автогенерировано tools/genfont.py из Cyr_a8x16 — не редактировать. */\n")
        out.write("#ifndef _FONT8X16_H\n#define _FONT8X16_H\n\n")
        out.write("#include <stdint.h>\n\n")
        out.write("#define FONT_GLYPHS 256\n\n")
        out.write("const uint8_t font8x16[FONT_GLYPHS][16] = {\n")
        for row in table:
            out.write("  { " + ", ".join(f"0x{b:02x}" for b in row) + " },\n")
        out.write("};\n\n#endif\n")

    print(f"готово: {DST}, глифов {len(table)}")


if __name__ == "__main__":
    main()
