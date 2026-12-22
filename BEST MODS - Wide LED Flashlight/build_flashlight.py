"""Build and verify the Wide LED Flashlight PAK against the supported Steam cook."""

import argparse
from hashlib import sha256
import importlib.util
from pathlib import Path, PurePosixPath
import re
import struct
import subprocess
from tempfile import TemporaryDirectory


PAK_NAME = "BEST MODS - Wide LED Flashlight_P.pak"
ASSET = PurePosixPath("StateOfDecay2/Content/Characters/Human/HumanCharacter.uasset")
STOCK_HASH = "711b979fbe9a6ff25086336b5c4781a24afbabd44a75b4195c54c143d56456de"

# Reuse the stock Steam PAK reader used by the vehicle mod.
reader_path = Path(__file__).resolve().parent.parent / (
    "BEST MODS - Vehicle Capacity and Damage Indicators/build.py"
)
reader_spec = importlib.util.spec_from_file_location("sod2_stock_pak", reader_path)
stock = importlib.util.module_from_spec(reader_spec)
reader_spec.loader.exec_module(stock)


def exports(data, names):
    summary = data.index(b"\x05\0\0\0None\0")
    count, table = struct.unpack_from("<2i", data, summary + 29)
    depends, = struct.unpack_from("<i", data, summary + 45)
    if not 0 < table < depends < len(data) or (depends - table) != 72 * count:
        raise ValueError("Unexpected HumanCharacter export map")
    result = {}
    for record in range(table, depends, 72):
        name, number, _, size, offset = struct.unpack_from("<5i", data, record + 12)
        if number == 0 and names[name] in {"Default__HumanCharacter_C", "FlashlightSpot"}:
            if not depends <= offset < offset + size <= len(data) - 4:
                raise ValueError("Invalid flashlight export boundary")
            result[names[name]] = (offset, offset + size)
    return result


def patch(data):
    if sha256(data).hexdigest() != STOCK_HASH:
        raise ValueError("Expected HumanCharacter from Steam build 16535856")
    names, _ = stock.asset_names(data)
    ranges = exports(data, names)
    result = bytearray(data)

    def replace(owner, field, kind, before, after, struct_type=None):
        start, end = ranges[owner]
        size = len(after)
        tag = struct.pack("<6i", names.index(field), 0, names.index(kind), 0, size, 0)
        if struct_type is not None:
            tag += struct.pack("<ii", names.index(struct_type), 0) + bytes(16)
        tag += b"\0"  # No property GUID.
        offsets = [start + match.end() for match in re.finditer(re.escape(tag), data[start:end])]
        found = [data[offset:offset + size] for offset in offsets]
        if found != before:
            raise ValueError(f"{owner}.{field}: property tag or stock values changed")
        for offset in offsets:
            result[offset:offset + size] = after
        print(f"{owner}.{field}: {len(offsets)} verified change(s)")

    def float_property(owner, field, before, after):
        replace(owner, field, "FloatProperty", [struct.pack("<f", x) for x in before],
                struct.pack("<f", after))

    spot = "FlashlightSpot"
    float_property(spot, "InnerConeAngle", [0.0], 54.0)
    float_property(spot, "OuterConeAngle", [25.0], 72.0)
    float_property(spot, "AttenuationRadius", [1500.0], 5500.0)
    float_property(spot, "LightFalloffExponent", [4.0], 2.2)
    float_property(spot, "Intensity", [1.5], 6.0)
    replace(spot, "LightColor", "StructProperty", [bytes.fromhex("ace2ffff")],
            bytes.fromhex("fffbf5ff"), "Color")
    # The stock photometric profile concentrates output into a small hotspot.
    replace(spot, "IESTexture", "ObjectProperty", [struct.pack("<i", -1140)], bytes(4))

    defaults = "Default__HumanCharacter_C"
    float_property(defaults, "FlashlightSpotIntensityDay", [0.5], 2.5)
    float_property(defaults, "FlashlightSpotIntensityNight", [1.25], 6.0)
    replace(defaults, "FlashlightColor", "StructProperty",
            [bytes.fromhex("0000803fdae2623fb0ac2c3f00007f43")],
            struct.pack("<4f", 0.96, 0.985, 1.0, 255.0), "LinearColor")

    # These serialized profile values are read again when the game changes the
    # day/night lighting and reapplies the flashlight configuration.
    for prefix, before, after in (
        ("Flashlight_Intensity_Day_", [1.0] * 3, 2.5),
        ("Flashlight_Intensity_Night_", [1.5] * 3, 6.0),
        ("Flashlight_Attenuation_", [6000.0, 5000.0, 5000.0], 7500.0),
        ("Falloff_Exponent_", [3.0] * 3, 2.2),
    ):
        field, = (name for name in names if name.startswith(prefix))
        float_property(defaults, field, before, after)
    colour, = (name for name in names if name.startswith("Flashlight_Colour_"))
    rgba = bytes.fromhex("6666663f9ca8253f4e9dbf3ea01a2f3f")
    replace(defaults, colour, "StructProperty", [rgba] * 3,
            struct.pack("<3f", 0.96, 0.985, 1.0) + rgba[12:], "LinearColor")
    return bytes(result)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("repak", type=Path)
    parser.add_argument("stock_pak", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    target = args.output / PAK_NAME
    with args.stock_pak.open("rb") as game:
        changed = patch(stock.stock_asset(game, stock.stock_index(game), ASSET))
    with TemporaryDirectory(prefix="best-mods-led-") as scratch:
        staging = Path(scratch, "source")
        unpacked = Path(scratch, "verify")
        asset_path = staging.joinpath(*ASSET.parts)
        asset_path.parent.mkdir(parents=True)
        asset_path.write_bytes(changed)
        stock.run(args.repak, "pack", staging, target, "--version", "V3", "--compression", "Zlib")
        listing = stock.run(args.repak, "list", target).decode().splitlines()
        if listing != [ASSET.as_posix()]:
            raise ValueError("Unexpected files in output PAK")
        stock.run(args.repak, "unpack", target, "--output", unpacked)
        if unpacked.joinpath(*ASSET.parts).read_bytes() != changed:
            raise ValueError("Flashlight PAK extraction did not match the patched asset")
    print(f"Verified {target.name} SHA-256 {sha256(target.read_bytes()).hexdigest()}")


if __name__ == "__main__":
    main()
