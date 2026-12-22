"""Build the powered base and facility lighting PAK from the Steam cook."""

import argparse
from collections import Counter
from dataclasses import dataclass
from hashlib import sha256
import importlib.util
import math
from pathlib import Path, PurePosixPath
import re
import struct
from tempfile import TemporaryDirectory


PAK_NAME = "BEST MODS - Better Home Light with electricity_P.pak"
FIXTURE_ROOT = PurePosixPath("StateOfDecay2/Content/Art/Prefabs/Facilities/Interactives")
BASE_ROOT = PurePosixPath("StateOfDecay2/Content/Art/Prefabs/Bases")
FACILITY_ROOT = FIXTURE_ROOT.parent
VOGEL_HOUSE = BASE_ROOT / "Player_Base_Suburban_Home_02_prefab.uasset"
HEARTLAND_HOME = BASE_ROOT / "Trumbull_Base_Jurassic_prefab.uasset"
DAYBREAK_LIGHTS = PurePosixPath(
    "StateOfDecay2/Content/maps/Daybreak/Slay_The_Course/Sky_Map/slay_the_course_sky.umap"
)
reader_path = Path(__file__).resolve().parent.parent / (
    "BEST MODS - Vehicle Capacity and Damage Indicators/build.py"
)
reader_spec = importlib.util.spec_from_file_location("sod2_stock_pak", reader_path)
stock = importlib.util.module_from_spec(reader_spec)
reader_spec.loader.exec_module(stock)


@dataclass(frozen=True)
class LightProfile:
    indirect: float
    direct: float
    radius: float
    emission: float
    kelvin: float | None


ROOM = LightProfile(3.1, 2.7, 2.10, 1.35, 4650)
LAMP = LightProfile(2.9, 2.25, 1.95, 1.30, 4300)
EXTERIOR = LightProfile(6.0, 7.5, 2.30, 2.10, 5050)
STRING = LightProfile(3.4, 3.0, 1.60, 1.55, 3950)
COLORED = LightProfile(1.32, 1.28, 1.14, 1.25, None)
PLACED_INDOOR = LightProfile(3.2, 3.0, 2.35, 1.35, None)
PLACED_OUTDOOR = LightProfile(6.0, 7.0, 2.35, 2.10, None)


def fixture_scope(path):
    if not path.is_relative_to(FIXTURE_ROOT) or path.suffix != ".uasset":
        return None
    family = path.relative_to(FIXTURE_ROOT).parts[0]
    name = path.stem.lower()
    if name.startswith("baselistener_") and family == "BaseLights":
        if "poweron" in name or any(word in name for word in ("flourescent", "light_industrial", "worklight")):
            return "base"
    if name.startswith("listener_") and family == "PowerLight":
        if "poweron" in name or any(word in name for word in ("flourescent", "light_industrial", "worklight")):
            return "facility"
    return None


def profile_for(name):
    name = name.lower()
    if any(word in name for word in ("neon", "exitsign", "bluebulb", "greenbulb", "redbulb", "cameras")):
        return COLORED
    if "stringlights" in name:
        return STRING
    if any(word in name for word in ("stadium", "parking", "streetlight", "mounted", "sconce", "globe_ornate")):
        return EXTERIOR
    if any(word in name for word in ("desklamp", "tablelamp", "floorlamp")):
        return LAMP
    return ROOM


def export_ranges(data, names):
    summary = data.index(b"\x05\0\0\0None\0")
    count, table = struct.unpack_from("<2i", data, summary + 29)
    depends, = struct.unpack_from("<i", data, summary + 45)
    if not 0 < table < depends < len(data) or (depends - table) != 72 * count:
        raise ValueError("Unexpected export map in light blueprint")
    for entry in range(table, depends, 72):
        name, number, _, size, offset = struct.unpack_from("<5i", data, entry + 12)
        if number == 0:
            if not 0 <= name < len(names) or not depends <= offset <= offset + size <= len(data) - 4:
                raise ValueError("Unexpected export boundary in light blueprint")
            yield names[name], offset, offset + size


