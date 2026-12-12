"""Build gameplay frame, part and preset assets from the Blender export catalogs."""

import json
import os
import sys
from pathlib import Path

import unreal

sys.path.insert(0, str(Path(__file__).resolve().parent))
from import_combat_art import import_mesh
from native_organ_profiles import fields_for_profile
from native_combat_layout import position_native_combat_roster


ROOT = "/Game/MechaSRPG"
CATALOG = f"{ROOT}/Mecha/Modular"
MAPS = f"{ROOT}/Maps/Test"
EXPORT_ROOT = Path(os.environ.get("MECHA_BLENDER_SOURCE", Path(__file__).resolve().parent.parent))
assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
tools = unreal.AssetToolsHelpers.get_asset_tools()


def fields(obj, **properties):
    for name, value in properties.items():
        obj.set_editor_property(name, value)
    return obj


def data_asset(directory, name, kind, **properties):
    path = f"{directory}/{name}"
    asset = assets.load_asset(path) if assets.does_asset_exist(path) else None
    if asset is None:
        cls = unreal.load_class(None, f"/Script/MechaSRPG.{kind}")
        factory = fields(unreal.DataAssetFactory(), data_asset_class=cls)
        asset = tools.create_asset(name, directory, cls, factory)
    assert asset, path
    fields(asset, **properties)
    if kind == "AssemblyDefinition":
        result = asset.try_build_starting_health()
        assert result and (not isinstance(result, tuple) or result[0]), path
    assert assets.save_loaded_asset(asset), path
    return asset


def transform(location):
    x, y, z = location
    return unreal.Transform(location=unreal.Vector(x * 100, -y * 100, z * 100))


def mesh(side, name):
    path = f"{ROOT}/Environment/BlenderCombat/{side}Modules/{name}"
    result = assets.load_asset(path)
    assert result, path
    return result


SLOT = unreal.PartSlot
MOUNTS = {
    "Head": ("Head", SLOT.HEAD),
    "LeftArm": ("Arm_Left", SLOT.ARM),
    "RightArm": ("Arm_Right", SLOT.ARM),
    "LeftLeg": ("Leg_Left", SLOT.LEG),
    "RightLeg": ("Leg_Right", SLOT.LEG),
    "Thruster": ("Thruster", SLOT.THRUSTER),
    "Weapon": ("Weapon", SLOT.WEAPON),
    "Locomotion": ("Locomotion", SLOT.LEG),
    "Carapace": ("Carapace", SLOT.BODY),
    "SensoryHead": ("Head", SLOT.HEAD),
    "Organ": ("Weapon", SLOT.WEAPON),
}


# Provisional durability and perception for native replacement modules.
NATIVE_MODULE_STATS = {
    ("Locomotion", "Wide"): {"max_health": 40},
    ("Carapace", "Plated"): {"max_health": 50},
    ("SensoryHead", "Broad"): {"max_health": 36, "m1_sensor_range_cm": 900.0},
}


def native_module_fields(part_id):
    _, mount, variant = part_id.rsplit("_", 2)
    return NATIVE_MODULE_STATS.get((mount, variant), {})



