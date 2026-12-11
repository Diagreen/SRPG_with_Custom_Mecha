"""Export the allied catalog as independent meshes, and define frame compatibility."""

import argparse
import json
import sys
from pathlib import Path

import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_native_modules import export_local_mesh


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
    source = Path(bpy.data.filepath).with_name("AlliedManifest.json")
    manifest = json.loads(source.read_text(encoding="utf-8"))
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    meshes = {}
    for entry in manifest["parts"]:
        part_id = entry["object"]
        folder = out / entry["family"]
        folder.mkdir(exist_ok=True)
        filepath = folder / f"{part_id}.fbx"
        export_local_mesh(bpy.data.objects[part_id], filepath)
        meshes[part_id] = {
            "mount": entry["mount"],
            "family": entry["family"],
            "fbx": filepath.relative_to(out).as_posix(),
        }

    frames = []
    for preview in manifest["representatives"]:
        family = preview["family"]
        body_pivot = preview["sockets_m"]["Body"]
        mounts = []
        for mount, position in preview["sockets_m"].items():
            if mount == "Body":
                continue
            options = [
                asset for asset, meta in meshes.items()
                if meta["family"] == family and meta["mount"] == mount
            ]
            default = preview["objects"][mount]
            assert default in options, (family, mount)
            mounts.append({
                "mount_id": mount,
                "location_m": position,
                "default_part": default,
                "compatible_parts": options,
            })
        for asset, meta in meshes.items():
            if meta["family"] == family and meta["mount"] == "Body":
                frames.append({
                    "frame_id": asset.removeprefix("SM_"),
                    "family": family,
                    "body": asset,
                    "body_location_m": body_pivot,
                    "mounts": mounts,
                })

    if len(meshes) != 144 or len(frames) != 18:
        raise ValueError(f"Unexpected catalog counts: {len(meshes)} meshes for {len(frames)} frames")
    (out / "AlliedModuleExports.json").write_text(
        json.dumps({"frames": frames, "meshes": meshes}, indent=2) + "\n", encoding="utf-8",
    )
    print(f"ALLIED_MODULE_EXPORTS_OK frames={len(frames)} meshes={len(meshes)}")


if __name__ == "__main__":
    main()
