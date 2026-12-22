"""Add cumulative rank rewards to cooked SoD2 skill definitions."""
from __future__ import annotations

import struct
from pathlib import Path
from specialty_rewards import additional_pools

ROLL_START = 0x7000
ROLL_POOL_SIZE = 21
MAX_PERCENTAGE = 0.35
STAMINA_BALANCE = 0.70
BASE_VITAL_POINTS = 100.0
STAMINA_COST_KEYS = {
    "skill_cardio_marathon_sprintcost_perk1", "skill_cardio_acrobatics_dodgecost_perk1",
    "skill_cardio_acrobatics_traversalcost_perk1", "skill_fighting_closecombat_meleecost_perk1",
    "skill_cardio_powerhouse_finishercost_perk1", "skill_cardio_powerhouse_grapplecost_perk1",
}
STAMINA_AMOUNT_KEYS = {"stamina_bonus_minor", "skill_wits_discipline_stamina_perk1"}


def reward_number(group: int, rank: int, option: int) -> int:
    return ROLL_START + group * 256 + rank * 32 + option


def core_strength(option: int) -> float:
    return (0.80, 1.00, 1.20)[option % 3]

# Each tuple selects a verified stock stat template and assigns an initial bonus.
# Units control later-rank growth. Flat and step values grow proportionally.
CARDIO = (
    ("skill_cardio_marathon_sprintcost_perk1", -.08, "pct"),
    ("skill_cardio_acrobatics_dodgecost_perk1", -.08, "pct"),
    ("skill_cardio_acrobatics_traversalcost_perk1", -.08, "pct"),
    ("fatigue_rate_reduce_minor", -.08, "pct"),
    ("hero_lightweight_bonus", 3, "flat"),
    ("hero_heavyweight_bonus_minor", 3, "flat"),
    ("stamina_bonus_minor", 5, "flat"),
)
WITS = (
    ("dlc4_skill_shopping_searchspeed", .08, "pct"),
    ("skill_stealth_nosearchcrashes_perk2", -.08, "pct"),
    ("skill_stealth_perk1", -.08, "pct"),
    ("skill_wits_scouting_range_perk1", 800, "flat"),
    ("health_bonus_minor", 5, "flat"),
    ("hero_lightweight_bonus", 3, "flat"),
    ("skill_wits_discipline_stamina_perk1", 3, "flat"),
)
FIGHTING = (
    ("skill_fighting_closecombat_meleecost_perk1", -.08, "pct"),
    ("skill_fighting_endurance_traumaseverity_perk1", -.08, "pct"),
    ("health_bonus_minor", 5, "flat"),
    ("skill_cardio_powerhouse_finishercost_perk1", -.08, "pct"),
    ("skill_cardio_powerhouse_grapplecost_perk1", -.08, "pct"),
    ("skill_wits_discipline_stamina_gain_melee_kill_perk1", 3, "flat"),
    ("skill_wits_discipline_meleedurability_perk1", .08, "pct"),
)
SHOOTING = (
    ("hero_durability_ranged_increase", .08, "pct"),
    ("greenzone_entirecommunity_GunNoiseLoudnessModifier", -.08, "pct"),
    ("skill_shooting_rate_increase_minor", .08, "pct"),
    ("skill_wits_scouting_range_perk1", 800, "flat"),
    ("hero_lightweight_bonus", 3, "flat"),
    ("hero_heavyweight_bonus_minor", 3, "flat"),
    ("stamina_bonus_minor", 5, "flat"),
)
SCAVENGING = (
    ("dlc4_skill_shopping_searchspeed", .05, "step"),
    ("skill_stealth_nosearchcrashes_perk2", -.06, "step"),
    ("skill_wits_scouting_range_perk1", 450, "flat"),
    ("hero_durability_ranged_increase", .06, "step"),
    ("hero_lightweight_bonus", 2, "flat"),
    ("hero_heavyweight_bonus_minor", 2, "flat"),
    ("skill_stealth_perk1", -.04, "step"),
)
MECHANICS = (
    ("skill_mechanics_automechanics_fuelefficiency_onestar", .08, "pct"),
    ("skill_mechanics_automechanics_impact_onestar", .08, "pct"),
    ("skill_mechanics_automechanics_loudness_onestar", .08, "pct"),
    ("hero_heavyweight_bonus_minor", 3, "flat"),
    ("skill_wits_discipline_meleedurability_perk1", .08, "pct"),
    ("hero_durability_ranged_increase", .08, "pct"),
    ("hero_lightweight_bonus", 5, "flat"),
)
SKILLS = {
    "CardioDefinition.uasset": CARDIO,
    "WitsDefinition.uasset": WITS,
    "FightingDefinition.uasset": FIGHTING,
    "ShootingDefinition.uasset": SHOOTING,
    "WitsSpecialties/HL_ScavengingDefinition.uasset": SCAVENGING,
}
LABELS = {
    "CardioDefinition.uasset": ("Sprint Stamina Cost", "Dodge Stamina Cost", "Climb Stamina Cost",
                                "Fatigue Severity", "Light Carrying Capacity", "Heavy Carrying Capacity", "Max Stamina"),
    "WitsDefinition.uasset": ("Search Speed", "Search Crash Chance", "Enemy Sight Range",
                              "Enemy Detection Range", "Max Health", "Light Carrying Capacity", "Max Stamina"),
    "FightingDefinition.uasset": ("Melee Stamina Cost", "Trauma Severity", "Max Health", "Finisher Stamina Cost",
                                  "Grapple Stamina Cost", "Stamina on Melee Kill", "Melee Weapon Durability"),
    "ShootingDefinition.uasset": ("Ranged Weapon Durability", "Gun Noise", "Shooting XP Gain",
                                  "Enemy Detection Range", "Light Carrying Capacity", "Heavy Carrying Capacity", "Max Stamina"),
    "WitsSpecialties/HL_ScavengingDefinition.uasset": (
        "Search Speed", "Search Crash Chance", "Enemy Detection Range",
        "Ranged Weapon Durability", "Light Carrying Capacity", "Heavy Carrying Capacity", "Enemy Sight Range"),
    "CommunitySkills/MechanicsDefinition.uasset": ("Vehicle Fuel Efficiency", "Vehicle Impact Resistance", "Vehicle Noise Reduction",
                                                  "Heavy Carrying Capacity", "Melee Weapon Durability",
                                                  "Ranged Weapon Durability", "Light Carrying Capacity"),
}
for path, pool in additional_pools():
    LABELS[path] = tuple(label for label, *_ in pool)
    SKILLS[path] = tuple((template_key, amount, unit) for _, template_key, amount, unit in pool)