def field_offsets(source, start, end, names, field, kind, struct_name=None, size=4):
    if field not in names or kind not in names or (struct_name and struct_name not in names):
        return []
    header = struct.pack("<6i", names[field], 0, names[kind], 0, size, 0)
    if struct_name:
        header += struct.pack("<2i", names[struct_name], 0) + bytes(16)
    header += b"\0"
    pattern = re.compile(re.escape(header))
    matches = [match.end() for match in pattern.finditer(source, start, end-size)]
    if len(matches) > 1:
        raise ValueError(f"Unexpected duplicate {field} in one export")
    return matches


def boost(value, factor, cap):
    # Preserve deliberate zeroes, and avoid lowering an unusually strong stock fixture.
    return max(value, min(value * factor, cap)) if value > 0 else value


def light_factors(profile):
    return {
        "EmissiveMaterialPower": (profile.emission, 110),
        "MaterialPower": (profile.emission, 110),
        "EnlightenLightIntensity": (profile.indirect, 2400),
        "EnlightenLightRadius": (profile.radius, 9500),
        "PointLightIntensity": (profile.direct, 8000),
        "PointLightRadius": (profile.radius, 1800),
        "SpotLightIntensity": (profile.direct, 24000),
        "SpotLightRadius": (profile.radius, 6700),
    }


def patch_float(data, changed, offset, field, factor, cap, dimmer=1.0):
    previous, = struct.unpack_from("<f", data, offset)
    if not math.isfinite(previous) or not 0 <= previous <= 10000000:
        raise ValueError(f"Unexpected {field} value {previous}")
    updated = boost(previous, factor, cap)*dimmer
    if updated == previous:
        return False
    struct.pack_into("<f", changed, offset, updated)
    return True


def import_names(data, names):
    summary = data.index(b"\x05\0\0\0None\0")
    _, exports, count, table = struct.unpack_from("<4i", data, summary + 29)
    if not 0 < table <= exports <= len(data) or exports-table != count*28:
        raise ValueError("Unexpected import map in lighting package")
    return [names[struct.unpack_from("<i", data, offset+20)[0]]
            for offset in range(table, exports, 28)]


def light_position(data, ids, start, stop, tag):
    if not tag:
        return None
    offset = data.rfind(tag, max(start,stop-640), stop)
    if offset<0 or offset+49>stop:
        return None
    size, index, struct_id, number = struct.unpack_from("<4i",data,offset+16)
    payload = offset+49
    if index or struct_id!=ids["Transform"] or number or data[offset+48]!=0 or not 0<size<=stop-payload:
        return None
    found = field_offsets(data,payload,payload+size,ids,"Translation","StructProperty","Vector",12)
    if not found:
        return None
    position = struct.unpack_from("<3f",data,found[0])
    return position if all(math.isfinite(axis) for axis in position) else None


def overlap_dimmer(index, positions):
    position = positions[index]
    if position is None:
        return 1.0
    x,y,z = position
    overlap = 0.0
    for other_index, other in enumerate(positions):
        if other_index==index or other is None:
            continue
        ox,oy,oz = other
        # Prefab coordinates are in centimeters. Weight nearby sources smoothly
        # and reject fixtures on a different floor by using a shorter Z range.
        distance = ((x-ox)**2+(y-oy)**2)/650**2+(z-oz)**2/280**2
        overlap += max(0.0, 1.0-distance)
    return max(0.38, 1.0/(1.0+0.9*max(0.0,overlap-0.55)))


