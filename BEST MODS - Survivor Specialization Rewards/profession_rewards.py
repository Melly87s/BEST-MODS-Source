"""Personal and community capstones for the stock fifth-skill career paths."""
from pathlib import Path
import struct

from rank_rewards import (ROLL_POOL_SIZE, SKILLS, Package, array_tag, balance_stamina, base_vital_percent,
                          build_row, cap_percentage, display_amount, fn,
                          i32, reward_number, struct_tag, tags, template)


PERSONAL = {
    "tools": ("skill_wits_discipline_meleedurability_perk1", .16),
    "weapons": ("hero_durability_ranged_increase", .20),
    "driver": ("skill_mechanics_automechanics_fuelefficiency_onestar", .20),
    "armor": ("skill_mechanics_automechanics_impact_onestar", .20),
    "healer": ("skill_fighting_endurance_traumaseverity_perk1", -.20),
    "healthy": ("health_bonus_minor", 12.),
    "stamina": ("stamina_bonus_minor", 12.),
    "carry": ("hero_heavyweight_bonus_minor", 8.),
    "light": ("hero_lightweight_bonus", 8.),
    "search": ("dlc4_skill_shopping_searchspeed", .20),
    "quiet": ("skill_stealth_perk1", -.16),
    "plague": ("skill_medicine_pathology_sickness_perk2", 20.),
    "scout": ("skill_wits_scouting_range_perk1", 1600.),
    "shooting_xp": ("skill_shooting_rate_increase_minor", .16),
    "sprint": ("skill_cardio_marathon_sprintcost_perk1", -.14),
    "dodge": ("skill_cardio_acrobatics_dodgecost_perk1", -.14),
    "climb": ("skill_cardio_acrobatics_traversalcost_perk1", -.14),
    "fatigue": ("fatigue_rate_reduce_minor", -.14),
    "quiet_drive": ("skill_mechanics_automechanics_loudness_onestar", .14),
    "gun_noise": ("greenzone_entirecommunity_GunNoiseLoudnessModifier", -.14),
    "search_crash": ("skill_stealth_nosearchcrashes_perk2", -.14),
    "farm_xp": ("skill_gardening_rate_increase_minor", .24),
    "cook_xp": ("skill_cooking_rate_increase_minor", .24),
    "chemistry_xp": ("skill_chemistry_rate_increase_minor", .24),
    "craft_xp": ("skill_craftsmanship_rate_increase_minor", .24),
    "computer_xp": ("skill_computers_rate_increase_minor", .24),
    "mechanics_xp": ("skill_mechanics_rate_increase_minor", .24),
    "medicine_xp": ("skill_medicine_rate_increase_minor", .24),
    "utilities_xp": ("skill_utilities_rate_increase_minor", .24),
    "injury_recovery": ("bed_facility_rest_injuryrecovery", .20),
    "trauma_recovery": ("greenzone_entirecommunity_BasicTraumaHPRecovery", .20),
    "sickness_recovery": ("greenzone_entirecommunity_BasicSicknessRecovery", .10),
    "sampledrop": ("skill_medicine_pathology_droprate_perk1", .16),
}
COMMUNITY = {
    "parts": ("hero_income_parts_bonus", 12.),
    "build": ("skill_administration_facility_action_speed_increase", .20),
    "actions": ("hero_facility_action_speed", .20),
    "ammospace": ("hero_storagemax_ammo_bonus", 8.),
    "fuelspace": ("hero_storagemax_fuel_bonus", 8.),
    "medspace": ("hero_storagemax_meds_bonus", 8.),
    "matspace": ("hero_storagemax_mats_bonus", 10.),
    "foodspace": ("hero_storagemax_food_bonus", 8.),
    "noise": ("hero_noise_reduce_minor", -1.5),
    "fooduse": ("hero_consumption_rate_reduce", -.13),
    "materialcost": ("dlc3_hardmode_additionalfacilitycosts_materials", -.15),
    "partscost": ("hl_partscosts_decrease", -.15),
    "ammocost": ("dlc3_hardmode_additionalfacilitycosts_ammo", -.15),
    "fuelcost": ("dlc3_hardmode_additionalfacilitycosts_fuel", -.15),
    "gardens": ("Facility_Garden_Action_Speed_Increase_Small", .24),
    "food_yield": ("greenzone_rucksackyield_food", .16),
    "ammo_yield": ("greenzone_rucksackyield_ammo", .16),
    "med_yield": ("greenzone_rucksackyield_meds", .16),
    "construction": ("skill_administration_facility_action_speed_increase", .16),
    "farm_actions": ("hero_facility_action_speed", .12),
    "utility_actions": ("Facility_Utility_Action_Speed_Increase_Small", .24),
    "workshop": ("Facility_Workshop_Action_Speed_Increase_Small", .24),
    "kitchen": ("Facility_Kitchen_Action_Speed_Increase_Small", .24),
    "radio_actions": ("Facility_Radio_Action_Speed_Increase_Small", .24),
    "infirmary": ("Facility_Infirmary_Action_Speed_Increase_Small", .24),
    "upgrade": ("Facility_Upgrade_Action_Speed_Increase_Medium", .20),
    "foodcost": ("greenzone_reducedfacilitycosts_food", -.12),
    "medscost": ("greenzone_reducedfacilitycosts_meds", -.12),
    "foodproduction": ("greenzone_foodproduction_multiplier", .12),
    "matyield": ("greenzone_rucksackyield_materials", .12),
    "salvage": ("hero_salvage_rate_increase", .16),
    "radio_cooldown": ("hero_radio_cooldown_reduce", -.12),
    "influence": ("hero_influence_rate_increase_minor", .12),
}
JOBS = {
    "Chemistry": ("weapons", "ammospace"),
    "Munitions": ("weapons", "ammocost"),
    "Pharmacology": ("healer", "medspace"),
    "Computers": ("scout", "actions"),
    "Electronics": ("tools", "partscost"),
    "Programming": ("search", "noise"),
    "Cooking": ("stamina", "foodspace"),
    "Cuisine": ("stamina", "foodspace"),
    "Nutrition": ("healthy", "fooduse"),
    "Craftsmanship": ("tools", "build"),
    "Construction": ("carry", "materialcost"),
    "Metalwork": ("tools", "matspace"),
    "Gardening": ("stamina", "foodspace"),
    "Agriculture": ("carry", "foodspace"),
    "Herbalism": ("healer", "medspace"),
    "Mechanics": ("driver", "parts"),
    "Automechanics": ("armor", "fuelcost"),
    "Engineering": ("weapons", "partscost"),
    "Medicine": ("healer", "medspace"),
    "Pathology": ("plague", "medspace"),
    "Surgery": ("healthy", "actions"),
    "Utilities": ("carry", "fuelspace"),
    "Electrical": ("tools", "parts"),
    "Plumbing": ("stamina", "fuelcost"),
    "HL_AI": ("scout", "actions"),
    "HL_Anarchy": ("weapons", "ammocost"),
    "HL_Automechanics": ("armor", "fuelcost"),
    "HL_Costuming": ("light", "noise"),
    "HL_CulinaryArts": ("stamina", "fooduse"),
    "HL_Emergency": ("healer", "medspace"),
    "HL_Instruction": ("scout", "actions"),
    "HL_Invention": ("tools", "partscost"),
    "HL_Pathology": ("plague", "medspace"),
    "HL_Pioneering": ("carry", "build"),
    "HL_Subsistence": ("stamina", "foodspace"),
    "HL_Weaponsmithing": ("weapons", "ammospace"),
}

