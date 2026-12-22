from __future__ import annotations

import argparse
import json
import math
import struct
from hashlib import sha256
from pathlib import Path
from inventory_layout import patch_inventory_layout

import rank_rewards
from rank_rewards import (ROLL_POOL_SIZE, SKILLS, Package, array_tag, benefit_text, fn,
                          ftext, i32, patch_ranks, skill_amount, skill_amount_text, tags)
from profession_rewards import (COMMUNITY, DAILY_INCOME_BASE, INCOME_BY_JOB, JOBS, JOB_INDEX,
                                RESOURCE_INDEX, career_amount, career_amount_text, career_variants,
                                income_text, patch_jobs, reward_text)

ASSET_ROOT = Path("StateOfDecay2/Content/GameSystems")
BUFFS = ASSET_ROOT / "Buff/CharacterBuffs.uasset"
RANGED_BUFFS = ASSET_ROOT / "Buff/RangedWeaponBuffs/CharacterBuffs"
RANGED_REWARDS = {
    "Character_Gunslinging.uasset": ("ReloadDuration", (0.85, 0.80, 0.75, 0.70, 0.65, 0.60, 0.55, 0.50)),
    "Character_Sharpshooter.uasset": ("SwayStrength", (0.666667, 0.60, 0.533333, 0.466667, 0.40, 0.333333, 0.293333, 0.266667)),
}

# Game row, expected stock value, balance baseline when a directly comparable
# published reward is available. Otherwise scale the stock reward by 30%.
REWARDS = {
    "skill_cardio_backpacking_heavyweight_perk1": (15.0, 15.0),
    "skill_cardio_backpacking_heavyweight_perk2": (15.0, None),
    "skill_cardio_powerhouse_heavyweight_perk1": (6.0, None),
    "skill_fighting_endurance_traumaseverity_perk1": (-0.25, None),
    "skill_fighting_endurance_traumaseverity_perk2": (-0.25, None),
    "skill_wits_discipline_meleedurability_perk1": (0.25, None),
    "skill_wits_discipline_rangeddurability_perk2": (0.50, None),
    "skill_wits_resourcefulness_healthgain_perk1": (0.15, None),
    "skill_wits_resourcefulness_healthgain_perk2": (0.50, None),
    "skill_wits_scouting_range_perk1": (1500.0, None),
    "skill_wits_scouting_range_perk2": (7500.0, None),
    "skill_stealth_nosearchcrashes_perk2": (-0.50, -0.50),
}
POCKET_REWARDS = {
    "skill_cardio_backpacking_itemslot_perk2": 4,
    "skill_wits_resourcefulness_itemslot_perk1": 2,
}
HUMAN_STAMINA = Path("StateOfDecay2/Content/Characters/Human/HumanStaminaComponent.uasset")
STOCK_HUMAN_STAMINA = "5d1853672d49a71c085defab7efd89147bc66e7675f4325584696bb26b4c7b6d"
SPRINT_DRAIN_PER_SECOND = 14.0


def sprint_drain_patch(original: bytes) -> bytes:
    if sha256(original).hexdigest() != STOCK_HUMAN_STAMINA:
        raise ValueError("The sprint patch requires the verified stock Steam stamina component")
    result = bytearray(original)
    # Both branches of CalculateSprintStaminaDrainRate multiply their base
    # rate by the survivor's SprintCostModifier. Keep that calculation intact.
    for offset, expected in ((0x6636, 0.0), (0x66ad, 8.0)):
        if original[offset:offset + 5] != b"\x1e" + struct.pack("<f", expected):
            raise ValueError("Unexpected sprint drain constant")
        struct.pack_into("<f", result, offset + 1, SPRINT_DRAIN_PER_SECOND)
    return bytes(result)