def fn(index: int, number: int = 0) -> bytes:
    return struct.pack("<ii", index, number)


def i32(data: bytes, offset: int) -> int:
    return struct.unpack_from("<i", data, offset)[0]


class Package:
    def __init__(self, data: bytes):
        if data[:4] != b"\xc1\x83\x2a\x9e" or i32(data, 77) != 1:
            raise ValueError("Expected the stock single-export UE4 package")
        self.data = data
        self.export = i32(data, 81)
        size, self.offset = struct.unpack_from("<ii", data, self.export + 24)
        self.end = self.offset + size
        if self.end != len(data) - 4 or self.offset != i32(data, 44) or data[-4:] != data[:4]:
            raise ValueError("Unexpected stock package export boundary")
        self.names = {}
        self.records = {}
        self.additions = bytearray()
        count, cursor = struct.unpack_from("<ii", data, 61)
        for index in range(count):
            width = i32(data, cursor)
            if not 1 <= width < 512 or data[cursor + width + 3] != 0:
                raise ValueError("Unexpected stock FName encoding")
            name = data[cursor + 4:cursor + 3 + width].decode("ascii")
            self.names[name] = index
            self.records[name] = data[cursor:cursor + 8 + width]
            cursor += width + 8
        self.name_end = cursor
        if cursor != i32(data, 89):
            raise ValueError("Unexpected stock import map boundary")

    def name(self, name: str, donor: Package | None = None) -> int:
        if name not in self.names:
            if donor is None:
                raise ValueError(f"Missing stock name {name}")
            self.names[name] = len(self.names)
            self.additions.extend(donor.records[name])
        return self.names[name]

    def finish(self, payload: bytes) -> bytes:
        shift = len(self.additions)
        header = bytearray(self.data[:self.offset])
        if shift:
            struct.pack_into("<i", header, 61, len(self.names))
            for field in (44, 81, 89, 93, 101, 185):
                old = i32(header, field)
                if self.name_end <= old <= self.offset:
                    struct.pack_into("<i", header, field, old + shift)
        delta = len(payload) - (self.end - self.offset)
        if i32(header, 189) == self.end:
            struct.pack_into("<i", header, 189, self.end + shift + delta)
        elif i32(header, 189) != 0:
            raise ValueError("Unexpected bulk data position")
        struct.pack_into("<ii", header, self.export + 24, len(payload), self.offset + shift)
        return bytes(header[:self.name_end] + self.additions + header[self.name_end:]) + payload + self.data[-4:]


