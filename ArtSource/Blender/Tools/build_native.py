"""Build the native creature library and representative Unreal FBX meshes."""

import argparse
import hashlib
import json
import math
import sys
from pathlib import Path

import bpy
from mathutils import Vector


FAMILIES = {
    "A": {
        "name": "FerricRidge",
        "palette": ((0.30, 0.057, 0.025), (0.56, 0.18, 0.06),
                    (0.68, 0.49, 0.26), (0.13, 0.026, 0.018), (0.89, 0.31, 0.055)),
        "stance": (0.47, 0.89, 0.73, 0.43),
        "pairs": 2,
    },
    "B": {
        "name": "ChalkSkitter",
        "palette": ((0.10, 0.26, 0.24), (0.37, 0.61, 0.52),
                    (0.69, 0.79, 0.65), (0.18, 0.067, 0.048), (0.91, 0.40, 0.22)),
        "stance": (0.61, 0.73, 0.46, 0.32),
        "pairs": 3,
    },
    "C": {
        "name": "BasaltBulwark",
        "palette": ((0.15, 0.095, 0.14), (0.27, 0.17, 0.25),
                    (0.47, 0.36, 0.44), (0.12, 0.042, 0.09), (0.82, 0.26, 0.05)),
        "stance": (0.66, 0.91, 0.50, 0.45),
        "pairs": 2,
    },
}

# Width, length, standing height and plate bulk are independent lineage traits.
BUILDS = {
    "Runner": (0.84, 1.07, 1.15, 0.84),
    "Crawler": (1.12, 1.03, 0.73, 1.02),
    "Burrower": (0.95, 1.19, 0.83, 1.27),
    "Pouncer": (0.88, 0.92, 1.38, 0.90),
    "Sentinel": (1.28, 1.05, 1.02, 1.21),
    "Elder": (1.32, 1.25, 1.18, 1.36),
}

ORGANS = {
    "ThroatSac": "single external throat bladder",
    "DorsalCluster": "paired dorsal bladder clusters",
    "ShearCrest": "paired sagittal shears",
    "Probe": "extended segmented sensory proboscis",
    "Hook": "recurved lateral grasping hooks",
    "MaceTail": "long club-ended tail",
}

MATERIAL_ROLES = ("Hide", "Shell", "Bone", "Membrane", "Glow")


class Surface:
    """Collect closed organic volumes into one portable static mesh."""

    def __init__(self):
        self.vertices = []
        self.faces = []
        self.material_ids = []

    def vertex(self, position):
        self.vertices.append(tuple(position))
        return len(self.vertices) - 1

    def face(self, indices, material):
        self.faces.append(indices)
        self.material_ids.append(material)

    def ellipsoid(self, center, radii, material, tilt=0.0, ridges=0.0, sides=16, rings=9):
        """Build a polar surface with optional ridging around the shell."""
        cx, cy, cz = center
        rx, ry, rz = radii
        cos_tilt, sin_tilt = math.cos(tilt), math.sin(tilt)

        def coordinate(x, y, z):
            return cx + x, cy + y * cos_tilt - z * sin_tilt, cz + y * sin_tilt + z * cos_tilt

        bottom = self.vertex(coordinate(0.0, 0.0, -rz))
        layers = []
        for latitude in range(1, rings):
            phi = -math.pi / 2 + latitude * math.pi / rings
            layer = []
            for longitude in range(sides):
                theta = longitude * math.tau / sides
                contour = math.cos(phi) * (1 + ridges * math.cos(theta * 4))
                layer.append(self.vertex(coordinate(
                    rx * contour * math.cos(theta),
                    ry * contour * math.sin(theta),
                    rz * math.sin(phi),
                )))
            layers.append(layer)
        top = self.vertex(coordinate(0.0, 0.0, rz))
        for k in range(sides):
            next_k = (k + 1) % sides
            self.face((bottom, layers[0][next_k], layers[0][k]), material)
            for lower, upper in zip(layers, layers[1:]):
                self.face((lower[k], lower[next_k], upper[next_k], upper[k]), material)
            self.face((layers[-1][k], layers[-1][next_k], top), material)

    def limb(self, points, radii, material, sides=9):
        """Join a sequence of tapered rings along a curved appendage."""
        spine = [Vector(point) for point in points]
        layers = []
        for index, (point, radius) in enumerate(zip(spine, radii)):
            tangent = spine[min(index + 1, len(spine) - 1)] - spine[max(index - 1, 0)]
            tangent.normalize()
            reference = Vector((0, 0, 1))
            if abs(tangent.dot(reference)) > 0.92:
                reference = Vector((0, 1, 0))
            x_axis = reference.cross(tangent).normalized()
            y_axis = tangent.cross(x_axis)
            layer = []
            for k in range(sides):
                angle = math.tau * k / sides
                direction = x_axis * math.cos(angle) + y_axis * math.sin(angle)
                layer.append(self.vertex(point + direction * radius))
            layers.append(layer)
        self.face(tuple(reversed(layers[0])), material)
        for lower, upper in zip(layers, layers[1:]):
            for k in range(sides):
                next_k = (k + 1) % sides
                self.face((lower[k], lower[next_k], upper[next_k], upper[k]), material)
        self.face(tuple(layers[-1]), material)

    def build(self, name, materials):
        mesh = bpy.data.meshes.new(name)
        min_z = min(vertex[2] for vertex in self.vertices)
        mesh.from_pydata([(x, y, z - min_z) for x, y, z in self.vertices], [], self.faces)
        for material in materials:
            mesh.materials.append(material)
        for polygon, material in zip(mesh.polygons, self.material_ids):
            polygon.material_index = material
            polygon.use_smooth = len(polygon.vertices) < 5
        mesh.update()
        return bpy.data.objects.new(name, mesh)