# FPackageFileSummary for the stock Steam build's UE4 asset package schema.
def name_map(data: bytes) -> tuple[dict[str, int], int]:
    if data[:4] != b"\xc1\x83\x2a\x9e":
        raise ValueError("Expected an Unreal asset package")
    count, position = struct.unpack_from("<ii", data, 61)
    if not 0 < count < 10_000 or not 65 < position < len(data):
        raise ValueError("Unexpected Unreal name table")
    names = {}
    for index in range(count):
        length, = struct.unpack_from("<i", data, position)
        if not 0 < length < 512:
            raise ValueError("Unexpected name encoding")
        end = position + 4 + length
        if data[end - 1] != 0:
            raise ValueError("Unterminated package name")
        name = data[position + 4:end - 1].decode("ascii")
        names[name] = index
        position = end + 4  # Cooked name hashes.
    return names, position


def buff_value_offsets(data: bytes, row: str, names: dict[str, int], start: int) -> list[int]:
    row_name = struct.pack("<ii", names[row], 0)
    value_tag = struct.pack("<6iB", names["Value"], 0, names["FloatProperty"], 0, 4, 0, 0)
    offsets = []
    row_offset = data.find(row_name, start)
    while row_offset != -1:
        tag = row_offset + 49
        if data.startswith(value_tag, tag):
            offsets.append(tag + len(value_tag))
        row_offset = data.find(row_name, row_offset + 1)
    return offsets


def reward_patch(original: bytes) -> tuple[bytes, list[str]]:
    names, start = name_map(original)
    result = bytearray(original)
    notes = []
    for row, (expected, reference) in REWARDS.items():
        offsets = buff_value_offsets(original, row, names, start)
        if len(offsets) != 1:
            raise ValueError(f"{row}: expected one float patch target, found {len(offsets)}")
        offset = offsets[0]
        stock, = struct.unpack_from("<f", original, offset)
        if not math.isclose(stock, expected, abs_tol=1e-5):
            raise ValueError(f"{row}: expected {expected}, found {stock}")
        reward = (expected if reference is None else reference) * 1.30
        struct.pack_into("<f", result, offset, reward)
        notes.append(f"{row}\t{stock:g}\t{reward:g}")
    for row, pockets in POCKET_REWARDS.items():
        offsets = buff_value_offsets(original, row, names, start)
        if len(offsets) != 1 or struct.unpack_from("<f", original, offsets[0])[0] != 1.0:
            raise ValueError(f"{row}: expected one stock pocket upgrade")
        struct.pack_into("<f", result, offsets[0], pockets)
        notes.append(f"{row}\t1\t{pockets}")
    return bytes(result), notes


def ranged_patch(original: bytes, property_name: str, expected: tuple[float, ...]) -> tuple[bytes, list[str]]:
    names, start = name_map(original)
    structure = struct.pack("<4i", names[property_name], 0, names["StructProperty"], 0)
    value_tag = struct.pack("<6iB", names["Value"], 0, names["FloatProperty"], 0, 4, 0, 0)
    offsets = []
    cursor = original.find(structure, start)
    while cursor != -1:
        size, = struct.unpack_from("<i", original, cursor + 16)
        if 1 <= size <= 256:
            value = original.find(value_tag, cursor + 24, cursor + 48 + size)
            if value != -1:
                offset = value + len(value_tag)
                multiplier, = struct.unpack_from("<f", original, offset)
                if 0 < multiplier < 1:
                    offsets.append((offset, multiplier))
        cursor = original.find(structure, cursor + 1)
    if len(offsets) != len(expected) or not all(
        math.isclose(value, base, abs_tol=1e-5) for (_, value), base in zip(offsets, expected)
    ):
        raise ValueError(f"{property_name}: unexpected rank progression")
    result = bytearray(original)
    notes = []
    for rank, (offset, stock) in enumerate(offsets):
        reward = 1.0 - (1.0 - stock) * 1.30
        struct.pack_into("<f", result, offset, reward)
        notes.append(f"{property_name} rank {rank}\t{stock:g}\t{reward:g}")
    return bytes(result), notes


def write_asset(output: Path, relative: Path, contents: bytes) -> None:
    target = output / relative
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_bytes(contents)