def template(package: Package, key: str) -> bytes:
    data = package.data
    target = fn(package.name(key))
    stat = fn(package.name("StatType")) + fn(package.name("ByteProperty"))
    value = fn(package.name("Value")) + fn(package.name("FloatProperty")) + struct.pack("<iiB", 4, 0, 0)
    candidates = []
    cursor = data.find(target + stat, package.offset)
    while cursor != -1:
        if data.startswith(value, cursor + 49):
            candidates.append(cursor)
        cursor = data.find(target + stat, cursor + 1)
    if len(candidates) != 1:
        raise ValueError(f"{key}: expected a unique buff row, found {len(candidates)}")
    row = candidates[0]
    after_value = row + 78
    first_type = fn(package.name("TextProperty"))
    if not data.startswith(first_type, after_value + 8):
        raise ValueError(f"{key}: unexpected buff text type")
    text_size = i32(data, after_value + 16)
    tail = after_value + 25 + text_size
    end = tail + 29 + 8
    if not data.startswith(fn(package.name("None")), end - 8):
        raise ValueError(f"{key}: missing expected buff row terminator")
    return data[row:end]


def build_row(package: Package, row: bytes, rank_id: int, magnitude: float) -> bytes:
    result = bytearray(row)
    struct.pack_into("<i", result, 4, rank_id)
    struct.pack_into("<f", result, 74, magnitude)
    return bytes(result)


def tags(asset: Package, name: str, kind: str, payload: bytes,
         struct_type: str | None = None) -> list[tuple[int, int, int]]:
    signature = fn(asset.name(name)) + fn(asset.name(kind))
    struct_name = fn(asset.name(struct_type or name))
    results = []
    cursor = payload.find(signature)
    while cursor != -1:
        size, rank = struct.unpack_from("<ii", payload, cursor + 16)
        if 0 <= rank <= 7 and struct_name == payload[cursor + 24:cursor + 32]:
            results.append((cursor, size, rank))
        cursor = payload.find(signature, cursor + 1)
    return results


def array_tag(asset: Package, name: str, inner: str, bits: bytes) -> bytes:
    return (fn(asset.name(name)) + fn(asset.name("ArrayProperty")) +
            struct.pack("<ii", len(bits), 0) + fn(asset.name(inner)) + b"\0" + bits)


def struct_tag(asset: Package, name: str, rank: int, data: bytes, struct_type: str | None = None) -> bytes:
    return (fn(asset.name(name)) + fn(asset.name("StructProperty")) +
            struct.pack("<ii", len(data), rank) + fn(asset.name(struct_type or name)) + b"\0" * 17 + data)


def fstring(value: str) -> bytes:
    encoded = value.encode("ascii") + b"\0"
    return struct.pack("<i", len(encoded)) + encoded


def ftext(skill: str, rank: int, item: int, value: str) -> bytes:
    return (struct.pack("<iB", 8, 0) + fstring("BEST MODS Skill Rank Rewards") +
            fstring(f"{Path(skill).stem}.Rank{rank}.Reward{item}") + fstring(value))


def bonus_at(base: float, unit: str, stars_after_unlock: int) -> float:
    if unit in ("flat", "step"):
        return round(base * 1.08 ** stars_after_unlock, 2)
    amount = abs(base) + .035 * stars_after_unlock
    return round(amount if base > 0 else -amount, 4)


def cap_percentage(amount: float) -> float:
    return min(MAX_PERCENTAGE, max(-MAX_PERCENTAGE, amount))


def balance_stamina(key: str, amount: float) -> float:
    if key in STAMINA_COST_KEYS:
        return amount * .45 * STAMINA_BALANCE
    if key in STAMINA_AMOUNT_KEYS:
        return amount * .75 * STAMINA_BALANCE
    if key == "skill_wits_discipline_stamina_gain_melee_kill_perk1":
        return amount * .55 * STAMINA_BALANCE
    if key == "fatigue_rate_reduce_minor":
        return amount * .65 * STAMINA_BALANCE
    return amount


def skill_amount(key: str, base: float, unit: str, rank: int, option: int) -> float:
    amount = balance_stamina(key, bonus_at(base, unit, rank - 1) * core_strength(option))
    return round(amount if unit == "flat" else cap_percentage(amount), 4)


def benefit_text(skill: str, item: int, value: float) -> str:
    label = LABELS[skill][item]
    return f"{skill_amount_text(skill, item, value)} {label}"


def display_amount(value: float) -> str:
    return f"{value:+.1f}".removesuffix(".0")