def patch_placements(data, path, facility_listeners):
    names, _ = stock.asset_names(data)
    ids = {name: index for index, name in enumerate(names)}
    markers = {}
    required = ("PowerRequirement", "ByteProperty", "ELightPowerRequirement",
                "ELightPowerRequirement::OnlyActiveWhenPowered", "FloatProperty")
    if all(name in ids for name in required):
        power, byte, enum, powered, _ = (ids[name] for name in required)
        marker = struct.pack("<8iB2i", power, 0, byte, 0, 8, 0, enum, 0, 0, powered, 0)
        markers[marker] = None
    imports = import_names(data, names) if "ObjectProperty" in ids else []
    class_tag = None
    if "Class" in ids and imports:
        class_tag = struct.pack("<6iB", ids["Class"], 0, ids["ObjectProperty"], 0, 4, 0, 0)
    if "FacilityEventListenerClass" in ids and imports:
        for index, name in enumerate(imports):
            if name.casefold() not in facility_listeners:
                continue
            marker = struct.pack("<6iBi", ids["FacilityEventListenerClass"], 0, ids["ObjectProperty"],
                                 0, 4, 0, 0, -index-1)
            markers[marker] = profile_for(name)
    if not markers:
        return data, 0, Counter()
    search = re.compile(b"|".join(re.escape(marker) for marker in markers))
    transform_tag = None
    if "Transform" in ids and "StructProperty" in ids:
        transform_tag = struct.pack("<4i",ids["Transform"],0,ids["StructProperty"],0)
    changed = bytearray(data)
    edits = Counter()
    count = 0
    for owner, start, end in export_ranges(data, names):
        if owner.casefold() != path.stem.casefold():
            continue
        matches = list(search.finditer(data, start, end))
        positions = [light_position(data,ids,start,match.start(),transform_tag) for match in matches]
        for index, match in enumerate(matches):
            profile = markers[match.group()]
            if profile is None:
                # Automatic placements identify their light class just before
                # their time and power requirements. Preserve outdoor profiles.
                profile = PLACED_INDOOR
                if class_tag:
                    tag = data.rfind(class_tag,max(start,match.start()-256),match.start())
                    if tag>=0 and tag+len(class_tag)+4<=match.start():
                        ref, = struct.unpack_from("<i",data,tag+len(class_tag))
                        if -len(imports)<=ref<0:
                            fixture = imports[-ref-1]
                            if fixture.startswith("BaseListener_") and profile_for(fixture) in (EXTERIOR,STRING,COLORED):
                                profile = PLACED_OUTDOOR
            factors = light_factors(profile)
            dimmer = 1.0
            if profile in (PLACED_INDOOR, ROOM, LAMP):
                dimmer = overlap_dimmer(index, positions)
            cursor = match.end()
            edits_for_light = 0
            # The prefab embeds tagged per-placement overrides after the power
            # requirement. Stop at the end of that record, before the next light.
            while cursor+8 <= end:
                field_id, number = struct.unpack_from("<2i", data, cursor)
                if not 0 <= field_id < len(names) or number != 0:
                    raise ValueError(f"Invalid light override tag in {path} at {cursor:#x}")
                field = names[field_id]
                if field == "None":
                    break
                kind_id, number, size, array_index = struct.unpack_from("<4i", data, cursor+8)
                if not 0 <= kind_id < len(names) or number != 0 or size < 0 or array_index != 0:
                    raise ValueError(f"Invalid light override type in {path} at {cursor:#x}")
                kind = names[kind_id]
                extras = {"BoolProperty": 1, "ByteProperty": 8, "StructProperty": 24,
                          "ArrayProperty": 8, "EnumProperty": 8}.get(kind, 0)
                guid = cursor+24+extras
                if guid >= end or data[guid] not in (0, 1):
                    raise ValueError(f"Invalid light override GUID in {path} at {cursor:#x}")
                payload = guid+1+16*data[guid]
                cursor = payload+size
                if cursor > end:
                    raise ValueError(f"Light override exceeds its export in {path}")
                if field in factors and kind == "FloatProperty" and size == 4:
                    field_dimmer = dimmer if not field.endswith("Radius") else 1.0
                    if patch_float(data, changed, payload, field, *factors[field],field_dimmer):
                        edits[field] += 1
                        edits_for_light += 1
            count += bool(edits_for_light)
    return bytes(changed), count, edits


