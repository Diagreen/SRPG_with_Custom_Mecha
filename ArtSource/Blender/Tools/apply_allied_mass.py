"""Apply provisional hangar mass data to the generated allied modular catalog."""
import unreal

CATALOG = "/Game/MechaSRPG/Mecha/Modular/Allied"
FAMILY_SCALE = {"A": 1.0, "B": 1.2, "C": 1.45}
BODY_MASS = {"Standard": 790, "Wedge": 760, "FieldPack": 835,
              "RollCage": 860, "HeatBank": 925, "HeavyPlate": 1020}
PART_MASS = {
    "Head": {"Cyclops": 40, "Binocular": 52, "Panoramic": 58,
             "Periscope": 45, "Armored": 76, "SurveyMast": 63},
    "Arm": {"Utility": 104, "Gripper": 112, "Armored": 152,
            "Piston": 133, "LongReach": 118, "Shield": 167},
    "Leg": {"Standard": 182, "Stabilizer": 205, "Armored": 247,
            "Spring": 172, "WideFoot": 220, "Strider": 194},
    "Thruster": {"TwinPod": 112, "RingPair": 123, "Stack": 155,
                 "WideVane": 137, "QuadJet": 176, "SurveyPack": 105},
    "Weapon": {"Compact": 118, "LongRail": 174, "HeavyBlock": 230,
               "TwinBarrel": 185, "TriPort": 198, "WideCoil": 208},
}
CORE_MASS = 210


def apply_allied_mass():
    assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
    expected = {}
    for family, scale in FAMILY_SCALE.items():
        for variant, basis in BODY_MASS.items():
            expected[f"{CATALOG}/Frames/DA_Frame_Allied_{family}_Body_{variant}"] = CORE_MASS
            expected[f"{CATALOG}/Parts/DA_Part_Allied_{family}_Body_{variant}"] = round(basis * scale, 1)
        for slot, variants in PART_MASS.items():
            slot_names = (f"Left{slot}", f"Right{slot}") if slot in ("Arm", "Leg") else (slot,)
            for slot_name in slot_names:
                for variant, basis in variants.items():
                    expected[f"{CATALOG}/Parts/DA_Part_Allied_{family}_{slot_name}_{variant}"] = round(basis * scale, 1)

    loaded = {}
    for path, mass in expected.items():
        asset = assets.load_asset(path)
        assert asset, f"Missing catalog asset {path}"
        asset.set_editor_property("mass_kg", mass)
        assert assets.save_loaded_asset(asset), path
        loaded[asset.get_path_name()] = mass

    for preset_path in assets.list_assets(f"{CATALOG}/Presets", recursive=False, include_folder=False):
        preset = assets.load_asset(preset_path)
        frame = preset.get_editor_property("frame")
        components = [frame, *(mount.get_editor_property("part") for mount in preset.get_editor_property("mounts"))]
        assert all(component.get_path_name() in loaded for component in components), preset_path
        total = sum(loaded[component.get_path_name()] for component in components)
        unreal.log(f"ALLIED_MASS_PRESET {preset.get_name()} kg={total:.1f}")
    unreal.log(f"ALLIED_MASS_CATALOG_SAVED assets={len(loaded)}")


if __name__ == "__main__":
    apply_allied_mass()
