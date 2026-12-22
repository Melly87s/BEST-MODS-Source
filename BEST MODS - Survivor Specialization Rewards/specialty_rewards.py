"""Themed RPG pools for stock specializations and fifth-skill quirks."""

# Name, stock stat template, starting value, and scaling rule.
SPRINT = ("Sprint Stamina Cost", "skill_cardio_marathon_sprintcost_perk1", -.025, "step")
DODGE = ("Dodge Stamina Cost", "skill_cardio_acrobatics_dodgecost_perk1", -.025, "step")
CLIMB = ("Climb Stamina Cost", "skill_cardio_acrobatics_traversalcost_perk1", -.025, "step")
FATIGUE = ("Fatigue Severity", "fatigue_rate_reduce_minor", -.035, "step")
LIGHT = ("Light Carrying Capacity", "hero_lightweight_bonus", 2, "flat")
HEAVY = ("Heavy Carrying Capacity", "hero_heavyweight_bonus_minor", 2, "flat")
STAMINA = ("Max Stamina", "stamina_bonus_minor", 3, "flat")
HEALTH = ("Max Health", "health_bonus_minor", 3, "flat")
SEARCH = ("Search Speed", "dlc4_skill_shopping_searchspeed", .04, "step")
CRASH = ("Search Crash Chance", "skill_stealth_nosearchcrashes_perk2", -.035, "step")
SIGHT = ("Enemy Sight Range", "skill_stealth_perk1", -.025, "step")
DETECT = ("Enemy Detection Range", "skill_wits_scouting_range_perk1", 320, "flat")
MELEE = ("Melee Stamina Cost", "skill_fighting_closecombat_meleecost_perk1", -.025, "step")
TRAUMA = ("Trauma Severity", "skill_fighting_endurance_traumaseverity_perk1", -.035, "step")
FINISHER = ("Finisher Stamina Cost", "skill_cardio_powerhouse_finishercost_perk1", -.03, "step")
GRAPPLE = ("Grapple Stamina Cost", "skill_cardio_powerhouse_grapplecost_perk1", -.025, "step")
MELEE_KILL = ("Stamina on Melee Kill", "skill_wits_discipline_stamina_gain_melee_kill_perk1", 2, "flat")
MELEE_DURABILITY = ("Melee Weapon Durability", "skill_wits_discipline_meleedurability_perk1", .04, "step")
RANGED_DURABILITY = ("Ranged Weapon Durability", "hero_durability_ranged_increase", .05, "step")
GUN_NOISE = ("Gun Noise", "greenzone_entirecommunity_GunNoiseLoudnessModifier", -.03, "step")
SHOOTING_XP = ("Shooting XP Gain", "skill_shooting_rate_increase_minor", .06, "step")
FUEL = ("Fuel Efficiency", "skill_mechanics_automechanics_fuelefficiency_onestar", .05, "step")
IMPACT = ("Vehicle Impact Resistance", "skill_mechanics_automechanics_impact_onestar", .05, "step")
VEHICLE_NOISE = ("Vehicle Noise Reduction", "skill_mechanics_automechanics_loudness_onestar", .05, "step")
COOKING_XP = ("Cooking XP Gain", "skill_cooking_rate_increase_minor", .08, "step")
GARDENING_XP = ("Gardening XP Gain", "skill_gardening_rate_increase_minor", .08, "step")
CRAFT_XP = ("Craftsmanship XP Gain", "skill_craftsmanship_rate_increase_minor", .08, "step")
COMPUTERS_XP = ("Computers XP Gain", "skill_computers_rate_increase_minor", .08, "step")
MEDICINE_XP = ("Medicine XP Gain", "skill_medicine_rate_increase_minor", .08, "step")
CHEMISTRY_XP = ("Chemistry XP Gain", "skill_chemistry_rate_increase_minor", .08, "step")
MECHANICS_XP = ("Mechanics XP Gain", "skill_mechanics_rate_increase_minor", .08, "step")

CARRY = (LIGHT, HEAVY, STAMINA, FATIGUE, SPRINT, CLIMB, HEALTH)
MOBILITY = (DODGE, CLIMB, SPRINT, STAMINA, LIGHT, TRAUMA, FATIGUE)
POWERHOUSE = (GRAPPLE, FINISHER, STAMINA, HEAVY, MELEE, MELEE_KILL, HEALTH)
SCOUT = (DETECT, SEARCH, SIGHT, CRASH, LIGHT, FATIGUE, CLIMB)
SALVAGE = (SEARCH, CRASH, LIGHT, HEAVY, STAMINA, DETECT, MELEE_DURABILITY)
STEALTH = (SIGHT, CRASH, SEARCH, GUN_NOISE, DETECT, LIGHT, DODGE)
CLOSE = (MELEE, FINISHER, GRAPPLE, MELEE_KILL, STAMINA, DODGE, MELEE_DURABILITY)
TOUGH = (HEALTH, TRAUMA, MELEE, GRAPPLE, STAMINA, MELEE_KILL, MELEE_DURABILITY)
SHOOTER = (RANGED_DURABILITY, SHOOTING_XP, GUN_NOISE, DETECT, LIGHT, HEAVY, STAMINA)
HUNTER = (GUN_NOISE, DETECT, RANGED_DURABILITY, SIGHT, LIGHT, CRASH, SHOOTING_XP)
HEAVY_FIRE = (RANGED_DURABILITY, SHOOTING_XP, HEAVY, STAMINA, HEALTH, DETECT, GUN_NOISE)