def patch_daybreak(data):
    names, _ = stock.asset_names(data)
    ids = {name: index for index, name in enumerate(names)}
    imports = import_names(data, names)
    summary = data.index(b"\x05\0\0\0None\0")
    count, table = struct.unpack_from("<2i", data, summary+29)
    records = [struct.unpack_from("<8i", data, offset)
               for offset in range(table, table+count*72, 72)]
    changed = bytearray(data)
    fixtures = 0
    for kind, _, parent, _, _, _, size, start in records:
        if kind >= 0 or imports[-kind-1] != "SpotLightComponent" or parent <= 0:
            continue
        owner = names[records[parent-1][3]]
        if not owner.startswith(("SpotLight_base", "SpotLight_fence_out",
                                 "SpotLight_flood_base", "SpotLight_sign_down")):
            continue
        end = start+size
        if not 0 < start < end < len(data):
            raise ValueError(f"Invalid Daybreak fixture bounds for {owner}")
        for field, multiplier, cap in (("Intensity", 7.5, 52000), ("AttenuationRadius", 2.2, 4000)):
            for offset in field_offsets(data, start, end, ids, field, "FloatProperty"):
                patch_float(data, changed, offset, f"{owner}.{field}", multiplier, cap)
        for offset in field_offsets(data, start, end, ids, "LightColor", "StructProperty", "Color"):
            changed[offset:offset+3] = b"\xff\xf9\xf1"
        fixtures += 1
    if fixtures != 12:
        raise ValueError(f"Expected 12 named Daybreak spotlights, found {fixtures}")
    return bytes(changed), fixtures


def patch_fixture(data, path, scope):
    names, _ = stock.asset_names(data)
    if scope == "base":
        if "Default__AutomaticLight" not in names or "ELightPowerRequirement::OnlyActiveWhenUnpowered" in names:
            raise ValueError(f"{path} is not a stock powered automatic light")
    elif "Default__FacilityEventListener" not in names or "PowerEventReceived" not in names:
        raise ValueError(f"{path} is not a stock facility power listener")

    name_ids = {name: index for index, name in enumerate(names)}
    profile = profile_for(path.stem)
    changed = bytearray(data)
    changed_fields = Counter()
    default_changes = 0
    default_name = f"Default__{path.stem}_C".casefold()

    for owner, start, end in export_ranges(data, names):
        is_default = owner.casefold() == default_name
        is_light_component = owner.endswith("_GEN_VARIABLE") and any(
            word in owner.lower() for word in ("pointlight", "spotlight", "enlightenlight", "filllight")
        )
        if not is_default and not is_light_component:
            continue
        is_indirect = owner.startswith(("EnlightenLight", "FillLight"))
        factors = light_factors(profile) if is_default else {
            "Intensity": (profile.indirect, 2400) if is_indirect else (profile.direct, 24000),
            "AttenuationRadius": (profile.radius, 9500),
        }
        for field, (factor, cap) in factors.items():
            for offset in field_offsets(data, start, end, name_ids, field, "FloatProperty"):
                if patch_float(data, changed, offset, f"{owner}.{field}", factor, cap):
                    changed_fields[field] += 1
                    default_changes += int(is_default)

        if is_light_component and profile.kelvin is not None:
            for offset in field_offsets(data, start, end, name_ids, "Temperature", "FloatProperty"):
                previous, = struct.unpack_from("<f", data, offset)
                if not 1000 <= previous <= 15000:
                    raise ValueError(f"Unexpected {owner}.Temperature value {previous}")
                struct.pack_into("<f", changed, offset, profile.kelvin)
                changed_fields["Temperature"] += 1
            for offset in field_offsets(data, start, end, name_ids, "LightColor", "StructProperty", "Color"):
                # FColor is stored BGRA. Preserve the stock alpha channel.
                changed[offset:offset + 3] = b"\xff\xfa\xf2"
                changed_fields["LightColor"] += 1

    if not default_changes or len(data) != len(changed):
        raise ValueError(f"Missing powered defaults in {path}")
    return bytes(changed), changed_fields


