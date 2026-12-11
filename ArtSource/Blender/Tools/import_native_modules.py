"""Import independently authored native frames and mount-local meshes."""

import json
import os
import sys
from pathlib import Path

import unreal

sys.path.insert(0, str(Path(__file__).resolve().parent))
from import_combat_art import MAPS, actors, assets, import_mesh, levels, spawn


DEST = "/Game/MechaSRPG/Environment/BlenderCombat/NativeModules"
MAP = f"{MAPS}/L_Test_NativeModules"
RULE = unreal.AttachmentRule.KEEP_RELATIVE


def attach_module(frame_actor, mount, part_id, meshes):
    # Match the assembly manifest before touching the level.
    if part_id not in mount["compatible_parts"]:
        raise ValueError(f"{part_id} is incompatible with {mount['interface']}")
    part = spawn(unreal.StaticMeshActor, part_id, unreal.Vector())
    part.static_mesh_component.set_static_mesh(meshes[part_id])
    part.static_mesh_component.set_collision_profile_name("NoCollision")
    assert part.attach_to_actor(frame_actor, "", RULE, RULE, RULE, False)
    x, y, z = mount["location_m"]
    part.set_actor_relative_location(unreal.Vector(x * 100, -y * 100, z * 100), False, True)
    return part


def main():
    source = Path(os.environ["MECHA_NATIVE_MODULE_EXPORTS"])
    data = json.loads((source / "NativeModuleExports.json").read_text(encoding="utf-8"))
    meshes = {}
    for frame in data["frames"]:
        frame_id = frame["frame_id"]
        meshes[frame_id] = import_mesh(str(source / frame["fbx"]), f"SM_{frame_id}", DEST, False)
        for mount in frame["mounts"]:
            for part_id, fbx in mount["parts"].items():
                meshes[part_id] = import_mesh(str(source / fbx), f"SM_{part_id}", DEST, False)
    assert len(meshes) == data["mesh_count"]

    if assets.does_asset_exist(MAP):
        raise FileExistsError(f"Use a fresh verification copy before creating {MAP} again")
    assert levels.new_level(MAP, False)
    floor = spawn(unreal.StaticMeshActor, "NativeModuleFloor", unreal.Vector(0, 0, -50))
    floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
    floor.set_actor_scale3d(unreal.Vector(22, 24, 1))
    light = spawn(unreal.DirectionalLight, "NativeModuleLight", unreal.Vector(0, 0, 500),
                  unreal.Rotator(pitch=-55, yaw=-30))
    light.get_component_by_class(unreal.DirectionalLightComponent).set_mobility(unreal.ComponentMobility.MOVABLE)
    spawn(unreal.SkyLight, "NativeModuleFill", unreal.Vector(0, 0, 400))
    spawn(unreal.PlayerStart, "NativeModuleView", unreal.Vector(1380, 0, 520),
          unreal.Rotator(pitch=-17, yaw=180))
    for i, frame in enumerate(data["frames"]):
        frame_id = frame["frame_id"]
        x, y = (1 - (i % 2) * 2) * 180, (i // 2 - 1) * 430
        root = spawn(unreal.StaticMeshActor, frame_id, unreal.Vector(x, y, 0), unreal.Rotator(yaw=-24))
        root.static_mesh_component.set_static_mesh(meshes[frame_id])
        root.static_mesh_component.set_collision_profile_name("NoCollision")
        for mount in frame["mounts"]:
            selected = mount["default_part"]
            if i % 2 and mount["mount_id"] == "Organ":
                selected = mount["compatible_parts"][-1]
            part = attach_module(root, mount, selected, meshes)
            assert part.get_attach_parent_actor() == root
    actors.clear_actor_selection_set()
    assert levels.save_current_level()
    unreal.log(f"NATIVE_MODULE_MAP_SAVED frames={len(data['frames'])} meshes={len(meshes)}")


if __name__ == "__main__":
    main()