def recycling_patch(original: bytes) -> bytes:
    asset = Package(original)
    payload = asset.data[asset.offset:asset.end]
    signature = fn(asset.name("BaseCommunityBuffs")) + fn(asset.name("StructProperty"))
    start = payload.index(signature)
    size = i32(payload, start + 16)
    parts = fn(asset.name("dlc4_skill_recycling_partsincome"))
    materials = fn(asset.name("dlc4_skill_recycling_matsincome"))
    end = start + 49 + size
    if i32(payload, start + 82) != 2 or payload[start + 86:end - 8] != materials + parts:
        raise ValueError("Unexpected stock Recycling rewards")
    value = array_tag(asset, "Buffs", "NameProperty", struct.pack("<i", 1) + parts) + fn(asset.name("None"))
    replacement = signature + struct.pack("<i", len(value)) + payload[start + 20:start + 49] + value
    payload = payload[:start] + replacement + payload[end:]
    signature = fn(asset.name("Description")) + fn(asset.name("TextProperty"))
    start = payload.index(signature)
    end = start + 25 + i32(payload, start + 16)
    description = ftext("RecyclingDescription", 0, 0,
                        "<p>Finding use from your refuse.</p><p>{COLOR:yellow}Provides additional parts.{/COLOR}</p>")
    payload = payload[:start + 16] + struct.pack("<iiB", len(description), 0, 0) + description + payload[end:]
    return asset.finish(payload)


def compact_range(low: str, high: str) -> str:
    for unit in ("%", " m"):
        if low.endswith(unit) and high.endswith(unit):
            low = low[:-len(unit)]
            high = high[:-len(unit)]
            break
    else:
        unit = ""
    return f"[{low.lstrip('+')}–{high.lstrip('+')}{unit}]"


def roll_ranges(label: str, path: str) -> list[str]:
    if label in JOBS:
        variants = career_variants(label)
        bounds = {}
        for perk in dict(variants):
            amounts = [career_amount(perk, rank, strength) for rank in range(1, 8)
                       for effect, strength in variants if effect == perk]
            bounds[perk] = compact_range(career_amount_text(perk, min(amounts)),
                                         career_amount_text(perk, max(amounts)))
        return [bounds[perk] for perk, _ in variants]
    ranges = []
    for item, (key, base, unit) in enumerate(SKILLS[path]):
        amounts = [skill_amount(key, base, unit, rank, option) for rank in range(1, 8)
                   for option in range(item * 3, item * 3 + 3)]
        low = skill_amount_text(path, item, min(amounts))
        high = skill_amount_text(path, item, max(amounts))
        ranges.extend([compact_range(low, high)] * 3)
    return ranges


def free_sprint_rank(asset: Package) -> int:
    key = "skill_cardio_marathon_perk2"
    if key not in asset.names:
        return 0
    reward = fn(asset.name(key))
    payload = asset.data[asset.offset:asset.end]
    for pos, size, rank in tags(asset, "LevelBuffs", "StructProperty", payload):
        level = payload[pos + 49:pos + 49 + size]
        for offset in range(37, len(level) - 8, 8):
            if level[offset:offset + 8] == reward:
                return rank
    return 0


