"""Render assembled and exploded views from the shipped mesh and socket catalogs."""

import argparse
import json
from pathlib import Path
import sys

import bpy
from mathutils import Vector


ALLIED_OFFSETS = {
    "Body": (0, 0, 0),
    "Head": (0, -0.65, 1.45),
    "LeftArm": (0.72, 0, 0.14),
    "RightArm": (-0.72, 0, 0.14),
    "LeftLeg": (0.36, 0, -0.58),
    "RightLeg": (-0.36, 0, -0.58),
    "Thruster": (0, 0.85, 0.42),
    "Weapon": (-0.45, -0.68, -0.10),
}

NATIVE_OFFSETS = {
    "Body": (0, 0, 0),
    "Locomotion": (0, 0, -0.78),
    "Carapace": (0, 0, 1.08),
    "SensoryHead": (0, -0.94, 0.08),
    "Organ": (1.65, 1.78, 0.32),
}


def parts_for_side(root, side, frame_id):
    side_root = root / side
    if side == "Allied":
        bpy.ops.wm.open_mainfile(filepath=str(side_root / "Allied.blend"))
        name = "AlliedModuleExports.json"
        offsets = ALLIED_OFFSETS
    else:
        bpy.ops.wm.open_mainfile(filepath=str(side_root / "NativeModules.blend"))
        name = "NativeModuleExports.json"
        offsets = NATIVE_OFFSETS
    data = json.loads((side_root / "ModuleFBX" / name).read_text(encoding="utf-8"))
    frame = next(frame for frame in data["frames"] if frame["frame_id"] == frame_id)
    body_name = frame["body"] if side == "Allied" else f"SM_{frame_id}"
    parts = [("Body", body_name, frame.get("body_location_m", (0, 0, 0)))]
    for mount in frame["mounts"]:
        mesh = mount["default_part"]
        if side == "Native":
            mesh = f"SM_{mesh}"
        parts.append((mount["mount_id"], mesh, mount["location_m"]))
    return [(bpy.data.objects[mesh], Vector(location), Vector(offsets[mount])) for mount, mesh, location in parts]


def render_sheet(parts, output, side):
    scene = bpy.data.scenes.new(f"{side} assembly")
    bpy.context.window.scene = scene
    # Keep both views at identical scale and preserve the authored part pivots.
    camera_axis = Vector((3.4, -6.8, 2.5)) if side == "Allied" else Vector((5.7, -4.7, 2.9))
    rotation = (-camera_axis).to_track_quat("-Z", "Y")
    right = rotation @ Vector((1, 0, 0))
    gap = 3.8 if side == "Allied" else 4.5
    points = []
    for sign in (-1, 1):
        for source, mount, offset in parts:
            obj = bpy.data.objects.new(source.name, source.data)
            scene.collection.objects.link(obj)
            obj.location = mount + right * (sign * gap / 2)
            if sign > 0:
                obj.location += offset
            points.extend(obj.location + Vector(corner) for corner in obj.bound_box)

    inv = rotation.inverted()
    view_points = [inv @ point for point in points]
    minimum = Vector(tuple(min(point[i] for point in view_points) for i in range(3)))
    maximum = Vector(tuple(max(point[i] for point in view_points) for i in range(3)))
    center = rotation @ ((minimum + maximum) / 2)
    width, height, _ = maximum - minimum
    aspect = 1600 / 850
    camera_data = bpy.data.cameras.new("Assembly camera")
    camera = bpy.data.objects.new(camera_data.name, camera_data)
    scene.collection.objects.link(camera)
    camera.rotation_euler = rotation.to_euler()
    camera.location = center + camera_axis.normalized() * 15
    camera_data.type = "ORTHO"
    camera_data.ortho_scale = max(width, height * aspect) * 1.2
    scene.camera = camera

    scene.render.engine = "BLENDER_WORKBENCH"
    scene.render.resolution_x = 1600
    scene.render.resolution_y = 850
    scene.render.resolution_percentage = 100
    scene.display.render_aa = "32"
    shading = scene.display.shading
    shading.light = "STUDIO"
    shading.studiolight_rotate_z = 0.35
    shading.color_type = "MATERIAL"
    shading.show_shadows = True
    shading.show_cavity = True
    shading.cavity_type = "BOTH"
    shading.background_type = "WORLD"
    world = bpy.data.worlds.new("Assembly backdrop")
    world.color = (0.055, 0.067, 0.083)
    scene.world = world
    scene.render.image_settings.file_format = "PNG"
    scene.render.filepath = str(output)
    bpy.ops.render.render(write_still=True)
    print(f"ASSEMBLY_SHEET side={side} part_count={len(parts)} output={output}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--side", choices=("Allied", "Native"), required=True)
    parser.add_argument("--frame", required=True)
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1 :])
    root = Path(__file__).resolve().parent.parent
    render_sheet(parts_for_side(root, args.side, args.frame), args.output.resolve(), args.side)


if __name__ == "__main__":
    main()
