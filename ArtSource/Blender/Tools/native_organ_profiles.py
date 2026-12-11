"""Apply and verify provisional combat profiles on existing native organ assets."""
import os

import unreal

ORGAN_DIRECTORY = "/Game/MechaSRPG/Mecha/Modular/Native/Parts"

# Values are (range in cm, damage, AP, uses, uses per turn, indirect).
PROFILES = {
    "Hook": (220, 15, 1, 12, 2, False),
    "MaceTail": (280, 22, 2, 8, 1, False),
    "ShearCrest": (180, 12, 1, 14, 3, False),
    "Probe": (680, 8, 1, 14, 2, False),
    "ThroatSac": (500, 17, 1, 8, 2, False),
    "DorsalCluster": (700, 12, 2, 6, 1, True),
}


def fields_for_profile(name):
    reach, damage, ap, ammo, shots, indirect = PROFILES[name]
    return {
        "attack_stats": unreal.WeaponAttackStats(action_point_cost=ap, damage=damage, range=reach),
        "m1_ammo_capacity": ammo,
        "m1_shots_per_turn": shots,
        "m1_indirect_fire": indirect,
    }


def check_existing_profiles(write=False):
    assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
    counts = dict.fromkeys(PROFILES, 0)
    for path in assets.list_assets(ORGAN_DIRECTORY, recursive=False, include_folder=False):
        name = path.rsplit(".", 1)[-1]
        if "_Organ_" not in name:
            continue
        organ = name.rsplit("_Organ_", 1)[-1]
        assert organ in PROFILES, name
        asset = assets.load_asset(path)
        if write:
            for key, value in fields_for_profile(organ).items():
                asset.set_editor_property(key, value)
            assert assets.save_loaded_asset(asset), path

        reach, damage, ap, ammo, shots, indirect = PROFILES[organ]
        stats = asset.get_editor_property("attack_stats")
        assert stats.get_editor_property("range") == reach, path
        assert stats.get_editor_property("damage") == damage, path
        assert stats.get_editor_property("action_point_cost") == ap, path
        assert asset.get_editor_property("m1_ammo_capacity") == ammo, path
        assert asset.get_editor_property("m1_shots_per_turn") == shots, path
        assert asset.get_editor_property("m1_indirect_fire") == indirect, path
        counts[organ] += 1

    assert all(count == 18 for count in counts.values()), counts
    for organ, count in counts.items():
        unreal.log(f"NATIVE_ORGAN_PROFILE {organ} assets={count} values={PROFILES[organ]}")
    unreal.log(f"NATIVE_ORGAN_PROFILES_VERIFIED assets={sum(counts.values())}")


if __name__ in ("__main__", "__builtin__"):
    check_existing_profiles(write=os.environ.get("MECHA_VERIFY_ORGAN_PROFILES_ONLY") != "1")
