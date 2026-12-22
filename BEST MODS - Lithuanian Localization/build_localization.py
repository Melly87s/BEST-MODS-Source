"""Translate the installed Steam game's legacy localization table and preserve its keys."""

import argparse
import io
import json
import os
from pathlib import Path
import re
import struct
from collections import Counter
import zlib

from reviewed_strings import reviewed_value


RESOURCE = "StateOfDecay2/Content/Localization/Game/en-US/Game.locres"
TOKENS = re.compile(r"(<[^<>\r\n]+>|</>|\{[^{}\r\n]+\}|%\d*\$?[sdif]|&(?:#\d+|[A-Za-z]+);|[\r\n\t]+)")
INTERNAL = re.compile(r"(?:[A-Za-z0-9]+_)+[A-Za-z0-9_]+|(?:https?://|/Game/|/Script/)\S+|[A-Fa-f0-9]{24,}")
RPG_RECYCLING = (
    "RecyclingDescription.Rank0.Reward0",
    "<p>Finding use from your refuse.</p><p>{COLOR:yellow}Provides additional parts.{/COLOR}</p>",
    "<p>Panaudokite tai, ką išmestumėte.</p><p>{COLOR:yellow}Suteikia papildomų dalių.{/COLOR}</p>",
)


def read_i(stream):
    return struct.unpack('<i', stream.read(4))[0]


def read_fstring(stream):
    length = read_i(stream)
    width = 2 if length < 0 else 1
    raw = stream.read(abs(length) * width)
    if len(raw) != abs(length) * width or (raw and raw[-width:] != bytes(width)):
        raise ValueError(f'Invalid FString near {stream.tell()}')
    encoding = 'utf-16-le' if width == 2 else 'cp1252'
    return raw[:-width].decode(encoding, errors='strict')


