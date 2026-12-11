"""Import allied catalog meshes and assemble a multi-frame preview in Unreal."""

import json
import os
import sys
from pathlib import Path

import unreal

sys.path.insert(0, str(Path(__file__).resolve().parent))
from import_combat_art import MAPS, actors, assets, import_mesh, levels, spawn
from import_native_modules import attach_module


DEST = "/Game/MechaSRPG/Environment/BlenderCombat/AlliedModules"
MAP = f"{MAPS}/L_Test_AlliedModules"


def main():
    source = Path(os.environ["MECHA_ALLIED_MODULE_EXPORTS"])
    data = json.loads((source / "AlliedModuleExports.json").read_text(encoding="utf-8"))
    meshes = {
        part_id: import_mesh(str(source / meta["fbx"]), part_id, DEST, False)
        for part_id, meta in data["meshes"].items()
    }
    assert len(meshes) == 144
    if assets.does_asset_exist(MAP):
        raise FileExistsError(f"Use a fresh verification copy before creating {MAP} again")
    assert levels.new_level(MAP, False)
    floor = spawn(unreal.StaticMeshActor, "AlliedModuleFloor", unreal.Vector(0, 0, -50))
    floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
    floor.set_actor_scale3d(unreal.Vector(22, 24, 1))
    light = spawn(unreal.DirectionalLight, "AlliedModuleLight", unreal.Vector(0, 0, 500),
                  unreal.Rotator(pitch=-55, yaw=165))
    light.get_component_by_class(unreal.DirectionalLightComponent).set_mobility(unreal.ComponentMobility.MOVABLE)
    spawn(unreal.SkyLight, "AlliedModuleFill", unreal.Vector(0, 0, 400))
    spawn(unreal.PlayerStart, "AlliedModuleView", unreal.Vector(1250, 0, 440),
          unreal.Rotator(pitch=-14, yaw=180))
    for row, family in enumerate(("A", "B", "C")):
        available = [frame for frame in data["frames"] if frame["family"] == family]
        for col, frame in enumerate((available[0], available[-1])):
            x, y = (1 - 2 * col) * 170, (row - 1) * 390
            px, py, pz = frame["body_location_m"]
            body = spawn(unreal.StaticMeshActor, frame["frame_id"], unreal.Vector(x, y, pz * 100),
                         unreal.Rotator(yaw=-60))
            body.static_mesh_component.set_static_mesh(meshes[frame["body"]])
            body.static_mesh_component.set_collision_profile_name("NoCollision")
            for mount in frame["mounts"]:
                mx, my, mz = mount["location_m"]
                local_mount = {
                    **mount, "interface": f"{family}.{mount['mount_id']}",
                    "location_m": (mx - px, my - py, mz - pz),
                }
                selected = mount["default_part"]
                if col and mount["mount_id"] in ("Head", "Weapon"):
                    selected = next(option for option in mount["compatible_parts"] if option != selected)
                child = attach_module(body, local_mount, selected, meshes)
                assert child.get_attach_parent_actor() == body
    actors.clear_actor_selection_set()
    assert levels.save_current_level()
    unreal.log(f"ALLIED_MODULE_MAP_SAVED frames=6 meshes={len(meshes)}")


if __name__ == "__main__":
    main()
