"""Build a tracked carrier blockout around five unchanged allied catalog assemblies."""
import argparse
import json
import math
import sys
from pathlib import Path

import bpy
from mathutils import Vector


def material(name, color):
    result = bpy.data.materials.new(name)
    result.diffuse_color = (*color, 1)
    return result


def block(name, location, dimensions, surface):
    bpy.ops.mesh.primitive_cube_add(size=1, location=location)
    obj = bpy.context.object
    obj.name = name
    obj.dimensions = dimensions
    obj.data.materials.append(surface)
    return obj


def bounds(objects):
    vertices = [obj.matrix_world @ Vector(point) for obj in objects for point in obj.bound_box]
    return [min(p[i] for p in vertices) for i in range(3)], [max(p[i] for p in vertices) for i in range(3)]


def import_assembly(frame, catalog, exports):
    parts = [(frame["body"], frame["body_location_m"])]
    parts.extend((mount["default_part"], mount["location_m"]) for mount in frame["mounts"])
    objects = []
    for part, socket in parts:
        bpy.ops.import_scene.fbx(filepath=str(exports / catalog["meshes"][part]["fbx"]))
        obj, = [obj for obj in bpy.context.selected_objects if obj.type == "MESH"]
        obj.location += Vector(socket)
        objects.append(obj)
    collection = bpy.data.collections.new(frame["frame_id"])
    bpy.context.scene.collection.children.link(collection)
    for obj in objects:
        for previous in tuple(obj.users_collection):
            previous.objects.unlink(obj)
        collection.objects.link(obj)
    bpy.context.view_layer.update()
    return objects


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("allied_exports", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
    exports = args.allied_exports.resolve()
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    catalog = json.loads((exports / "AlliedModuleExports.json").read_text(encoding="utf-8"))
    frames = {frame["frame_id"]: frame for frame in catalog["frames"]}
    roster = ("Allied_A_Body_Standard", "Allied_B_Body_HeatBank", "Allied_C_Body_HeavyPlate",
              "Allied_A_Body_RollCage", "Allied_C_Body_Wedge")

    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    assemblies = [import_assembly(frames[name], catalog, exports) for name in roster]
    measurements = [bounds(unit) for unit in assemblies]
    max_width = max(hi[0] - lo[0] for lo, hi in measurements)
    bay_clearance = 0.60
    lane_width = 1.20
    bay_width = max_width + 2 * bay_clearance
    deck_width = bay_width + lane_width + 0.4
    deck_length = sum(hi[1] - lo[1] for lo, hi in measurements) + (len(roster) + 1) * bay_clearance
    deck_z = 1.65
    x_center = -lane_width / 2
    y = -deck_length / 2 + bay_clearance
    hull = material("CarrierGraphite", (0.09, 0.12, 0.15))
    deck = material("DeckSteel", (0.24, 0.28, 0.31))
    ochre = material("IndustrialOchre", (0.80, 0.38, 0.07))
    window = material("BridgeGlass", (0.08, 0.52, 0.51))
    ground = material("Limestone", (0.60, 0.55, 0.48))

    carrier = [
        block("Chassis", (0, 0.65, 1.02), (deck_width - 0.35, deck_length + 1.8, 0.95), hull),
        block("LoadingDeck", (0, 0, deck_z - 0.12), (deck_width, deck_length, 0.24), deck),
        block("RearCitadel", (0, deck_length / 2 + 0.75, 2.1), (deck_width, 1.5, 1.15), ochre),
        block("Bridge", (deck_width * 0.24, deck_length / 2 + 0.75, 2.92), (1.65, 1.4, 0.65), hull),
        block("BridgeGlazing", (deck_width * 0.24, deck_length / 2 + 0.03, 2.97), (1.5, 0.06, 0.32), window),
    ]
    for side in (-1, 1):
        x = side * (deck_width / 2 - 0.35)
        for bogie in (-1, 1):
            carrier.append(block(f"Track_{side}_{bogie}", (x, bogie * deck_length / 4, 0.40),
                                 (0.86, deck_length * 0.42, 0.8), hull))
        carrier.append(block(f"Rail_{side}", (side * (deck_width / 2 - 0.10), 0, deck_z + 0.18),
                             (0.10, deck_length, 0.36), ochre))

    ramp_run = 5.6
    ramp_angle = math.atan2(deck_z, ramp_run)
    ramp = block("LoadingRamp", (x_center, -(deck_length + ramp_run) / 2, deck_z / 2),
                 (bay_width, math.hypot(ramp_run, deck_z), 0.14), deck)
    ramp.rotation_euler.x = ramp_angle
    carrier.append(ramp)
    for index, (unit, (lo, hi)) in enumerate(zip(assemblies, measurements), 1):
        center = Vector((x_center, y + (hi[1] - lo[1]) / 2, deck_z))
        offset = center - Vector(((lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, lo[2]))
        for obj in unit:
            obj.location += offset
        bpy.context.view_layer.update()
        lower, upper = bounds(unit)
        assert lower[1] >= y - 1e-5 and upper[1] < deck_length / 2
        assert abs(lower[2] - deck_z) < 1e-5
        assert lower[0] > x_center - bay_width / 2 and upper[0] < x_center + bay_width / 2
        for side in (-1, 1):
            carrier.append(block(f"Berth_{index}_{side}", (x_center + side * (bay_width / 2 - 0.1), center.y, deck_z + 0.004),
                                 (0.07, hi[1] - lo[1] + 0.28, 0.008), ochre))
        y = upper[1] + bay_clearance

    bpy.ops.object.select_all(action="DESELECT")
    for obj in carrier:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = carrier[0]
    bpy.ops.export_scene.fbx(filepath=str(out / "SM_ExpeditionCarrier.fbx"), use_selection=True, object_types={"MESH"})
    block("PreviewGround", (0, 0, -0.08), (200, 200, 0.16), ground)
    bpy.ops.object.camera_add(location=(17, -21, 20))
    camera = bpy.context.object
    camera.rotation_euler = (Vector((0, -0.9, 0.6)) - camera.location).to_track_quat("-Z", "Y").to_euler()
    camera.data.type = "ORTHO"
    camera.data.ortho_scale = deck_length + ramp_run + 4.5
    scene.camera = camera
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.display.shading.light = "STUDIO"
    scene.display.shading.color_type = "MATERIAL"
    scene.display.shading.show_shadows = True
    scene.display.shading.show_cavity = True
    scene.render.resolution_x = 1280
    scene.render.resolution_y = 900
    scene.render.resolution_percentage = 100
    scene.render.filepath = str(out / "ExpeditionCarrierDeck.png")
    bpy.ops.wm.save_as_mainfile(filepath=str(out / "ExpeditionCarrier.blend"), compress=True)
    bpy.ops.render.render(write_still=True)
    print(f"CARRIER_DECK_OK roster={len(roster)} deck={deck_width:.2f}x{deck_length:.2f}m "
          f"ramp={bay_width:.2f}m at {math.degrees(ramp_angle):.1f}deg max_mech_width={max_width:.2f}m")


if __name__ == "__main__":
    main()