def make_materials(family, palette):
    result = []
    for index, (role, color) in enumerate(zip(MATERIAL_ROLES, palette)):
        material = bpy.data.materials.new(f"MAT_Native_{family}_{role}")
        material.diffuse_color = (*color, 1)
        material.roughness = 0.48 if role == "Membrane" else 0.72
        material.use_nodes = True
        surface = material.node_tree.nodes.get("Principled BSDF")
        surface.inputs["Base Color"].default_value = (*color, 1)
        surface.inputs["Roughness"].default_value = material.roughness
        if index == 4:
            surface.inputs["Emission Color"].default_value = (*color, 1)
            surface.inputs["Emission Strength"].default_value = 0.20
        result.append(material)
    return result


def build_locomotion(surface, family, width, length, height, pairs):
    thickness = {"A": 0.13, "B": 0.075, "C": 0.19}[family]
    spread = {"A": 1.24, "B": 1.62, "C": 1.20}[family]
    for side in (-1, 1):
        for leg in range(pairs):
            station = leg / (pairs - 1)
            root_y = length * (-0.60 + 1.22 * station)
            step = length * (-0.28 + 0.54 * station)
            knee_height = height * (0.84 if family == "B" else 0.62)
            foot_x = side * width * spread
            foot_y = root_y + step
            surface.limb(
                [(side * width * 0.76, root_y, height * 0.88),
                 (side * width * (1.46 if family == "B" else 1.13), root_y + step * 0.43, knee_height),
                 (foot_x, foot_y - 0.04, 0.12),
                 (foot_x, foot_y - 0.13, 0.068)],
                [thickness * 1.24, thickness, thickness * 0.68, thickness * 0.54], 0,
            )
            surface.ellipsoid((side * width * 1.03, root_y + step * 0.30, knee_height),
                              (thickness * 1.1, thickness * 1.28, thickness * 0.80), 1)
            for toe in (-1, 1):
                claw_x = foot_x + toe * thickness * 0.51
                surface.limb([(claw_x, foot_y - 0.07, 0.09),
                              (claw_x + toe * 0.03, foot_y - 0.16, 0.048),
                              (claw_x + toe * 0.04, foot_y - 0.23, 0.018)],
                             [thickness * 0.38, thickness * 0.28, 0.010], 2, sides=7)


def build_back(surface, family, width, length, height, depth, plate_bulk):
    if family == "A":
        for ridge in range(7):
            y = length * (-0.62 + ridge * 0.22)
            base_z = height + depth * (0.79 + 0.22 * math.sin(ridge * math.pi / 7))
            profile = plate_bulk * (0.13 + 0.07 * math.sin(ridge * math.pi / 7))
            surface.limb([(0, y, base_z), (0, y + 0.08, base_z + profile),
                          (0, y + 0.20, base_z + profile * 1.25)],
                         [0.09, 0.05, 0.008], 2)
            for side in (-1, 1):
                surface.ellipsoid((side * width * 0.62, y, base_z - depth * 0.47),
                                  (width * 0.41, length * 0.17, depth * 0.24), 1, tilt=0.25)
    elif family == "B":
        for plate in range(5):
            y = length * (-0.55 + plate * 0.28)
            size = 1.0 - 0.15 * abs(2 - plate)
            surface.ellipsoid((0, y, height + depth * 0.57),
                              (width * size, length * 0.32, depth * 0.92 * plate_bulk),
                              1 if plate % 2 else 2, tilt=0.14, ridges=0.045)
    else:
        surface.ellipsoid((0, 0.07 * length, height + depth * 0.59),
                          (width * 1.13, length * 0.97, depth * plate_bulk), 1, ridges=0.06)
        for row in range(4):
            y = length * (-0.58 + row * 0.34)
            for column in (-1, 0, 1):
                surface.ellipsoid((column * width * 0.60, y,
                                   height + depth * (1.18 - abs(column) * 0.22)),
                                  (width * 0.46, length * 0.24, depth * 0.28 * plate_bulk),
                                  2, tilt=0.12, ridges=0.11)