DAILY_INCOME = {
    "Meds": ("hero_income_meds_bonus", ("Medicine", "Pathology", "Surgery", "Pharmacology",
                                      "Herbalism", "HL_Emergency", "HL_Pathology")),
    "Materials": ("dlc4_skill_recycling_matsincome", ("Craftsmanship", "Construction", "Metalwork", "HL_Pioneering")),
    "Food": ("hero_income_food_bonus", ("Cooking", "Cuisine", "Nutrition", "Gardening",
                                      "Agriculture", "HL_CulinaryArts", "HL_Subsistence")),
    "Ammo": ("hero_income_ammo_bonus", ("Chemistry", "Munitions", "HL_Anarchy", "HL_Weaponsmithing")),
    "Fuel": ("hero_income_fuel_bonus", ("Utilities", "Electrical", "Plumbing", "Automechanics", "HL_Automechanics")),
}
INCOME_BY_JOB = {name: (resource, key) for resource, (key, jobs) in DAILY_INCOME.items() for name in jobs}
for job in JOBS.keys() - INCOME_BY_JOB.keys():
    INCOME_BY_JOB[job] = (("Fuel", "hero_income_fuel_bonus") if job in ("Mechanics", "Programming")
                          else ("Materials", "dlc4_skill_recycling_matsincome"))
