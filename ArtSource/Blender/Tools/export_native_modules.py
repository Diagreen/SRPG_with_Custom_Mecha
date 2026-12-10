"""Export native frame and module meshes with mount-local pivots."""

import argparse
import json
import sys
from pathlib import Path

import bpy
from mathutils import Matrix


def export_local_mesh(obj, path):
    # Export a temporary unparented object so a gallery placement or socket
    # offset cannot be baked into the mesh's attachment coordinates.
    copy = obj.copy()
    copy.parent = None
    copy.matrix_basis = Matrix.Identity(4)
    copy.hide_viewport = False
    copy.hide_render = False
    bpy.context.scene.collection.objects.link(copy)
    try:
        bpy.ops.object.select_all(action="DESELECT")
        copy.select_set(True)
        bpy.context.view_layer.objects.active = copy
        result = bpy.ops.export_scene.fbx(
            filepath=str(path), use_selection=True, object_types={"MESH"},
            apply_unit_scale=True, apply_scale_options="FBX_SCALE_UNITS",
            axis_forward="-Y", axis_up="Z", mesh_smooth_type="FACE",
            use_triangles=True, add_leaf_bones=False,
        )
        if "FINISHED" not in result or not path.is_file() or path.stat().st_size == 0:
            raise RuntimeError(f"Could not export {obj.name}: {path}")
    finally:
        bpy.data.objects.remove(copy, do_unlink=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--frame", action="append", help="Export only this ID. Repeat for multiple frames.")
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
    source = Path(bpy.data.filepath).with_name("NativeModulesManifest.json")
    manifest = json.loads(source.read_text(encoding="utf-8"))
    frames = [frame for frame in manifest["frames"] if not args.frame or frame["frame_id"] in args.frame]
    if not frames or args.frame and set(args.frame) != {frame["frame_id"] for frame in frames}:
        parser.error("Unknown frame ID")

    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    exported = 0
    for frame in frames:
        frame_id = frame["frame_id"]
        folder = output / frame_id
        folder.mkdir(exist_ok=True)
        frame["fbx"] = f"{frame_id}/SM_{frame_id}.fbx"
        export_local_mesh(bpy.data.objects[f"SM_{frame_id}"], output / frame["fbx"])
        exported += 1
        for mount in frame["mounts"]:
            mount["parts"] = {}
            for part_id in mount["compatible_parts"]:
                filepath = f"{frame_id}/SM_{part_id}.fbx"
                part = bpy.data.objects[f"SM_{part_id}"]
                if part["MountInterface"] != mount["interface"]:
                    raise ValueError(f"Mount interface mismatch for {part_id}")
                export_local_mesh(part, output / filepath)
                mount["parts"][part_id] = filepath
                exported += 1

    (output / "NativeModuleExports.json").write_text(
        json.dumps({
            "space": "Blender meters, Z up, local -Y front, FBX unit metadata enabled",
            "frames": frames, "mesh_count": exported,
        }, indent=2) + "\n",
        encoding="utf-8",
    )
    print(f"NATIVE_MODULE_EXPORTS_OK frames={len(frames)} meshes={exported}")


if __name__ == "__main__":
    main()