def build_head(surface, family, width, length, height):
    front_y = -length * (0.96 if family == "B" else 1.14)
    front_z = height * (0.76 if family == "B" else 0.87)
    head_size = 0.73 if family == "B" else 1.0
    surface.ellipsoid((0, front_y + 0.12, front_z),
                      (width * 0.66 * head_size, length * 0.43, width * 0.40), 0, tilt=-0.17)
    surface.ellipsoid((0, front_y - 0.19, front_z - 0.036),
                      (width * 0.44 * head_size, length * 0.31, width * 0.21), 3, tilt=0.18)
    for side in (-1, 1):
        surface.ellipsoid((side * width * 0.43 * head_size, front_y - 0.03, front_z + 0.08),
                          (0.057, 0.078, 0.058), 4, sides=12, rings=7)
        horn_length = length * (0.18 if family == "B" else 0.33)
        surface.limb([(side * width * 0.26, front_y - 0.21, front_z - 0.11),
                      (side * width * 0.43, front_y - horn_length, front_z - 0.16),
                      (side * width * 0.48, front_y - horn_length * 1.65, front_z - 0.09)],
                     [0.060, 0.039, 0.008], 2, sides=8)
    return front_y, front_z


def build_organ(surface, organ, width, length, height, front_y, front_z):
    if organ == "ThroatSac":
        surface.ellipsoid((0, front_y - 0.06, front_z - 0.20),
                          (width * 0.39, length * 0.25, height * 0.26), 4, ridges=0.09)
    elif organ == "DorsalCluster":
        for side in (-1, 1):
            for row in range(3):
                size = 1 - row * 0.13
                surface.ellipsoid((side * width * 0.51, length * (0.02 + row * 0.25), height * 1.69),
                                  (width * 0.26 * size, length * 0.21 * size, height * 0.29 * size),
                                  4 if row != 1 else 3, tilt=0.12)
    elif organ == "ShearCrest":
        for side in (-1, 1):
            surface.limb([(side * width * 0.32, -length * 0.40, height * 1.49),
                          (side * width * 0.43, -length * 0.66, height * 2.02),
                          (side * width * 0.54, -length * 1.09, height * 2.15)],
                         [width * 0.16, width * 0.10, 0.012], 2)
    elif organ == "Probe":
        probe = [(0, front_y - length * 0.31, front_z - 0.01),
                 (0, front_y - length * 0.70, front_z - 0.03),
                 (0, front_y - length * 1.02, front_z + 0.06),
                 (0, front_y - length * 1.28, front_z + 0.18)]
        surface.limb(probe, [width * 0.20, width * 0.12, width * 0.07, 0.012], 3)
        for _, y, z in probe[1:-1]:
            for side in (-1, 1):
                surface.limb([(0, y, z), (side * width * 0.25, y - 0.11, z + 0.04)],
                             [0.044, 0.009], 2, sides=7)
    elif organ == "Hook":
        for side in (-1, 1):
            surface.limb([(side * width * 0.66, front_y + 0.24, front_z),
                          (side * width * 1.12, front_y - 0.10, front_z + 0.16),
                          (side * width * 0.98, front_y - 0.48, front_z + 0.12),
                          (side * width * 0.69, front_y - 0.48, front_z - 0.055)],
                         [width * 0.22, width * 0.17, width * 0.105, 0.012], 2)
    else:
        surface.limb([(0, length * 0.68, height * 0.94),
                      (0, length * 1.17, height * 0.77),
                      (width * 0.29, length * 1.71, height * 0.53),
                      (width * 0.45, length * 2.14, height * 0.69)],
                     [width * 0.38, width * 0.24, width * 0.14, width * 0.14], 0)
        surface.ellipsoid((width * 0.45, length * 2.14, height * 0.69),
                          (width * 0.41, length * 0.34, width * 0.32), 2, ridges=0.13)