def base_vital_percent(value: float) -> str:
    return f"{display_amount(value * 100 / BASE_VITAL_POINTS)}%"


def skill_amount_text(skill: str, item: int, value: float) -> str:
    label = LABELS[skill][item]
    if label == "Enemy Detection Range":
        return f"{display_amount(value / 100)} m"
    if label in ("Max Health", "Max Stamina", "Stamina on Melee Kill"):
        return base_vital_percent(value)
    if SKILLS[skill][item][2] == "flat":
        return display_amount(value)
    return f"{display_amount(value * 100)}%"


def patch_skill(skill: str, asset: Package, cardio: Package,
                keys: Package, ranks: dict[int, list[tuple[str, int, float]]]) -> bytes:
    payload = asset.data[asset.offset:asset.end]
    changes = []
    for field in ("Buffs", "NameProperty", "ArrayProperty", "StructProperty", "None", "LevelBuffs"):
        asset.name(field, cardio)
    stock = {rank: (pos, size) for pos, size, rank in tags(asset, "LevelBuffs", "StructProperty", payload)}
    missing = bytearray()
    for rank, benefits in ranks.items():
        blank = fn(asset.name("None"))
        reward_names = b"".join(fn(asset.name(key, keys), number) for key, number, _ in benefits)
        if rank in stock:
            start, size = stock[rank]
            data = payload[start + 49:start + 49 + size]
            expected = fn(asset.name("Buffs")) + fn(asset.name("ArrayProperty"))
            if not data.startswith(expected) or not data.endswith(blank):
                raise ValueError("Unexpected stock LevelBuffs structure")
            count = i32(data, 33)
            if len(data) != 45 + count * 8:
                raise ValueError("Unexpected stock buff list size")
            reward_names = data[37:-8] + reward_names
            end = start + 49 + size
        else:
            start = end = len(payload) - 12
            if payload[start:] != blank + b"\0" * 4:
                raise ValueError("No safe insertion point in the skill export")
        buff_array = array_tag(asset, "Buffs", "NameProperty",
                               struct.pack("<i", len(reward_names) // 8) + reward_names)
        updated = struct_tag(asset, "LevelBuffs", rank, buff_array + blank)
        if start == end:
            missing.extend(updated)
        else:
            changes.append((start, end, updated))
    if missing:
        if payload[-12:] != fn(asset.name("None")) + b"\0" * 4:
            raise ValueError("No safe insertion point for level descriptions")
        changes.append((len(payload) - 12, len(payload) - 12, bytes(missing)))
    for start, end, updated in sorted(changes, reverse=True):
        payload = payload[:start] + updated + payload[end:]
    return asset.finish(payload)


def patch_ranks(stock: Path, buff_bytes: bytes) -> tuple[bytes, dict[str, bytes]]:
    buff = Package(buff_bytes)
    cardio = Package((stock / "CardioDefinition.uasset").read_bytes())
    skill_folders = [*stock.glob("*Specialties"), stock / "QuirkSkills"]
    available = {path.relative_to(stock).as_posix() for folder in skill_folders
                 for path in folder.rglob("*Definition.uasset")}
    if available != {path for path in SKILLS if "/" in path}:
        raise ValueError(f"Unmatched stock skill definitions: {available ^ {path for path in SKILLS if '/' in path}}")

    templates = {key: template(buff, key) for rewards in SKILLS.values() for key, _, _ in rewards}
    rows = bytearray()
    patched = {}
    new_count = 0
    for group, (skill, rewards) in enumerate(SKILLS.items(), 36):
        ranks = {}
        for rank in range(1, 8):
            ranks[rank] = []
            for option in range(ROLL_POOL_SIZE):
                key, initial, unit = rewards[option // 3]
                value = skill_amount(key, initial, unit, rank, option)
                number = reward_number(group, rank, option)
                if fn(buff.name(key), number) + fn(buff.name("StatType")) in buff.data[buff.offset:]:
                    raise ValueError("Custom buff row conflicts with existing content")
                rows.extend(build_row(buff, templates[key], number, value))
                ranks[rank].append((key, number, value))
                new_count += 1
        asset = Package((stock / skill).read_bytes())
        patched[skill] = patch_skill(skill, asset, cardio, buff, ranks)
    original = bytearray(buff.data[buff.offset:buff.end])
    if i32(original, 41) != 1398 or original[29:37] != fn(buff.name("None")):
        raise ValueError("Unexpected character buff map layout")
    struct.pack_into("<i", original, 41, 1398 + new_count)
    return buff.finish(original + rows), patched