# The matching Steam module exposes one named +1 contribution per resource.
DAILY_INCOME_BASE = 0x6000
RESOURCE_INDEX = {name: i for i, name in enumerate(sorted(DAILY_INCOME))}

PERSONAL_TEXT = {
    "tools": "Melee Weapon Durability", "weapons": "Ranged Weapon Durability",
    "driver": "Fuel Efficiency", "armor": "Vehicle Impact Resistance",
    "healer": "Trauma Severity", "healthy": "Max Health", "stamina": "Max Stamina",
    "carry": "Heavy Carrying Capacity", "light": "Light Carrying Capacity",
    "search": "Search Speed", "quiet": "Enemy Sight Range", "plague": "Infection Resistance",
    "scout": "Enemy Detection Range",
    "shooting_xp": "Shooting XP Gain", "sprint": "Sprint Stamina Cost",
    "dodge": "Dodge Stamina Cost", "climb": "Climb Stamina Cost", "fatigue": "Fatigue Severity",
    "quiet_drive": "Vehicle Noise Reduction", "gun_noise": "Gun Noise",
    "search_crash": "Search Crash Chance",
    "farm_xp": "Gardening XP Gain",
    "cook_xp": "Cooking XP Gain", "chemistry_xp": "Chemistry XP Gain",
    "craft_xp": "Craftsmanship XP Gain", "computer_xp": "Computers XP Gain",
    "mechanics_xp": "Mechanics XP Gain", "medicine_xp": "Medicine XP Gain",
    "utilities_xp": "Utilities XP Gain", "injury_recovery": "Injury Recovery Rate",
    "trauma_recovery": "Trauma Recovery Rate", "sickness_recovery": "Infection Recovery Rate",
    "sampledrop": "Plague Sample Drop Rate",
}
COMMUNITY_TEXT = {
    "parts": "Parts per Day", "build": "Facility Build Speed", "actions": "Facility Action Speed",
    "ammospace": "Ammo Storage", "fuelspace": "Fuel Storage",
    "medspace": "Meds Storage", "matspace": "Materials Storage", "foodspace": "Food Storage",
    "noise": "Base Noise", "fooduse": "Food Consumed per Survivor",
    "materialcost": "Materials Cost", "partscost": "Parts Cost", "ammocost": "Ammo Cost",
    "fuelcost": "Fuel Cost",
    "gardens": "Garden Action Speed", "food_yield": "Food Rucksack Yield",
    "ammo_yield": "Ammo Rucksack Yield",
    "med_yield": "Meds Rucksack Yield", "construction": "Facility Build Speed",
    "farm_actions": "Facility Action Speed",
    "utility_actions": "Utility Action Speed",
    "workshop": "Workshop Action Speed", "kitchen": "Kitchen Action Speed",
    "radio_actions": "Radio Facility Action Speed", "infirmary": "Infirmary Action Speed",
    "upgrade": "Facility Upgrade Speed", "foodcost": "Food Cost", "medscost": "Meds Cost",
    "foodproduction": "Food Production", "matyield": "Materials Rucksack Yield",
    "salvage": "Salvage Yield", "radio_cooldown": "Radio Cooldown", "influence": "Influence Gain",
}

GROWERS = {"Gardening", "Agriculture", "Herbalism", "HL_Subsistence"}
GROWER_PERKS = ("gardens", "food_yield", "farm_xp", "med_yield", "foodspace",
                "medspace", "foodproduction", "foodcost", "fooduse")