def build_side(side, frames):
    directory = f"{CATALOG}/{side}"
    allied = side == "Allied"
    sockets_by_frame = {}
    part_specs = {}
    body_interface = f"{side}.Core"
    for frame in frames:
        sockets = []
        if allied:
            interface = f"Allied.{frame['family']}.Body"
            sockets.append(("Body", SLOT.BODY, interface, frame["body_location_m"], frame["body"]))
            part_specs[frame["body"]] = (SLOT.BODY, {interface})
        for entry in frame["mounts"]:
            source_mount = entry["mount_id"]
            mount, slot = MOUNTS[source_mount]
            interface = f"Allied.{frame['family']}.{source_mount}" if allied else entry["interface"]
            sockets.append((mount, slot, interface, entry["location_m"], entry["default_part"]))
            for part_id in entry["compatible_parts"]:
                spec = part_specs.setdefault(part_id, (slot, set()))
                assert spec[0] == slot, part_id
                spec[1].add(interface)
        sockets_by_frame[frame["frame_id"]] = sockets

    parts = {}
    for part_id, (slot, interfaces) in sorted(part_specs.items()):
        mesh_name = part_id if allied else f"SM_{part_id}"
        weapon = slot == SLOT.WEAPON
        organ_profile = fields_for_profile(part_id.rsplit("_Organ_", 1)[-1]) if weapon and not allied else {}
        stats = {"max_health": 100 if allied and slot == SLOT.BODY else 30}
        if not allied:
            stats.update(native_module_fields(part_id))
        parts[part_id] = data_asset(
            f"{directory}/Parts", f"DA_Part_{part_id.removeprefix('SM_')}",
            "WeaponPartDefinition" if weapon else "PartDefinition",
            part_id=part_id, slot=slot,
            compatible_interfaces=sorted(interfaces), mesh=mesh(side, mesh_name),
            **stats, **organ_profile,
        )
    core = None if allied else data_asset(
        f"{directory}/Parts", f"DA_Part_{side}_Core", "PartDefinition",
        part_id=f"{side}_Core", slot=SLOT.BODY, max_health=100,
        compatible_interfaces=[body_interface],
    )

    presets = []
    variant_count = 0
    for frame in frames:
        frame_id = frame["frame_id"]
        name = frame["body"] if allied else f"SM_{frame_id}"
        sockets = sockets_by_frame[frame_id]
        if not allied:
            sockets = [("Body", SLOT.BODY, body_interface, (0, 0, 0), None), *sockets]
        frame_asset = data_asset(
            f"{directory}/Frames", f"DA_Frame_{frame_id}", "UnitFrameDefinition",
            frame_id=frame_id, mesh=None if allied else mesh(side, name),
            mesh_transform=transform(frame.get("body_location_m", (0, 0, 0))),
            mounts=[
                fields(unreal.UnitFrameMount(), mount_id=mount, slot=slot, interface_id=interface,
                       relative_transform=transform(location))
                for mount, slot, interface, location, _ in sockets
            ],
        )
        assembly_mounts = [
            unreal.AssemblyMount(mount_id=mount, slot=slot, part=core if part is None else parts[part])
            for mount, slot, _, _, part in sockets
        ]
        presets.append(data_asset(
            f"{directory}/Presets", f"DA_Unit_{frame_id}", "AssemblyDefinition",
            display_name=frame_id, frame=frame_asset, mounts=assembly_mounts,
        ))
        if not allied:
            for entry in frame["mounts"]:
                source_mount = entry["mount_id"]
                variant_mount, _ = MOUNTS[source_mount]
                for variant_id in entry["compatible_parts"]:
                    if variant_id == entry["default_part"]:
                        continue
                    variant_mounts = [
                        unreal.AssemblyMount(
                            mount_id=mount, slot=slot,
                            part=parts[variant_id] if mount == variant_mount else core if part is None else parts[part],
                        )
                        for mount, slot, _, _, part in sockets
                    ]
                    suffix = variant_id.removeprefix(f"{frame_id}_{source_mount}_")
                    name = f"{frame_id}_{suffix}" if source_mount == "Organ" else f"{frame_id}_{source_mount}_{suffix}"
                    data_asset(
                        f"{directory}/Presets", f"DA_Unit_{name}", "AssemblyDefinition",
                        display_name=name, frame=frame_asset, mounts=variant_mounts,
                    )
                    variant_count += 1

    unreal.log(f"MODULAR_CATALOG side={side} frames={len(presets)} parts={len(parts) + int(not allied)} "
               f"presets={len(presets) + variant_count}")
    return presets, list(parts.values())