def build(repak, game_pak, output):
    paths = [PurePosixPath(name) for name in stock.run(repak, "list", game_pak).decode().splitlines()]
    fixtures = {path: scope for path in paths if (scope := fixture_scope(path))}
    facility_listeners = {f"{path.stem}_C".casefold() for path, scope in fixtures.items()
                          if scope == "facility"}
    scopes = Counter(fixtures.values())
    if scopes["base"] < 40 or scopes["facility"] < 9:
        raise ValueError(f"Incomplete powered fixture selection: {scopes}")

    output.mkdir(parents=True, exist_ok=True)
    target = output / PAK_NAME
    with TemporaryDirectory(prefix="best-mods-home-light-") as scratch, game_pak.open("rb") as game:
        staging = Path(scratch, "input")
        unpacked = Path(scratch, "verified")
        index = stock.stock_index(game)
        edits = Counter()
        for path, scope in fixtures.items():
            original = stock.stock_asset(game, index, path)
            patched, fields = patch_fixture(original, path, scope)
            edits.update(fields)
            destination = staging.joinpath(*path.parts)
            destination.parent.mkdir(parents=True, exist_ok=True)
            destination.write_bytes(patched)
        placements = {}
        for path in paths:
            if path.suffix != ".uasset":
                continue
            if not path.is_relative_to(BASE_ROOT) and not (
                path.is_relative_to(FACILITY_ROOT) and not path.is_relative_to(FIXTURE_ROOT)
                and "prefab" in path.stem.lower()
            ):
                continue
            original = stock.stock_asset(game, index, path)
            patched, count, fields = patch_placements(original, path, facility_listeners)
            if not count:
                continue
            placements[path] = count
            edits.update(fields)
            destination = staging.joinpath(*path.parts)
            destination.parent.mkdir(parents=True, exist_ok=True)
            destination.write_bytes(patched)
        if placements.get(VOGEL_HOUSE, 0) < 15:
            raise ValueError(f"Expected powered placements in {VOGEL_HOUSE}")
        if not placements.get(HEARTLAND_HOME):
            raise ValueError("Expected powered placements for Heartland's Jurassic Junction")
        with game_pak.with_name("pakchunk004900-WindowsNoEditor.pak").open("rb") as daybreak:
            data, daybreak_count = patch_daybreak(stock.stock_asset(daybreak, stock.stock_index(daybreak), DAYBREAK_LIGHTS))
        destination = staging.joinpath(*DAYBREAK_LIGHTS.parts)
        destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_bytes(data)
        stock.run(repak, "pack", staging, target, "--version", "V3", "--compression", "Zlib")
        packed_paths = {PurePosixPath(name) for name in stock.run(repak, "list", target).decode().splitlines()}
        if packed_paths != set(fixtures) | set(placements) | {DAYBREAK_LIGHTS}:
            raise ValueError("Unexpected fixture paths in the release PAK")
        stock.run(repak, "unpack", target, "--output", unpacked)
        for path in packed_paths:
            if unpacked.joinpath(*path.parts).read_bytes() != staging.joinpath(*path.parts).read_bytes():
                raise ValueError(f"Archive verification failed for {path}")
    print(f"Verified {scopes['base']} base and {scopes['facility']} facility fixture definitions.")
    print(f"Verified {sum(placements.values())} powered placements in {len(placements)} base and facility prefabs, "
          f"including {placements[VOGEL_HOUSE]} at Vogel House and {placements[HEARTLAND_HOME]} at Jurassic Junction.")
    print(f"Verified {daybreak_count} Daybreak arena spotlights.")
    print(f"Patched {sum(edits.values())} lighting values: {dict(edits)}")
    print(f"SHA-256 {sha256(target.read_bytes()).hexdigest()}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("repak", type=Path)
    parser.add_argument("stock_pak", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    build(args.repak, args.stock_pak, args.output)