def build_creature(family, lineage_scale, organ, materials, name):
    config = FAMILIES[family]
    width, length, height, depth = config["stance"]
    width *= lineage_scale[0]
    length *= lineage_scale[1]
    height *= lineage_scale[2]
    plate_bulk = lineage_scale[3]
    surface = Surface()
    surface.ellipsoid((0, 0, height), (width, length, depth), 0, ridges=0.035)
    build_locomotion(surface, family, width, length, height, config["pairs"])
    build_back(surface, family, width, length, height, depth, plate_bulk)
    front_y, front_z = build_head(surface, family, width, length, height)
    if family == "A" and organ != "MaceTail":
        surface.limb([(0, length * 0.77, height), (0.05, length * 1.23, height * 0.84),
                      (0.34, length * 1.76, height * 0.63), (0.58, length * 1.96, height * 0.68)],
                     [0.23, 0.16, 0.08, 0.012], 0)
    build_organ(surface, organ, width, length, height, front_y, front_z)
    return surface.build(name, materials)


def select_only(obj):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj


def export_representative(obj, path):
    location = obj.location.copy()
    obj.location = (0, 0, 0)
    select_only(obj)
    bpy.ops.export_scene.fbx(
        filepath=str(path),
        use_selection=True,
        object_types={"MESH"},
        apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_UNITS",
        axis_forward="-Y",
        axis_up="Z",
        use_triangles=True,
        mesh_smooth_type="FACE",
        add_leaf_bones=False,
    )
    assert path.stat().st_size > 0, f"FBX export failed: {path}"
    obj.location = location


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    script_args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    output = parser.parse_args(script_args).output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 1.0

    representatives = {
        "A": ("Runner", "ThroatSac"),
        "B": ("Crawler", "Probe"),
        "C": ("Sentinel", "DorsalCluster"),
    }
    exports = []
    manifest = []
    for family_index, (family, config) in enumerate(FAMILIES.items()):
        collection = bpy.data.collections.new(f"Native_{family}_{config['name']}")
        scene.collection.children.link(collection)
        materials = make_materials(family, config["palette"])
        for build_index, (build, lineage_scale) in enumerate(BUILDS.items()):
            for organ_index, (organ, function) in enumerate(ORGANS.items()):
                name = f"SM_Native_{family}_{build}_{organ}"
                obj = build_creature(family, lineage_scale, organ, materials, name)
                collection.objects.link(obj)
                obj.location = (family_index * 43 + organ_index * 6, -build_index * 7, 0)
                obj["Family"] = family
                obj["Build"] = build
                obj["Organ"] = organ
                obj.asset_mark()
                obj.asset_data.description = f"{config['name']} {build}. {function.capitalize()}."
                for tag in (f"Family_{family}", build, organ, "StaticMesh"):
                    obj.asset_data.tags.new(tag)
                bpy.context.view_layer.update()
                geometry = hashlib.sha256()
                for vertex in obj.data.vertices:
                    geometry.update(("%.5f,%.5f,%.5f;" % tuple(vertex.co)).encode("ascii"))
                manifest.append({
                    "asset": name,
                    "family": family,
                    "lineage": config["name"],
                    "build": build,
                    "limb_count": config["pairs"] * 2,
                    "organ": organ,
                    "organ_description": function,
                    "dimensions_m": [round(axis, 4) for axis in obj.dimensions],
                    "vertices": len(obj.data.vertices),
                    "faces": len(obj.data.polygons),
                    "geometry_sha256": geometry.hexdigest(),
                })
                if (build, organ) == representatives[family]:
                    exports.append((obj, output / f"SM_Native_{family}.fbx"))

    assert len({entry["geometry_sha256"] for entry in manifest}) == len(manifest)
    for obj, path in exports:
        export_representative(obj, path)
    bpy.ops.object.select_all(action="DESELECT")
    bpy.context.view_layer.objects.active = None
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type == "VIEW_3D":
                area.spaces.active.clip_end = 300
                area.spaces.active.region_3d.view_location = (59, -17.5, 0)
                area.spaces.active.region_3d.view_distance = 110
                area.spaces.active.shading.color_type = "MATERIAL"
    bpy.ops.wm.save_as_mainfile(filepath=str(output / "Native.blend"), compress=True)
    (output / "NativeManifest.json").write_text(json.dumps({
        "asset_count": len(manifest),
        "coordinate_system": "Z up, local -Y front, meters, origin at ground level",
        "source": "Native.blend",
        "representative_exports": {
            obj["Family"]: {"asset": obj.name, "fbx": path.name} for obj, path in exports
        },
        "assets": manifest,
    }, indent=2) + "\n", encoding="utf-8")
    print(f"NATIVE_ASSETS={len(manifest)} REPRESENTATIVE_FBX={len(exports)}")


if __name__ == "__main__":
    main()