SPECIALTY_POOLS = {
    "Cardio": {
        "Acrobatics": MOBILITY, "Backpacking": CARRY, "DLC2_Training": POWERHOUSE,
        "HL_Gymnastics": MOBILITY, "Marathon": CARRY, "Powerhouse": POWERHOUSE,
    },
    "Wits": {
        "Discipline": (MELEE_DURABILITY, MELEE_KILL, STAMINA, LIGHT, SEARCH, CRASH, DETECT),
        "DLC2_Veterancy": SCOUT, "HL_FieldTesting": SALVAGE, "HL_Obsession": SALVAGE,
        "HL_Vigilance": SCOUT, "Resourceful": SALVAGE, "Scouting": SCOUT, "Stealth": STEALTH,
    },
    "Fighting": {
        "CloseCombat": CLOSE, "DLC2_Heroism": TOUGH, "Endurance": TOUGH,
        "HL_Butchery": CLOSE, "Striking": TOUGH, "Swordplay": CLOSE,
    },
    "Shooting": {
        "Assault": HEAVY_FIRE, "DLC2_Warfighting": HEAVY_FIRE, "Gunslinging": SHOOTER,
        "Hunting": HUNTER, "Sharpshooting": SHOOTER,
    },
}

SOCIAL = (FATIGUE, STAMINA, HEALTH, SEARCH, CRASH, DETECT, LIGHT)
TECH = (COMPUTERS_XP, CRAFT_XP, SEARCH, CRASH, DETECT, LIGHT, FATIGUE)
WORKSHOP = (CRAFT_XP, MECHANICS_XP, MELEE_DURABILITY, RANGED_DURABILITY, SEARCH, LIGHT, HEAVY)
OUTDOORS = (GARDENING_XP, SEARCH, CRASH, DETECT, LIGHT, HEAVY, STAMINA)
KITCHEN = (COOKING_XP, HEALTH, STAMINA, FATIGUE, SEARCH, LIGHT, HEAVY)
RECOVERY = (MEDICINE_XP, HEALTH, STAMINA, FATIGUE, TRAUMA, LIGHT, CHEMISTRY_XP)
DRIVING = (FUEL, VEHICLE_NOISE, IMPACT, MECHANICS_XP, HEAVY, DETECT, FATIGUE)

QUIRK_POOLS = {
    SOCIAL: ("Acting", "Business", "Comedy", "Excuses", "Farting", "Hairdressing", "Law",
             "Literature", "MovieTrivia", "Music", "People", "PokerFace", "Political",
             "SelfPromotion", "Sexting", "SportsTrivia", "TVTrivia", "Heartland/HL_Administration"),
    TECH: ("GeekTrivia", "Pinball", "Scrum", "DLC2/RT_Hacking", "Deprecated/Tactics", "Heartland/HL_Procedure"),
    WORKSHOP: ("Design", "Painting", "Recycling", "Sewing", "Soundproofing", "Tattoos",
               "DLC2/RT_Fortifications", "DLC2/RT_Infrastructure", "DLC2/RT_FirearmMaintenance"),
    OUTDOORS: ("Animals", "Fishing", "Ikebana", "Lichenology", "DLC2/RT_Foraging"),
    KITCHEN: ("Bartending", "Coffee", "DLC2/RT_GutPacking"),
    RECOVERY: ("Hygiene", "SleepPsychology", "DLC2/RT_CombatMedicine"),
    DRIVING: ("Driving", "DLC2/RT_MobileOperations"),
    SALVAGE: ("Shopping", "Deprecated/Logistics", "DLC2/RT_Logistics"),
    (CHEMISTRY_XP, CRAFT_XP, RANGED_DURABILITY, DETECT, HEAVY, HEALTH, TRAUMA): ("DLC2/RT_Demolitions",),
}


def additional_pools():
    for family, skills in SPECIALTY_POOLS.items():
        for skill, pool in skills.items():
            yield f"{family}Specialties/{skill}Definition.uasset", pool
    for pool, skills in QUIRK_POOLS.items():
        for skill in skills:
            yield f"QuirkSkills/{skill}Definition.uasset", pool