def assign_native_combat_roster(roster, enemies):
    suffixes = ("Hook", "Probe", "MaceTail", "ShearCrest", "DorsalCluster")
    for index, suffix in enumerate(suffixes, 1):
        actor = roster[f"Enemy{index}"]
        preset = enemies[(index - 1) * (len(enemies) - 1) // (len(suffixes) - 1)]
        frame = preset.get_editor_property("frame")
        frame_id = frame.get_editor_property("frame_id")
        path = f"{CATALOG}/Native/Presets/DA_Unit_{frame_id}_{suffix}"
        variant = assets.load_asset(path)
        assert variant and variant.get_editor_property("frame") == frame, path
        actor.set_editor_property("starting_assembly", variant)
        actor.set_actor_rotation(unreal.Rotator(yaw=-90), False)
        actor.get_component_by_class(unreal.TextRenderComponent).set_visibility(False)
    position_native_combat_roster(roster)


EXPEDITION_MODULES = {
    "L_Test_ExpeditionBasin": (
        ("Enemy1", "Locomotion", "Locomotion_Wide"),
        ("Enemy2", "Carapace", "Carapace_Plated"),
        ("Enemy3", "Head", "SensoryHead_Broad"),
    ),
    "L_Test_ExpeditionRidge": (
        ("Enemy1", "Head", "SensoryHead_Broad"),
        ("Enemy4", "Locomotion", "Locomotion_Wide"),
        ("Enemy5", "Carapace", "Carapace_Plated"),
    ),
}


def base_native_assembly(assembly):
    frame_id = assembly.get_editor_property("frame").get_editor_property("frame_id")
    weapon, = [mount.get_editor_property("part") for mount in assembly.get_editor_property("mounts")
               if str(mount.get_editor_property("mount_id")) == "Weapon"]
    organ = str(weapon.get_editor_property("part_id")).rsplit("_Organ_", 1)[1]
    path = f"{CATALOG}/Native/Presets/DA_Unit_{frame_id}_{organ}"
    preset = assets.load_asset(path)
    assert preset, path
    return preset


def apply_expedition_modules(roster, variants):
    for index in range(1, 6):
        actor = roster[f"Enemy{index}"]
        actor.set_editor_property("starting_assembly", base_native_assembly(actor.get_editor_property("starting_assembly")))
    folder = f"{CATALOG}/Native"
    for label, mount_id, suffix in variants:
        actor = roster[label]
        assembly = actor.get_editor_property("starting_assembly")
        frame = assembly.get_editor_property("frame")
        frame_id = frame.get_editor_property("frame_id")
        part = assets.load_asset(f"{folder}/Parts/DA_Part_{frame_id}_{suffix}")
        assert part, (label, suffix)
        mounts = assembly.get_editor_property("mounts")
        weapon, = [mount.get_editor_property("part") for mount in mounts
                   if str(mount.get_editor_property("mount_id")) == "Weapon"]
        weapon_name = str(weapon.get_editor_property("part_id")).rsplit("_Organ_", 1)[1]
        mounts = [
            unreal.AssemblyMount(
                mount_id=mount.get_editor_property("mount_id"),
                slot=mount.get_editor_property("slot"),
                part=part if str(mount.get_editor_property("mount_id")) == mount_id else mount.get_editor_property("part"),
            )
            for mount in mounts
        ]
        name = f"{frame_id}_{weapon_name}_{suffix}"
        preset = data_asset(f"{folder}/Presets", f"DA_Unit_{name}", "AssemblyDefinition",
                            display_name=name, frame=frame, mounts=mounts)
        actor.set_editor_property("starting_assembly", preset)


def update_expedition_rosters():
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for name, variants in EXPEDITION_MODULES.items():
        path = f"{MAPS}/{name}"
        if assets.does_asset_exist(path):
            assert levels.load_level(path)
            apply_expedition_modules({actor.get_actor_label(): actor for actor in actors.get_all_level_actors()}, variants)
            assert levels.save_current_level()
            unreal.log(f"EXPEDITION_MODULES_SAVED {name}")



def update_hangar_catalog(allies, allied_parts):
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    path = f"{MAPS}/L_Test_Hangar"
    if assets.does_asset_exist(path):
        assert levels.load_level(path)
        training_class = unreal.load_class(None, "/Script/MechaSRPG.CombatTurnTraining")
        training, = [actor for actor in actors.get_all_level_actors() if actor.get_class() == training_class]
        fields(training, player_assemblies=allies, available_training_parts=allied_parts)
        assert levels.save_current_level()
        unreal.log("MODULAR_HANGAR_CATALOG_SAVED")


def main():
    allies, allied_parts = build_side("Allied", read_frames("Allied"))
    update_hangar_catalog(allies, allied_parts)
    native_source = os.environ.get("MECHA_NATIVE_FULL_EXPORTS")
    if native_source:
        source = Path(native_source)
        native_frames = read_frames("Native", source)
        folder = f"{ROOT}/Environment/BlenderCombat/NativeModules"
        for frame in native_frames:
            import_mesh(str(source / frame["fbx"]), f"SM_{frame['frame_id']}", folder, False)
            for mount in frame["mounts"]:
                for name, filename in mount["parts"].items():
                    import_mesh(str(source / filename), f"SM_{name}", folder, False)
    else:
        native_frames = read_frames("Native")
    enemies, native_parts = build_side("Native", native_frames)
    path = f"{MAPS}/L_Test_ModularCombat"
    if not assets.does_asset_exist(path):
        assert assets.duplicate_asset(f"{MAPS}/L_Test_CombatSlice", path)
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    assert levels.load_level(path)
    roster = {actor.get_actor_label(): actor for actor in actors.get_all_level_actors()}
    for index in range(5):
        actor = roster[f"Ally{index + 1}"]
        actor.set_editor_property("starting_assembly", allies[index * (len(allies) - 1) // 4])
        actor.set_actor_rotation(unreal.Rotator(yaw=90), False)
        actor.get_component_by_class(unreal.TextRenderComponent).set_visibility(False)
    assign_native_combat_roster(roster, enemies)
    assert levels.save_current_level()
    unreal.log("MODULAR_COMBAT_MAP_SAVED")

    assert levels.load_level(f"{MAPS}/L_Test_CombatSlice")
    roster = {actor.get_actor_label(): actor for actor in actors.get_all_level_actors()}
    assign_native_combat_roster(roster, enemies)
    assert levels.save_current_level()
    unreal.log("SORTIE_NATIVE_ROSTER_SAVED")

    hangar_path = f"{MAPS}/L_Test_ModularLoadout"
    if not assets.does_asset_exist(hangar_path):
        assert assets.duplicate_asset(f"{MAPS}/L_Test_WeaponLoadout", hangar_path)
    assert levels.load_level(hangar_path)
    training_class = unreal.load_class(None, "/Script/MechaSRPG.CombatTurnTraining")
    training, = [actor for actor in actors.get_all_level_actors() if actor.get_class() == training_class]
    fields(training, player_assemblies=allies, available_training_parts=allied_parts,
           loadout_save_slot="ModularLoadout",
           opponent_frames=[preset for preset in enemies if preset.get_name() == "DA_Unit_" + str(preset.get_editor_property("frame").get_editor_property("frame_id"))],
           opponent_parts=native_parts)
    fields(training.get_editor_property("unit_b"), starting_assembly=enemies[0],
           left_training_mount="Locomotion", right_training_mount="Carapace")
    assert levels.save_current_level()
    unreal.log("MODULAR_LOADOUT_MAP_SAVED")
    update_expedition_rosters()


def read_frames(side, directory=None):
    directory = directory or EXPORT_ROOT / side / "ModuleFBX"
    return json.loads((directory / f"{side}ModuleExports.json").read_text(encoding="utf-8"))["frames"]


if __name__ == "__main__":
    main()
