"""Build editable biological frames and socket-local parts from the native catalog."""

import argparse
import json
import sys
from pathlib import Path

import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
from build_native import (
    BUILDS, FAMILIES, ORGANS, Surface, build_back, build_head,
    build_locomotion, build_organ, make_materials,
)


def make_asset(surface, key, materials, anchor):
    obj = surface.build(key, materials)
    floor = min(point[2] for point in surface.vertices)
    for vertex in obj.data.vertices:
        vertex.co.x -= anchor[0]
        vertex.co.y -= anchor[1]
        vertex.co.z += floor - anchor[2]
    obj.data.update()
    obj.asset_mark()
    return obj


def build_frame(parent, family, build, traits, materials, position):
    config = FAMILIES[family]
    width, length, height, depth = config["stance"]
    width *= traits[0]
    length *= traits[1]
    height *= traits[2]
    frame_id = f"NativeFrame_{family}_{build}"
    collection = bpy.data.collections.new(frame_id)
    parent.children.link(collection)
    root = bpy.data.objects.new(frame_id, None)
    collection.objects.link(root)
    root.location = position
    root.empty_display_size = 0.15
    root["FrameId"] = frame_id

    locomotion = Surface()
    build_locomotion(locomotion, family, width, length, height, config["pairs"])
    ground = min(point[2] for point in locomotion.vertices)
    body = Surface()
    body.ellipsoid((0, 0, height), (width, length, depth), 0, ridges=0.035)
    frame = make_asset(body, f"SM_{frame_id}", materials, (0, 0, ground))
    collection.objects.link(frame)
    frame.parent = root

    back = Surface()
    build_back(back, family, width, length, height, depth, traits[3])
    head = Surface()
    front_y, front_z = build_head(head, family, width, length, height)
    mounts = []

    def add_mount(mount, anchor, variants):
        socket = bpy.data.objects.new(f"{frame_id}_{mount}_Socket", None)
        collection.objects.link(socket)
        socket.parent = root
        local = (anchor[0], anchor[1], anchor[2] - ground)
        socket.location = local
        socket.empty_display_type = "ARROWS"
        socket.empty_display_size = 0.12
        socket["MountId"] = mount
        interface = f"{frame_id}.{mount}"
        default = next(iter(variants))
        part_ids = []
        for key, surface in variants.items():
            part_id = f"{frame_id}_{mount}_{key}"
            part = make_asset(surface, f"SM_{part_id}", materials, anchor)
            collection.objects.link(part)
            part.parent = socket
            part["PartId"] = part_id
            part["MountInterface"] = interface
            if key != default:
                part.hide_viewport = True
                part.hide_render = True
            part_ids.append(part_id)
        mounts.append({
            "mount_id": mount,
            "interface": interface,
            "location_m": [round(value, 5) for value in local],
            "default_part": part_ids[0],
            "compatible_parts": part_ids,
        })

    wide_locomotion = Surface()
    build_locomotion(wide_locomotion, family, width * 1.28, length, height, config["pairs"])
    plated_back = Surface()
    build_back(plated_back, family, width, length, height, depth, traits[3] * 1.55)
    broad_head = Surface()
    build_head(broad_head, family, width * 1.30, length, height)

    add_mount("Locomotion", (0, 0, height), {"Standard": locomotion, "Wide": wide_locomotion})
    add_mount("Carapace", (0, 0, height + depth), {"Standard": back, "Plated": plated_back})
    add_mount("SensoryHead", (0, front_y, front_z), {"Standard": head, "Broad": broad_head})
    organs = {}
    for organ in ORGANS:
        surface = Surface()
        if family == "A" and organ != "MaceTail":
            surface.limb(
                [(0, length * 0.77, height), (0.05, length * 1.23, height * 0.84),
                 (0.34, length * 1.76, height * 0.63), (0.58, length * 1.96, height * 0.68)],
                [0.23, 0.16, 0.08, 0.012], 0,
            )
        build_organ(surface, organ, width, length, height, front_y, front_z)
        organs[organ] = surface
    add_mount("Organ", (0, 0, height), organs)
    return {"frame_id": frame_id, "family": family, "build": build, "mounts": mounts}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    output = parser.parse_args(sys.argv[sys.argv.index("--") + 1:]).output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    frames = []
    for row, (family, config) in enumerate(FAMILIES.items()):
        parent = bpy.data.collections.new(config["name"])
        scene.collection.children.link(parent)
        materials = make_materials(family, config["palette"])
        for col, (build, traits) in enumerate(BUILDS.items()):
            frames.append(build_frame(parent, family, build, traits, materials, (col * 5, row * -6, 0)))

    bpy.context.view_layer.update()
    for obj in bpy.data.objects:
        if obj.type != "MESH":
            continue
        assert obj.data.vertices and obj.asset_data, obj.name
        if obj.get("MountInterface"):
            assert obj.parent and obj.parent.get("MountId"), obj.name
            assert obj.location.length < 1e-6, obj.name
    part_count = sum(len(mount["compatible_parts"]) for frame in frames for mount in frame["mounts"])
    assert len(frames) == 18 and part_count == 216
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type == "VIEW_3D":
                area.spaces.active.region_3d.view_location = (12.5, -6, 0)
                area.spaces.active.region_3d.view_distance = 36
                area.spaces.active.shading.color_type = "MATERIAL"

    bpy.ops.wm.save_as_mainfile(filepath=str(output / "NativeModules.blend"), compress=True)
    (output / "NativeModulesManifest.json").write_text(
        json.dumps({"frames": frames, "frame_count": len(frames), "part_count": part_count}, indent=2) + "\n",
        encoding="utf-8",
    )
    print(f"NATIVE_MODULES_OK frames={len(frames)} modules={part_count}")


if __name__ == "__main__":
    main()
