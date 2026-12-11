"""Build the settled outpost state from the existing tracked carrier scene."""
import argparse
import sys
from pathlib import Path

import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
from build_expedition_carrier import block, bounds


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    out = parser.parse_args(sys.argv[sys.argv.index("--") + 1:]).output.resolve()
    out.mkdir(parents=True, exist_ok=True)

    scene = bpy.context.scene
    carrier = [obj for obj in scene.collection.objects if obj.type == "MESH" and obj.name != "PreviewGround"]
    unchanged = {obj.name: obj.matrix_world.copy() for obj in carrier}
    chassis = bpy.data.objects["Chassis"]
    deck = bpy.data.objects["LoadingDeck"]
    assert chassis in carrier and deck in carrier and len(carrier) > 10

    # The embarked units deploy from the carrier once it becomes a stationary core.
    for collection in scene.collection.children:
        if collection.name.startswith("Allied_"):
            collection.hide_render = True
            collection.hide_viewport = True

    graphite = bpy.data.materials["CarrierGraphite"]
    ochre = bpy.data.materials["IndustrialOchre"]
    steel = bpy.data.materials["DeckSteel"]
    glass = bpy.data.materials["BridgeGlass"]
    width = deck.dimensions.x
    length = deck.dimensions.y
    deck_top = deck.location.z + deck.dimensions.z / 2
    modules = []
    feet = []
    for side in (-1, 1):
        x = side * (width / 2 + 1.30)
        for end in (-1, 1):
            y = end * length * 0.33
            modules.append(block(f"Outrigger_{side}_{end}", (side * (width / 2 + 0.50), y, 1.20),
                                 (1.70, 0.58, 0.38), graphite))
            modules.append(block(f"Jack_{side}_{end}", (x, y, 0.68), (0.46, 0.50, 1.20), ochre))
            feet.append(block(f"Foot_{side}_{end}", (x, y, 0.09), (1.05, 1.00, 0.18), steel))

        y = length * 0.10
        x = side * (width / 2 + 1.00)
        modules.append(block(f"ServiceWing_{side}", (x, y, deck_top + 0.65), (2.35, 3.10, 1.30), ochre))
        modules.append(block(f"ServiceRoof_{side}", (x, y, deck_top + 1.38), (2.47, 3.22, 0.16), graphite))
        modules.append(block(f"ServiceGlazing_{side}", (x, y - 1.57, deck_top + 0.91),
                             (1.85, 0.06, 0.30), glass))
        modules.append(block(f"ServiceDeckSupport_{side}", (x, y - 1.1, 0.79), (0.44, 0.44, 1.58), steel))

    modules.extend((
        block("CoreHousing", (0, length * 0.16, deck_top + 0.92), (2.05, 2.20, 1.84), graphite),
        block("CoreIntake", (0, length * 0.16 - 1.12, deck_top + 0.67), (1.32, 0.08, 0.64), glass),
        block("CoreMast", (0, length * 0.16, deck_top + 2.38), (0.38, 0.43, 1.25), ochre),
        block("MastAntenna", (0, length * 0.16, deck_top + 3.12), (1.16, 0.19, 0.18), graphite),
    ))
    modules.extend(feet)
    collection = bpy.data.collections.new("SettlementModules")
    scene.collection.children.link(collection)
    for obj in modules:
        scene.collection.objects.unlink(obj)
        collection.objects.link(obj)

    bpy.context.view_layer.update()
    assert all(obj.matrix_world == unchanged[obj.name] for obj in carrier)
    assert len(feet) == 4
    for foot in feet:
        assert abs(bounds([foot])[0][2]) < 1e-6, foot.name
    assert all(collection.hide_render for collection in scene.collection.children if collection.name.startswith("Allied_"))

    bpy.ops.object.select_all(action="DESELECT")
    for obj in carrier + modules:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = chassis
    bpy.ops.export_scene.fbx(filepath=str(out / "SM_ExpeditionSettlement.fbx"), use_selection=True, object_types={"MESH"})
    bpy.ops.object.select_all(action="DESELECT")
    scene.camera.rotation_euler = (Vector((0, -0.5, 0.75)) - scene.camera.location).to_track_quat("-Z", "Y").to_euler()
    scene.render.filepath = str(out / "ExpeditionSettlement.png")
    bpy.ops.wm.save_as_mainfile(filepath=str(out / "ExpeditionSettlement.blend"), compress=True)
    bpy.ops.render.render(write_still=True)
    print(f"SETTLEMENT_BLOCKOUT_OK shared_hull_objects={len(carrier)} deployed_modules={len(modules)} ground_feet={len(feet)}")


if __name__ == "__main__":
    main()