ROLE_POOLS = {
    **dict.fromkeys(GROWERS, GROWER_PERKS),
    **dict.fromkeys(("Cooking", "Cuisine", "Nutrition", "HL_CulinaryArts"),
                    ("kitchen", "cook_xp", "foodcost", "fooduse", "foodspace", "food_yield",
                     "stamina", "healthy", "foodproduction")),
    **dict.fromkeys(("Chemistry", "Munitions", "HL_Anarchy", "HL_Weaponsmithing"),
                    ("chemistry_xp", "weapons", "ammo_yield", "ammospace", "ammocost", "tools",
                     "workshop", "partscost", "salvage")),
    **dict.fromkeys(("Utilities", "Electrical", "Plumbing", "HL_Pioneering"),
                    ("utility_actions", "utilities_xp", "fuelcost", "fuelspace", "parts", "partscost",
                     "construction", "upgrade", "salvage")),
    **dict.fromkeys(("Medicine", "Pathology", "Surgery", "Pharmacology", "HL_Emergency", "HL_Pathology"),
                    ("medicine_xp", "infirmary", "healer", "healthy", "plague", "injury_recovery",
                     "trauma_recovery", "medscost", "medspace")),
    **dict.fromkeys(("Mechanics", "Automechanics", "Engineering", "HL_Automechanics", "HL_Invention"),
                    ("driver", "armor", "mechanics_xp", "quiet_drive", "workshop", "fuelcost",
                     "fuelspace", "parts", "salvage")),
    **dict.fromkeys(("Craftsmanship", "Construction", "Metalwork", "HL_Costuming"),
                    ("craft_xp", "build", "workshop", "tools", "carry", "matspace",
                     "materialcost", "matyield", "salvage")),
    **dict.fromkeys(("Computers", "Electronics", "Programming", "HL_AI", "HL_Instruction"),
                    ("computer_xp", "radio_actions", "radio_cooldown", "influence", "actions",
                     "partscost", "salvage", "workshop", "upgrade")),
}
JOB_INDEX = {name: index for index, name in enumerate(sorted(JOBS))}


def amount_at(maximum: float, rank: int) -> float:
    return round(maximum * (.25 + (rank - 1) * .125), 3)


def career_pool(name: str) -> tuple[str, ...]:
    return ROLE_POOLS[name]


def career_variants(name: str) -> tuple[tuple[str, float], ...]:
    return tuple((perk, strength) for index, perk in enumerate(career_pool(name))
                 for strength in ((.80, 1., 1.20) if index < 3 else (.85, 1.15)))


FLAT_PERKS = {"scout", "healthy", "stamina", "carry", "light", "plague",
              "medspace", "matspace", "foodspace", "fuelspace", "ammospace", "parts", "noise"}


def career_amount(perk: str, rank: int, strength: float) -> float:
    catalog = PERSONAL if perk in PERSONAL else COMMUNITY
    key, maximum = catalog[perk]
    amount = balance_stamina(key, amount_at(maximum, rank) * strength)
    return round(amount if perk in FLAT_PERKS else cap_percentage(amount), 4)


def reward_text(perk: str, rank: int, strength: float) -> str:
    amount = career_amount(perk, rank, strength)
    label = (PERSONAL_TEXT if perk in PERSONAL else COMMUNITY_TEXT)[perk]
    return f"{career_amount_text(perk, amount)} {label}"


def career_amount_text(perk: str, amount: float) -> str:
    if perk == "scout":
        return f"{display_amount(amount / 100)} m"
    if perk in ("healthy", "stamina"):
        return base_vital_percent(amount)
    if perk in FLAT_PERKS:
        return display_amount(amount)
    return f"{display_amount(amount * 100)}%"


def income_text(name: str) -> str:
    return f"7 stars: +1 {INCOME_BY_JOB[name][0]} per Day"

