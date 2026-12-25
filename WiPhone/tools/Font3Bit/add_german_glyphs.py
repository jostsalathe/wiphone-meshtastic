#!/usr/bin/env python3
"""Add small German Latin glyphs to the bundled 7SF bitmap fonts.

The source VLW files are not checked in. This extends each checked-in 7SF face by composing
accent marks from that face's own quote glyphs, so T9 words containing ä/ö/ü/é/ß render without
changing the existing ASCII glyphs. Run from any directory; it updates src/assets/fonts.h.
"""
import re
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
FONT_HEADER = ROOT / "src" / "assets" / "fonts.h"
FONT_NAMES = {"Akrobat_Bold18", "Akrobat_Bold20", "Akrobat_SemiBold22"}


def read_number(data, pos):
    value = 0
    while True:
        byte = data[pos]
        pos += 1
        value = (value << 7) | (byte & 0x7F)
        if not byte & 0x80:
            return value, pos


def encode_number(value):
    chunks = [value & 0x7F]
    value >>= 7
    while value:
        chunks.insert(0, 0x80 | (value & 0x7F))
        value >>= 7
    return bytes(chunks)


def decode_bitmap(data, height, width):
    pixels = []
    pos = 0
    while pos < len(data):
        byte = data[pos]
        pos += 1
        color = byte >> 5
        if byte & 0x10:
            count = ((byte & 0x0F) << 8) | data[pos]
            pos += 1
        else:
            count = byte & 0x0F
        pixels.extend([color] * count)
    if len(pixels) != height * width:
        raise ValueError("bad 7SF bitmap run length")
    return pixels


def encode_bitmap(pixels):
    encoded = bytearray()
    pos = 0
    while pos < len(pixels):
        color = pixels[pos]
        end = pos + 1
        while end < len(pixels) and pixels[end] == color:
            end += 1
        remaining = end - pos
        while remaining:
            count = min(remaining, 0xFFF)
            if count <= 0xF:
                encoded.append((color << 5) | count)
            else:
                encoded.append((color << 5) | 0x10 | (count >> 8))
                encoded.append(count & 0xFF)
            remaining -= count
        pos = end
    return bytes(encoded)


def paste(canvas, canvas_width, x, y, glyph):
    for row in range(glyph["height"]):
        for col in range(glyph["width"]):
            value = glyph["pixels"][row * glyph["width"] + col]
            at = (y + row) * canvas_width + x + col
            if value > canvas[at]:
                canvas[at] = value


def overlay(base, mark, raise_by=0):
    mark_dy = max(mark["dy"], base["dy"] + raise_by)
    base_top, base_bottom = -base["dy"], base["height"] - base["dy"]
    mark_top, mark_bottom = -mark_dy, mark["height"] - mark_dy
    top, bottom = min(base_top, mark_top), max(base_bottom, mark_bottom)

    mark_left = base["dx"] + (base["width"] - mark["width"]) // 2
    left = min(base["dx"], mark_left)
    right = max(base["dx"] + base["width"], mark_left + mark["width"])
    width = right - left
    height = bottom - top
    pixels = [0] * (width * height)
    paste(pixels, width, base["dx"] - left, base_top - top, base)
    adjusted_mark = dict(mark, dy=mark_dy)
    paste(pixels, width, mark_left - left, mark_top - top, adjusted_mark)
    return {
        "height": height,
        "width": width,
        "advance": base["advance"],
        "dy": -top,
        "dx": left,
        "pixels": pixels,
    }


def double_letter(glyph):
    gap = max(0, glyph["advance"] - glyph["width"])
    width = glyph["width"] * 2 + gap
    pixels = [0] * (glyph["height"] * width)
    paste(pixels, width, 0, 0, glyph)
    paste(pixels, width, glyph["advance"], 0, glyph)
    return {
        "height": glyph["height"],
        "width": width,
        "advance": glyph["advance"] * 2,
        "dy": glyph["dy"],
        "dx": glyph["dx"],
        "pixels": pixels,
    }


