"""Extend the cooked Steam UI fonts with the Lithuanian alphabet."""

import argparse
import io
from pathlib import Path
import struct
import unicodedata
import zlib

from fontTools.pens.boundsPen import BoundsPen
from fontTools.pens.recordingPen import DecomposingRecordingPen
from fontTools.pens.transformPen import TransformPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.pens.t2CharStringPen import T2CharStringPen
from fontTools.ttLib import TTFont


ALPHABET = 'ĄČĘĖĮŠŲŪŽąčęėįšųūž'
ACCENTS = {'\u0328': 0x02DB, '\u030C': 0x02C7, '\u0307': 0x02D9, '\u0304': 0x00AF}
BULK_MAGIC = 0x9E2A83C1
FONT_PATH = Path('StateOfDecay2/Content/UI/common_art_assets/source/fonts')


def decode_bulk(bulk):
    source = io.BytesIO(bulk)
    magic, block_size, packed_size, raw_size = struct.unpack('<4Q', source.read(32))
    if magic != BULK_MAGIC or block_size != 131072:
        raise ValueError('Unexpected font bulk header')
    lengths = [struct.unpack('<2Q', source.read(16))
               for _ in range((raw_size + block_size - 1) // block_size)]
    raw = bytearray()
    for packed, size in lengths:
        block = zlib.decompress(source.read(packed))
        if len(block) != size:
            raise ValueError('Invalid font bulk block length')
        raw.extend(block)
    if len(raw) != raw_size or source.read(1) or sum(p for p, _ in lengths) != packed_size:
        raise ValueError('Invalid font bulk length')
    return bytes(raw)


def encode_bulk(raw):
    block_size = 131072
    blocks = [raw[i:i + block_size] for i in range(0, len(raw), block_size)]
    compressed = [zlib.compress(block, 9) for block in blocks]
    sizes = b''.join(struct.pack('<2Q', len(packed), len(block))
                     for packed, block in zip(compressed, blocks, strict=True))
    return (struct.pack('<4Q', BULK_MAGIC, block_size, sum(map(len, compressed)), len(raw))
            + sizes + b''.join(compressed))


def outline(font, glyph):
    glyphs = font.getGlyphSet()
    recording = DecomposingRecordingPen(glyphs)
    glyphs[glyph].draw(recording)
    bounds = BoundsPen(None)
    recording.replay(bounds)
    return recording, bounds.bounds


def add_letters(raw, fallback):
    font = TTFont(io.BytesIO(raw))
    cmap = font.getBestCmap()
    if set(map(ord, ALPHABET)) <= cmap.keys():
        return raw
    cff = font['CFF '].cff.topDictIndex[0] if 'CFF ' in font else None
    order = list(font.getGlyphOrder())
    em = font['head'].unitsPerEm
    for letter in ALPHABET:
        code = ord(letter)
        if code in cmap:
            continue
        base, mark = unicodedata.normalize('NFD', letter)
        base_glyph = cmap[ord(base)]
        base_outline, (left, bottom, right, top) = outline(font, base_glyph)
        mark_code = ACCENTS[mark]
        donor = font if mark_code in cmap else fallback
        mark_outline, (ml, mb, mr, mt) = outline(donor, donor.getBestCmap()[mark_code])
        scale = em / donor['head'].unitsPerEm
        if mark == '\u0328':
            anchor = (left + right) / 2 if base in 'iI' else right - (right - left) * .19
            x = anchor - (ml + (mr - ml) * .37) * scale
            y = bottom + em * .018 - mt * scale
        else:
            x = (left + right - (ml + mr) * scale) / 2
            y = top + em * .045 - mb * scale
        advance, _ = font['hmtx'][base_glyph]
        width = None if cff and advance == cff.Private.defaultWidthX else (
            advance - cff.Private.nominalWidthX if cff else advance
        )
        pen = T2CharStringPen(width, None) if cff else TTGlyphPen(None)
        base_outline.replay(pen)
        mark_outline.replay(TransformPen(pen, (scale, 0, 0, scale, x, y)))
        glyph = f'uni{code:04X}'
        if glyph in order:
            glyph += '.lithuanian'
        if cff:
            charstrings = cff.CharStrings
            charstrings.charStrings[glyph] = len(charstrings.charStringsIndex)
            charstrings.charStringsIndex.append(pen.getCharString(private=cff.Private, globalSubrs=cff.GlobalSubrs))
            cff.charset.append(glyph)
        else:
            font['glyf'][glyph] = pen.glyph()
        font['hmtx'][glyph] = advance, round(min(left, ml * scale + x))
        order.append(glyph)
        for table in font['cmap'].tables:
            if table.isUnicode():
                table.cmap[code] = glyph
    font.setGlyphOrder(order)
    if 'DSIG' in font:
        del font['DSIG']
    output = io.BytesIO()
    font.save(output)
    result = output.getvalue()
    rebuilt = TTFont(io.BytesIO(result))
    for letter in ALPHABET:
        glyph = rebuilt.getBestCmap()[ord(letter)]
        if not outline(rebuilt, glyph)[1]:
            raise ValueError(f'No visible outline for {letter!r}')
    return result


def patch_fonts(stock, output):
    assets = stock / FONT_PATH
    bulk = stock / 'StateOfDecay2/Content' / FONT_PATH
    destination = output / FONT_PATH
    destination.mkdir(parents=True, exist_ok=True)
    fallback = TTFont(io.BytesIO(decode_bulk((bulk / 'Roboto.ubulk').read_bytes())))
    count = 0
    for asset in sorted(assets.glob('*.uasset')):
        filename = asset.with_suffix('.ubulk').name
        stock_bulk = (bulk / filename).read_bytes()
        raw = decode_bulk(stock_bulk)
        fixed = add_letters(raw, fallback)
        if fixed == raw:
            continue
        updated_bulk = encode_bulk(fixed)
        if decode_bulk(updated_bulk) != fixed:
            raise ValueError('Font failed bulk verification')
        package = bytearray(asset.read_bytes())
        position = len(package) - 24
        flags, element_count, on_disk_size, _ = struct.unpack_from('<Iiiq', package, position)
        if flags not in (0x103, 0x303) or element_count != len(raw) or on_disk_size != len(stock_bulk):
            raise ValueError(f'Unexpected bulk metadata for {asset.name}')
        struct.pack_into('<ii', package, position + 4, len(fixed), len(updated_bulk))
        (destination / filename).write_bytes(updated_bulk)
        (destination / asset.name).write_bytes(package)
        count += 1
    if count != 6:
        raise ValueError(f'Expected six affected UI fonts, patched {count}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('stock', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    patch_fonts(args.stock, args.output)