class BuffRows:
    def __init__(self, data: bytes, signature: int):
        self.package = Package(data)
        self.original = bytearray(data[self.package.offset:self.package.end])
        self.rows = bytearray()
        self.count = i32(self.original, 41)
        self.added = 0
        self.templates = {}
        if self.count != signature or self.original[29:37] != fn(self.package.name("None")):
            raise ValueError("Unexpected stock buff table count or shape")

    def add(self, key: str, value: float, number: int | None = None) -> tuple[str, int]:
        if number is None:
            number = 2000 + self.added
        if key not in self.templates:
            self.templates[key] = template(self.package, key)
        self.rows.extend(build_row(self.package, self.templates[key], number, value))
        self.added += 1
        return key, number

    def finish(self) -> bytes:
        struct.pack_into("<i", self.original, 41, self.count + self.added)
        return self.package.finish(self.original + self.rows)


def add_job_levels(
    asset: Package, donor: Package, name: str,
    personal_table: BuffRows, community_table: BuffRows,
) -> bytes:
    payload = asset.data[asset.offset:asset.end]
    edits = []
    insertions = bytearray()
    blank = fn(asset.name("None"))
    pool = career_variants(name)
    for prop, table in (("LevelBuffs", personal_table), ("LevelCommunityBuffs", community_table)):
        asset.name(prop, donor)
        asset.name("Buffs", donor)
        asset.name("NameProperty", donor)
        asset.name("ArrayProperty", donor)
        existing = {rank: (pos, size) for pos, size, rank in
                    tags(asset, prop, "StructProperty", payload, "LevelBuffs")}
        for rank in range(1, 8):
            catalog = PERSONAL if prop == "LevelBuffs" else COMMUNITY
            rewards = [(catalog[perk][0], career_amount(perk, rank, strength),
                        reward_number(JOB_INDEX[name], rank, index))
                       for index, (perk, strength) in enumerate(pool) if perk in catalog]
            if prop == "LevelCommunityBuffs" and rank == 7:
                resource, key = INCOME_BY_JOB[name]
                rewards.append((key, 1.0, DAILY_INCOME_BASE + RESOURCE_INDEX[resource] * 64 + JOB_INDEX[name]))
            reward = bytearray()
            for key, amount, number in rewards:
                key, number = table.add(key, amount, number)
                reward.extend(fn(asset.name(key, table.package), number))
            if rank in existing:
                pos, size = existing[rank]
                old = payload[pos + 49:pos + 49 + size]
                count = i32(old, 33)
                if not old.startswith(fn(asset.name("Buffs")) + fn(asset.name("ArrayProperty"))) or not old.endswith(blank) or len(old) != 45 + count * 8:
                    raise ValueError(f"Unexpected {prop} array")
                reward = old[37:-8] + reward
            data = array_tag(asset, "Buffs", "NameProperty", struct.pack("<i", len(reward) // 8) + reward)
            result = struct_tag(asset, prop, rank, data + blank, "LevelBuffs")
            if rank in existing:
                edits.append((pos, pos + 49 + size, result))
            else:
                insertions.extend(result)
    if insertions:
        if payload[-12:] != blank + b"\0" * 4:
            raise ValueError("Invalid profession end marker")
        edits.append((len(payload) - 12, len(payload) - 12, bytes(insertions)))
    for start, end, replacement in sorted(edits, reverse=True):
        payload = payload[:start] + replacement + payload[end:]
    return asset.finish(payload)


def patch_jobs(skill_dir: Path, personal: bytes, community: bytes, definitions: dict[str, bytes]):
    personal_rows = BuffRows(personal, 1398 + len(SKILLS) * 7 * ROLL_POOL_SIZE)
    community_rows = BuffRows(community, 942)
    donor = Package((skill_dir / "CommunitySkills/CraftsmanshipSpecialties/ConstructionDefinition.uasset").read_bytes())

    seen = set()
    for path in sorted((skill_dir / "CommunitySkills").rglob("*Definition.uasset")):
        name = path.stem.removesuffix("Definition")
        relative = path.relative_to(skill_dir).as_posix()
        source = definitions.get(relative)
        asset = Package(path.read_bytes() if source is None else source)
        definitions[relative] = add_job_levels(
            asset, donor, name, personal_rows, community_rows,
        )
        seen.add(name)
    if seen != JOBS.keys():
        raise ValueError("Missing an expected profession definition")
    return personal_rows.finish(), community_rows.finish()