def parse_font(data):
    if data[:3] != b"7SF":
        raise ValueError("not a 7SF font")
    pos = 3
    count, pos = read_number(data, pos)
    size, pos = read_number(data, pos)
    ascent, pos = read_number(data, pos)
    descent, pos = read_number(data, pos)
    glyphs = []
    for _ in range(count):
        codepoint = int.from_bytes(data[pos:pos + 4], "little")
        pos += 4
        metrics = []
        for _ in range(5):
            value, pos = read_number(data, pos)
            metrics.append(value)
        height, width, advance, dy, dx = metrics
        if dy > 127:
            dy -= 256
        if dx > 127:
            dx -= 256
        glyphs.append({"codepoint": codepoint, "height": height, "width": width,
                       "advance": advance, "dy": dy, "dx": dx})

    palette_count = data[pos]
    palette = data[pos:pos + palette_count + 1]
    pos += palette_count + 1
    for glyph in glyphs:
        length, pos = read_number(data, pos)
        glyph["pixels"] = decode_bitmap(data[pos:pos + length], glyph["height"], glyph["width"])
        pos += length
    if pos != len(data):
        raise ValueError("unexpected trailing bytes in 7SF font")
    return size, ascent, descent, glyphs, palette


def build_font(size, ascent, descent, glyphs, palette):
    out = bytearray(b"7SF")
    out += encode_number(len(glyphs))
    out += encode_number(size) + encode_number(ascent) + encode_number(descent)
    for glyph in glyphs:
        out += glyph["codepoint"].to_bytes(4, "little")
        out += encode_number(glyph["height"]) + encode_number(glyph["width"])
        out += encode_number(glyph["advance"])
        out += encode_number(glyph["dy"] if glyph["dy"] >= 0 else 256 + glyph["dy"])
        out += encode_number(glyph["dx"] if glyph["dx"] >= 0 else 256 + glyph["dx"])
    out += palette
    for glyph in glyphs:
        bitmap = encode_bitmap(glyph["pixels"])
        out += encode_number(len(bitmap)) + bitmap
    return bytes(out)


def extend_font(data):
    size, ascent, descent, glyphs, palette = parse_font(data)
    by_codepoint = {glyph["codepoint"]: glyph for glyph in glyphs}
    if 0x00E4 in by_codepoint:
        return data

    quote = by_codepoint[ord('"')]
    acute = by_codepoint[ord("'")]
    additions = [
        (0x00C4, ord("A"), quote, 2), (0x00D6, ord("O"), quote, 2),
        (0x00DC, ord("U"), quote, 2), (0x00C9, ord("E"), acute, 2),
        (0x1E9E, ord("S"), None, 0),
        (0x00E4, ord("a"), quote, 0), (0x00F6, ord("o"), quote, 0),
        (0x00FC, ord("u"), quote, 0), (0x00E9, ord("e"), acute, 0),
        (0x00DF, ord("s"), None, 0),
    ]
    for codepoint, base_codepoint, mark, raise_by in additions:
        base = by_codepoint[base_codepoint]
        composed = overlay(base, mark, raise_by) if mark else double_letter(base)
        composed["codepoint"] = codepoint
        glyphs.append(composed)
    return build_font(size, ascent, descent, glyphs, palette)


def array_to_bytes(body):
    return bytes(int(value, 16) for value in re.findall(r"0x([0-9a-fA-F]{2})", body))


def format_array(data):
    lines = []
    for pos in range(0, len(data), 16):
        lines.append("  " + " ".join("0x%02x," % byte for byte in data[pos:pos + 16]))
    return "\n".join(lines)


def main():
    text = FONT_HEADER.read_text(encoding="utf-8")
    pattern = re.compile(
        r"(const unsigned char (\w+)\[)(\d+)(\] PROGMEM = \{\n)(.*?)(\n\};)", re.S
    )
    changed = set()

    def replace(match):
        name = match.group(2)
        if name not in FONT_NAMES:
            return match.group(0)
        data = extend_font(array_to_bytes(match.group(5)))
        changed.add(name)
        return match.group(1) + str(len(data)) + match.group(4) + format_array(data) + match.group(6)

    updated = pattern.sub(replace, text)
    if changed != FONT_NAMES:
        raise SystemExit("missing 7SF arrays: " + ", ".join(sorted(FONT_NAMES - changed)))
    FONT_HEADER.write_text(updated, encoding="utf-8")
    print("added German accents to %d 7SF fonts" % len(changed))


if __name__ == "__main__":
    main()
