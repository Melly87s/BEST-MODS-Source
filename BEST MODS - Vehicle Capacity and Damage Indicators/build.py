"""Build the vehicle trunk capacity PAK from an installed Steam vehicle PAK."""

import argparse
from collections import Counter
from pathlib import Path, PurePosixPath
import re
import struct
import subprocess
from tempfile import TemporaryDirectory
import zlib


PAK_NAME = "BEST MODS - Vehicle Capacity and Damage Indicators_P.pak"
DEFINITION = re.compile(r"/Driveables/[^/]+/[^/]+_def\.uasset$", re.IGNORECASE)
EXCLUDED = {"GolfCart_DLC2", "RV_Basic"}
INHERITED = "Van_Cargo_Meat_DLC1"


def tier(folder):
    if folder.startswith(("Hatchback_", "Muscle_", "Sport_Coupe_")):
        return 16
    if folder.startswith(("Sedan_", "4wheeler_")):
        return 18
    if folder.startswith("SUV_"):
        return 20
    if folder.startswith("Truck_"):
        return 22
    if folder in {"Van_Apoc", "Van_Passenger"}:
        return 30
    if folder.startswith("Van_"):
        return 26
    raise ValueError(f"Unrecognized vehicle family: {folder}")


def asset_names(asset):
    # The package summary stores NameCount and NameOffset after the folder name.
    folder = b"\x05\x00\x00\x00None\x00"
    summary = asset.index(folder)
    count, offset = struct.unpack_from("<II", asset, summary + len(folder) + 4)
    names = []
    for _ in range(count):
        length = struct.unpack_from("<i", asset, offset)[0]
        if length <= 0 or asset[offset + length + 3] != 0:
            raise ValueError("Unexpected name table encoding")
        names.append(asset[offset + 4:offset + length + 3].decode("utf-8"))
        offset += length + 8
    return names, offset


def patch_capacity(asset, slots):
    names, names_end = asset_names(asset)
    # Tagged IntProperty: name/type FNames, payload size, index, no property GUID.
    tag = struct.pack("<6IB", names.index("InventorySize"), 0,
                      names.index("IntProperty"), 0, 4, 0, 0)
    values = [match.end() for match in re.finditer(re.escape(tag), asset)
              if match.start() >= names_end]
    if len(values) != 1:
        raise ValueError(f"Expected one InventorySize tag, found {len(values)}")
    offset = values[0]
    previous = struct.unpack_from("<i", asset, offset)[0]
    if not 0 < previous < slots:
        raise ValueError(f"Expected a capacity increase, received {previous} to {slots}")
    return asset[:offset] + struct.pack("<i", slots) + asset[offset + 4:], previous


def run(repak, *args):
    return subprocess.run([repak, *args], check=True, stdout=subprocess.PIPE).stdout


def decompress_lz4(data):
    output = bytearray()
    cursor = 0

    def extended(length):
        nonlocal cursor
        if length == 15:
            while True:
                extra = data[cursor]
                cursor += 1
                length += extra
                if extra < 255:
                    break
        return length

    while cursor < len(data):
        token = data[cursor]
        cursor += 1
        literals = extended(token >> 4)
        output.extend(data[cursor:cursor + literals])
        cursor += literals
        if cursor == len(data):
            break
        distance, = struct.unpack_from("<H", data, cursor)
        cursor += 2
        if not 0 < distance <= len(output):
            raise ValueError("Invalid LZ4 match distance")
        for _ in range(extended(token & 15) + 4):
            output.append(output[-distance])
    return bytes(output)


def stock_index(pak):
    pak.seek(-44, 2)
    magic, version, offset, size = struct.unpack("<IIQQ", pak.read(24))
    if magic != 0x5A6F12E1 or version != 0x10003:
        raise ValueError("Expected the Steam vehicle PAK container format")
    pak.seek(offset)
    return pak.read(size)


def stock_asset(pak, index, path):
    # The stock PAK uses a custom V3 payload layout with absolute block offsets.
    needle = path.as_posix().encode() + b"\0"
    if needle not in index:
        needle = ("/" + path.name).encode() + b"\0"
    if index.count(needle) != 1:
        raise ValueError(f"Cannot identify a unique PAK entry for {path}")
    entry = index.index(needle) + len(needle)
    offset, _, size, method = struct.unpack_from("<QQQI", index, entry)
    if not method:
        pak.seek(offset)
        result = pak.read(size)
    else:
        count, = struct.unpack_from("<I", index, entry + 48)
        blocks = []
        for block in range(count):
            start, end = struct.unpack_from("<QQ", index, entry + 52 + 16 * block)
            pak.seek(start)
            data = pak.read(end - start)
            blocks.append(decompress_lz4(data) if method == 259 else zlib.decompress(data))
        result = b"".join(blocks)
    if len(result) != size:
        raise ValueError(f"Unexpected extracted size for {path}")
    return result


def build(repak, game_pak, output):
    paths = run(repak, "list", game_pak).decode("utf-8").splitlines()
    definitions = [PurePosixPath(path) for path in paths if DEFINITION.search(path)]
    expected = Counter({16: 13, 18: 15, 20: 5, 22: 10, 26: 6, 30: 2})
    observed = Counter()
    with TemporaryDirectory() as temporary, game_pak.open("rb") as pak:
        source = Path(temporary) / "source"
        extracted = Path(temporary) / "extracted"
        index = stock_index(pak)
        for path in definitions:
            family = path.parent.name
            if family in EXCLUDED:
                continue
            asset = stock_asset(pak, index, path)
            if family == INHERITED:
                if b"Default__van_cargo_Def_C\0" not in asset or "InventorySize" in asset_names(asset)[0]:
                    raise ValueError(f"Unexpected cargo van inheritance in {path}")
                continue
            slots = tier(family)
            patched, previous = patch_capacity(asset, slots)
            target = source / path
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(patched)
            observed[slots] += 1
            print(f"{path.name}: {previous} -> {slots}")

        if observed != expected:
            raise ValueError(f"Unexpected vehicle coverage: {observed}")
        run(repak, "pack", source, output, "--version", "V3")
        run(repak, "unpack", output, "--output", extracted)
        original_files = sorted(item.relative_to(source) for item in source.rglob("*.uasset"))
        roundtrip = sorted(item.relative_to(extracted) for item in extracted.rglob("*") if item.is_file())
        if roundtrip != original_files:
            raise ValueError("PAK file list differs from its staging directory")
        for path in original_files:
            if (extracted / path).read_bytes() != (source / path).read_bytes():
                raise ValueError(f"PAK round-trip mismatch: {path}")
    print(f"Verified {sum(observed.values())} modified vehicle definitions in {output.name}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("repak", type=Path)
    parser.add_argument("game_vehicle_pak", type=Path)
    parser.add_argument("output_directory", type=Path)
    args = parser.parse_args()
    args.output_directory.mkdir(parents=True, exist_ok=True)
    build(args.repak.resolve(), args.game_vehicle_pak.resolve(),
          args.output_directory.resolve() / PAK_NAME)


if __name__ == "__main__":
    main()