def write_preview_header(output: Path, skills: dict[str, bytes]) -> None:
    core = {Path(path).stem.removesuffix("Definition"): (index, path)
            for index, path in enumerate(SKILLS, len(JOBS))}
    by_id = {}
    for path, data in skills.items():
        asset = Package(data)
        signature = fn(asset.name("ID")) + fn(asset.name("NameProperty"))
        at = data.index(signature, asset.offset)
        name = list(asset.names)[i32(data, at + 25)]
        if name in by_id:
            raise ValueError(f"Duplicate skill ID {name}")
        by_id[name] = (Path(path).stem.removesuffix("Definition"), free_sprint_rank(asset))
    lines = ["static const RewardPreview reward_previews[] = {"]
    for name, (label, sprint_rank) in sorted(by_id.items()):
        group = JOB_INDEX[label] if label in JOB_INDEX else core[label][0]
        if label in JOBS:
            resource, _ = INCOME_BY_JOB[label]
            number = DAILY_INCOME_BASE + RESOURCE_INDEX[resource] * 64 + group
            title = "L" + json.dumps(income_text(label))
        else:
            number, title = 0, "NULL"
        lines.append(f"    {{{json.dumps(name)}, {group}, {number}, {title}, {sprint_rank}, {{")
        for rank in range(1, 8):
            if label in JOBS:
                buffs = [("Community: " if perk in COMMUNITY else "") + reward_text(perk, rank, strength)
                         for perk, strength in career_variants(label)]
            else:
                _, path = core[label]
                buffs = []
                for option in range(ROLL_POOL_SIZE):
                    item = option // 3
                    key, initial, unit = SKILLS[path][item]
                    value = skill_amount(key, initial, unit, rank, option)
                    buffs.append(benefit_text(path, item, value))
            lines.append("        {" + ", ".join("L" + json.dumps(b) for b in buffs) + "},")
        path = core[label][1] if label in core else ""
        lines.append("    }, {" + ", ".join("L" + json.dumps(value) for value in roll_ranges(label, path)) + "}},")
    lines.append("};")
    output.write_text("\n".join(lines) + "\n", encoding="ascii")
    output.with_name("RewardGroups.h").write_text(
        f"enum {{ PROFESSION_GROUPS = {len(JOBS)}, REWARD_GROUPS = {len(JOBS) + len(SKILLS)}, "
        f"ROLL_POOL_SIZE = {ROLL_POOL_SIZE} }};\n", encoding="ascii")


def main() -> None:
    parser = argparse.ArgumentParser(description="Build BEST MODS specialization rewards from a stock Steam asset.")
    parser.add_argument("stock", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--preview-header", type=Path)
    parser.add_argument("--character-widget", type=Path, required=True)
    parser.add_argument("--human-stamina", type=Path, required=True)
    parser.add_argument("--max-perk-percent", type=int, metavar="PERCENT",
                        default=round(rank_rewards.MAX_PERCENTAGE * 100),
                        help="cap RPG percentage rewards in both directions (default: %(default)s)")
    args = parser.parse_args()
    if not 0 <= args.max_perk_percent <= 100:
        parser.error("--max-perk-percent must be between 0 and 100")
    rank_rewards.MAX_PERCENTAGE = args.max_perk_percent / 100
    original = (args.stock / BUFFS).read_bytes()
    patched, notes = reward_patch(original)
    skill_dir = args.stock / ASSET_ROOT / "Skills"
    patched, skills = patch_ranks(skill_dir, patched)
    community_path = ASSET_ROOT / "Buff/CommunityStatBuffsData.uasset"
    community = (args.stock / community_path).read_bytes()
    patched, community = patch_jobs(skill_dir, patched, community, skills)
    write_asset(args.output, BUFFS, patched)
    write_asset(args.output, community_path, community)
    recycling = "QuirkSkills/RecyclingDefinition.uasset"
    skills[recycling] = recycling_patch(skills[recycling])
    for name, definition in skills.items():
        write_asset(args.output, ASSET_ROOT / "Skills" / name, definition)
    write_asset(args.output, Path("StateOfDecay2/Content/Art/UI/character.uasset"),
                patch_inventory_layout(args.character_widget.read_bytes()))
    write_asset(args.output, HUMAN_STAMINA, sprint_drain_patch(args.human_stamina.read_bytes()))
    for name, (property_name, expected) in RANGED_REWARDS.items():
        relative = RANGED_BUFFS / name
        modified, ranged_notes = ranged_patch((args.stock / relative).read_bytes(), property_name, expected)
        write_asset(args.output, relative, modified)
        notes.extend(ranged_notes)
    if args.preview_header is not None:
        write_preview_header(args.preview_header, skills)
    print("\n".join(notes))


if __name__ == "__main__":
    main()