def write_fstring(value):
    if not value:
        return bytes(4)
    if value.isascii():
        return struct.pack('<i', len(value) + 1) + value.encode('ascii') + b'\0'
    encoded = value.encode('utf-16-le') + b'\0\0'
    return struct.pack('<i', -(len(encoded) // 2)) + encoded


def read_resource(data):
    stream = io.BytesIO(data)
    namespaces = []
    count = read_i(stream)
    if not 0 < count <= 100_000:
        raise ValueError('Expected a non-empty legacy localization resource')
    for _ in range(count):
        namespace = read_fstring(stream)
        entries = []
        for _ in range(read_i(stream)):
            key = read_fstring(stream)
            source_hash = stream.read(4)
            entries.append((key, source_hash, read_fstring(stream)))
        namespaces.append((namespace, entries))
    if stream.read(1):
        raise ValueError('Unexpected trailing localization data')
    return namespaces


def extract(pak_path):
    import lz4.block

    pak = pak_path.read_bytes()
    footer = len(pak) - 44
    magic, version, offset, size = struct.unpack_from('<IIQQ', pak, footer)
    if magic != 0x5A6F12E1 or version != 0x10003 or offset + size != footer:
        raise ValueError('Unsupported State of Decay 2 localization archive format')
    key = RESOURCE.encode('ascii') + b'\0'
    entry = pak.index(key, offset) + len(key)
    first, packed_size, expanded_size, method, _, blocks = struct.unpack_from('<QQQI20sI', pak, entry)
    if method != 259:
        raise ValueError('Expected the Steam localization archive LZ4 compression method')
    block_size = struct.unpack_from('<I', pak, entry + 53 + blocks * 16)[0]
    output = bytearray()
    next_start = first
    for block in range(blocks):
        start, end = struct.unpack_from('<QQ', pak, entry + 52 + block * 16)
        if start != next_start or not start < end <= offset:
            raise ValueError('Invalid localization archive block range')
        expected = min(block_size, expanded_size - len(output))
        # Some blocks use the final bytes of their LZ4 output for a match.
        decoded = lz4.block.decompress(pak[start:end], uncompressed_size=expected + 64)
        if len(decoded) != expected:
            raise ValueError('Incorrect localization archive block length')
        output.extend(decoded)
        next_start = end
    if next_start - first != packed_size or len(output) != expanded_size:
        raise ValueError('Incorrect localization archive entry length')
    return bytes(output)


def fragments(value):
    return [match for index, match in enumerate(TOKENS.split(value)) if index % 2 == 0]


def candidate(value):
    return re.search(r'[a-zA-Z]{2}', value) and not INTERNAL.fullmatch(value)


def translate(work, texts, glossary):
    import ctranslate2
    import sentencepiece

    cache_path = work / 'translations.jsonl'
    cache = {}
    if cache_path.exists():
        with cache_path.open(encoding='utf-8') as file:
            for line in file:
                original, translated = json.loads(line)
                cache[original] = translated
    pending = [text for text in texts if text not in glossary and text not in cache]
    if not pending:
        return cache | glossary

    source = sentencepiece.SentencePieceProcessor(model_file=str(work / 'opus/source.spm'))
    target = sentencepiece.SentencePieceProcessor(model_file=str(work / 'opus/target.spm'))
    # Keep the optional CUDA DLLs in the build environment.
    dll_dirs = [os.add_dll_directory(str(d)) for d in (work / 'venv/Lib/site-packages/nvidia').glob('*/bin')]
    try:
        translator = ctranslate2.Translator(str(work / 'model'), device='cuda', compute_type='int8_float16')
        print('CUDA translation', flush=True)
    except RuntimeError as err:
        print(f'Using CPU translation ({err})', flush=True)
        translator = ctranslate2.Translator(str(work / 'model'), device='cpu', compute_type='int8', intra_threads=4)
    pending.sort(key=len)
    print(f'{len(cache):,} cached, {len(pending):,} pending', flush=True)
    with cache_path.open('a', encoding='utf-8', newline='\n') as file:
        for start in range(0, len(pending), 256):
            original = pending[start:start + 256]
            tokens = [parts + ['</s>'] for parts in source.encode(original, out_type=str)]
            results = translator.translate_batch(tokens, beam_size=2, max_batch_size=64,
                                                 max_input_length=1024, max_decoding_length=1024)
            for text, result in zip(original, results, strict=True):
                value = target.decode(result.hypotheses[0]).strip()
                # Leave machine-inserted formatting or broken output in English for review.
                if not value or TOKENS.search(value) or '<unk>' in value or '\ufffd' in value:
                    value = text
                cache[text] = value
                file.write(json.dumps([text, value], ensure_ascii=False) + '\n')
            file.flush()
            if start % 2048 == 0 or start + len(original) == len(pending):
                print(f'{start + len(original):,}/{len(pending):,}', flush=True)
    for directory in dll_dirs:
        directory.close()
    return cache | glossary


def localized(original, translations):
    pieces = TOKENS.split(original)
    for index in range(0, len(pieces), 2):
        part = pieces[index]
        source = part.strip()
        translated = translations.get(source)
        if source and translated and translated != source and not TOKENS.search(translated):
            start = len(part) - len(part.lstrip())
            pieces[index] = part[:start] + translated + part[start + len(source):]
    value = ''.join(pieces)
    if TOKENS.findall(original) != TOKENS.findall(value):
        raise ValueError('Localization changed formatting tokens')
    return value


def write_resource(namespaces):
    output = io.BytesIO()
    output.write(struct.pack('<i', len(namespaces)))
    for namespace, entries in namespaces:
        output.write(write_fstring(namespace))
        output.write(struct.pack('<i', len(entries)))
        for key, source_hash, text in entries:
            output.write(write_fstring(key) + source_hash + write_fstring(text))
    result = output.getvalue()
    if read_resource(result) != namespaces:
        raise ValueError('Rebuilt localization resource failed verification')
    return result


def refresh_translation(stock, current):
    originals = {(ns, key): (source_hash, text) for ns, entries in stock
                 for key, source_hash, text in entries}
    refreshed = []
    for namespace, entries in current:
        updated = []
        for key, source_hash, text in entries:
            baseline_hash, original = originals.get((namespace, key), (source_hash, text))
            if baseline_hash != source_hash:
                raise ValueError(f'Stock text changed for {namespace}/{key}')
            value = reviewed_value(namespace, key, original, text)
            updated.append((key, source_hash, value))
        refreshed.append((namespace, updated))
    return write_resource(refreshed)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('stock_pak', type=Path)
    parser.add_argument('work', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--refresh', type=Path, help='Apply reviewed terms to a previously built Game.locres')
    parser.add_argument('--stock-locres', action='store_true', help='Read a previously extracted stock Game.locres')
    args = parser.parse_args()
    namespaces = read_resource(args.stock_pak.read_bytes() if args.stock_locres else extract(args.stock_pak))
    args.output.parent.mkdir(parents=True, exist_ok=True)
    if args.refresh:
        args.output.write_bytes(refresh_translation(namespaces, read_resource(args.refresh.read_bytes())))
        return
    counts = Counter(text for namespace, entries in namespaces if not namespace.startswith('DNL.NameList.')
                     for _, _, text in entries)
    texts = dict.fromkeys(part.strip() for text in counts for part in fragments(text) if candidate(part.strip()))
    glossary = json.loads(Path(__file__).with_name('glossary.json').read_text(encoding='utf-8'))
    print(f'{sum(counts.values()):,} entries outside name lists, {len(counts):,} unique values, '
          f'{len(texts):,} translation fragments', flush=True)
    translations = translate(args.work, texts, glossary)
    changed = {text: localized(text, translations) for text in counts}
    key, original, translated = RPG_RECYCLING
    source_hash = struct.pack('<I', zlib.crc32(original.encode('utf-32-le')))
    namespaces.append(('BEST MODS Skill Rank Rewards', [(key, source_hash, original)]))
    changed[original] = translated
    expected = []
    for namespace, entries in namespaces:
        localized_entries = []
        for key, source_hash, text in entries:
            value = text if namespace.startswith('DNL.NameList.') else changed[text]
            value = reviewed_value(namespace, key, text, value)
            localized_entries.append((key, source_hash, value))
        expected.append((namespace, localized_entries))
    args.output.write_bytes(write_resource(expected))
    print(f'{sum(counts[t] for t in counts if changed[t] != t):,} entries changed', flush=True)


if __name__ == '__main__':
    main()
