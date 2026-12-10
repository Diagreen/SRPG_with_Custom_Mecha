"""Build the standalone M1 allied-mech Blender model catalog.

Run with: blender --background --python build_allied.py -- <output directory>
All kit dimensions and mount coordinates are in meters, Z up and facing -Y.
The visual mounts are art labels, pending the authoritative gameplay slot list.
"""

from dataclasses import dataclass
from hashlib import sha256
import json
from math import cos, pi, sin
from pathlib import Path
import sys

import bpy
from mathutils import Vector


@dataclass(frozen=True)
class Family:
    name: str
    primary: tuple
    secondary: tuple
    accent: tuple
    width: float
    depth: float
    height: float
    leg: float
    arm: float
    stance: float
    shoulder: float


FAMILIES = {
    "A": Family("Industrial", (0.65, 0.23, 0.035), (0.27, 0.23, 0.18),
                (0.02, 0.63, 0.73), 1.04, 0.67, 0.75, 0.87, 0.68, 0.34, 0.64),
    "B": Family("Recon", (0.72, 0.68, 0.52), (0.06, 0.25, 0.23),
                (0.13, 0.73, 0.67), 0.76, 0.49, 0.60, 1.20, 0.83, 0.29, 0.51),
    "C": Family("Heavy", (0.24, 0.14, 0.33), (0.12, 0.115, 0.14),
                (0.92, 0.39, 0.05), 1.23, 0.80, 0.78, 0.78, 0.65, 0.44, 0.77),
}

VARIANTS = {
    "Head": ("Cyclops", "Binocular", "Panoramic", "Periscope", "Armored", "SurveyMast"),
    "Body": ("Standard", "Wedge", "RollCage", "HeavyPlate", "HeatBank", "FieldPack"),
    "Arm": ("Utility", "Gripper", "Armored", "Piston", "LongReach", "Shield"),
    "Leg": ("Standard", "Stabilizer", "Armored", "Spring", "WideFoot", "Strider"),
    "Thruster": ("TwinPod", "RingPair", "Stack", "WideVane", "QuadJet", "SurveyPack"),
    "Weapon": ("Compact", "LongRail", "HeavyBlock", "TwinBarrel", "TriPort", "WideCoil"),
}
MOUNTS = {
    "Head": ("Head", 0),
    "Body": ("Body", 0),
    "LeftArm": ("Arm", 1),
    "RightArm": ("Arm", -1),
    "LeftLeg": ("Leg", 1),
    "RightLeg": ("Leg", -1),
    "Thruster": ("Thruster", 0),
    "Weapon": ("Weapon", 0),
}
STEEL, PRIMARY, SECONDARY, ACCENT = range(4)


class Geometry:
    def __init__(self):
        self.vertices = []
        self.faces = []
        self.materials = []

    def rings(self, rings, material):
        start = len(self.vertices)
        size = len(rings[0])
        for ring in rings:
            self.vertices.extend(tuple(vertex) for vertex in ring)
        for layer in range(len(rings) - 1):
            first = start + layer * size
            second = first + size
            for index in range(size):
                following = (index + 1) % size
                self.faces.append((first + index, first + following,
                                   second + following, second + index))
                self.materials.append(material)
        self.faces.extend((
            tuple(start + index for index in reversed(range(size))),
            tuple(start + (len(rings) - 1) * size + index for index in range(size)),
        ))
        self.materials.extend((material, material))

    def tapered(self, center, size, material, taper=1.0):
        x, y, z = center
        width, depth, height = size
        corners = ((-1, -1), (1, -1), (1, 1), (-1, 1))
        self.rings(
            [[(x + cx * width * factor / 2, y + cy * depth * factor / 2,
               z + direction * height / 2) for cx, cy in corners]
             for direction, factor in ((-1, 1), (1, taper))],
            material,
        )

    def bar(self, first, last, width, material, sides=12, second_width=None):
        first = Vector(first)
        last = Vector(last)
        axis = (last - first).normalized()
        tangent = axis.cross(Vector((0, 0, 1)))
        if tangent.length < 0.01:
            tangent = axis.cross(Vector((1, 0, 0)))
        tangent.normalize()
        second_tangent = axis.cross(tangent)
        rings = []
        for center, diameter in ((first, width), (last, second_width or width)):
            ring = []
            for index in range(sides):
                angle = index * 2 * pi / sides
                offset = tangent * cos(angle) + second_tangent * sin(angle)
                ring.append(center + offset * diameter / 2)
            rings.append(ring)
        self.rings(rings, material)

    def plate(self, first, last, width, depth, material, taper=1.0):
        first = Vector(first)
        last = Vector(last)
        axis = (last - first).normalized()
        lateral = Vector((1, 0, 0))
        normal = axis.cross(lateral).normalized()
        corners = ((-1, -1), (1, -1), (1, 1), (-1, 1))
        self.rings(
            [[center + lateral * sx * width * factor / 2 + normal * sy * depth * factor / 2
              for sx, sy in corners]
             for center, factor in ((first, 1.0), (last, taper))],
            material,
        )


def build_head(g, d, variant, _side):
    size = d.width * 0.38
    g.bar((0, 0, 0.015), (0, 0, 0.11), size * 0.57, STEEL)
    lift = (0.0, 0.01, 0.025, 0.16, 0.04, 0.08)[variant]
    width = size * (0.97, 1.11, 1.38, 0.75, 1.30, 0.88)[variant]
    g.tapered((0, 0.005, 0.16 + lift), (width, size * 0.65, size * 0.48),
              SECONDARY, 0.85)
    g.tapered((0, -0.018, 0.24 + lift), (width * 1.08, size * 0.80, 0.065),
              PRIMARY, 0.86)
    lens_x = ((0.0,), (-0.09, 0.09), (-0.13, 0.0, 0.13), (0.0,),
              (-0.075, 0.075), (0.0,))[variant]
    for x in lens_x:
        radius = size * (0.43 if len(lens_x) == 1 else 0.21)
        g.bar((x, -size * 0.31, 0.165 + lift), (x, -size * 0.45, 0.165 + lift),
              radius, STEEL)
        g.bar((x, -size * 0.45, 0.165 + lift), (x, -size * 0.46, 0.165 + lift),
              radius * 0.70, ACCENT)
    if variant == 3:
        g.tapered((0, 0, 0.14), (width * 0.58, size * 0.37, 0.21), SECONDARY)
    if variant in (2, 5):
        g.bar((width * 0.28, 0.06, 0.21 + lift),
              (width * 0.36, 0.06, 0.45 + lift), 0.025, STEEL, 8)
        g.tapered((width * 0.36, 0.06, 0.45 + lift), (0.10, 0.07, 0.05), ACCENT)
    if variant == 4:
        for x in (-1, 1):
            g.tapered((x * width * 0.49, -0.03, 0.18 + lift), (0.075, 0.25, 0.16),
                      PRIMARY, 0.74)


def build_body(g, d, variant, _side):
    width, depth, height = d.width, d.depth, d.height
    shell_width = width * (1.0, 0.92, 0.88, 1.09, 0.98, 0.98)[variant]
    g.tapered((0, 0, height * 0.44), (shell_width, depth, height * 0.82), PRIMARY,
              (1.05, 1.22, 0.80, 1.0, 1.15, 0.92)[variant])
    g.tapered((0, 0, 0.02), (width * 0.78, depth * 0.77, 0.18), SECONDARY, 0.9)
    g.tapered((0, -depth * 0.52, height * 0.48),
              (shell_width * 0.52, 0.10, height * 0.49), SECONDARY, 0.76)
    g.tapered((0, -depth * 0.61, height * 0.55),
              (shell_width * 0.31, 0.05, 0.073), ACCENT, 0.9)
    for x in (-1, 1):
        g.bar((x * shell_width * 0.46, 0, height * 0.66),
              (x * d.shoulder, 0, height * 0.66), height * 0.28, STEEL)
        if variant == 2:
            g.bar((x * width * 0.49, -depth * 0.42, height * 0.14),
                  (x * width * 0.45, -depth * 0.48, height * 0.72), 0.075, STEEL)
        if variant == 3:
            g.tapered((x * width * 0.32, -depth * 0.54, height * 0.45),
                      (width * 0.28, 0.20, height * 0.64), PRIMARY, 0.77)
        if variant == 4:
            for index in range(4):
                g.tapered((x * width * 0.47, 0.12, height * (0.23 + index * 0.14)),
                          (0.18, depth * 0.67, 0.047), STEEL, 0.83)
        if variant == 5:
            g.tapered((x * width * 0.38, depth * 0.38, height * 0.43),
                      (width * 0.33, depth * 0.47, height * 0.64), SECONDARY, 0.77)


def build_arm(g, d, variant, side):
    length = d.arm
    width = d.width * (0.25, 0.24, 0.34, 0.21, 0.19, 0.29)[variant]
    fore = (0.0, -0.035, -0.01, -0.08, -0.18, -0.08)[variant]
    elbow = (side * width * 0.22, 0.035, -length * 0.48)
    wrist = (side * width * 0.27, fore, -length * (0.88 if variant != 4 else 1.00))
    g.bar((-side * width * 0.30, 0, 0), (side * width * 0.39, 0, 0),
          width * 0.77, STEEL)
    g.tapered((side * width * 0.19, 0, -length * 0.10),
              (width * 1.32, width * 1.30, length * 0.36), PRIMARY, 0.75)
    g.plate((0, 0, -length * 0.13), elbow, width * 0.63, width * 0.55, SECONDARY)
    g.bar((elbow[0] - width * 0.40, elbow[1], elbow[2]),
          (elbow[0] + width * 0.40, elbow[1], elbow[2]), width * 0.52, STEEL)
    g.plate(elbow, wrist, width * 0.93, width * 0.96, PRIMARY, 0.80)
    if variant in (0, 3):
        for offset in (-0.19, 0.19):
            x = elbow[0] + width * offset
            g.bar((x, -width * 0.45, -length * 0.19),
                  (x, elbow[1] - width * 0.44, elbow[2]), width * 0.24, STEEL)
    if variant == 5:
        g.tapered((side * width * 0.74, -width * 0.25, -length * 0.61),
                  (width * 0.49, width * 1.63, length * 0.65), SECONDARY, 0.72)
    jaw_width = width * (0.72 if variant == 1 else 0.47)
    g.tapered((wrist[0], wrist[1], wrist[2] - 0.053),
              (jaw_width, width * 0.63, 0.12), STEEL, 1.04)
    for offset in (-1, 1):
        g.tapered((wrist[0] + offset * jaw_width * 0.30, wrist[1],
                   wrist[2] - (0.145 if variant == 1 else 0.11)),
                  (jaw_width * 0.30, width * 0.35, 0.095), SECONDARY, 0.67)


def build_leg(g, d, variant, side):
    length = d.leg
    width = d.width * (0.27, 0.28, 0.36, 0.25, 0.32, 0.22)[variant]
    knee_depth = 0.15 if d.name == "Recon" else -0.09
    knee = (side * width * 0.16, knee_depth - variant * 0.022, -length * 0.43)
    ankle = (side * width * 0.20, -0.034 - (0.09 if variant == 5 else 0.0),
             -length + 0.12)
    g.bar((-side * width * 0.36, 0, 0), (side * width * 0.33, 0, 0), width * 0.76, STEEL)
    g.plate((0, 0, -0.028), knee, width, width * 0.80, PRIMARY, 0.75)
    g.bar((knee[0] - width * 0.42, knee[1], knee[2]),
          (knee[0] + width * 0.42, knee[1], knee[2]), width * 0.64, STEEL)
    g.plate(knee, ankle, width * 0.85, width * 0.72, SECONDARY, 0.77)
    g.plate((knee[0], knee[1] - width * 0.30, knee[2] - 0.03),
            (ankle[0], ankle[1] - width * 0.31, ankle[2] + 0.03),
            width * 0.78, width * 0.35, PRIMARY, 0.70)
    if variant == 1:
        g.bar((side * width * 0.45, 0.05, -length * 0.18),
              (side * width * 0.76, 0.10, -length + 0.06), width * 0.26, STEEL)
    if variant == 3:
        for index in range(4):
            g.bar((ankle[0] - width * 0.21, ankle[1] + width * 0.29, ankle[2] + index * 0.06),
                  (ankle[0] + width * 0.21, ankle[1] + width * 0.29, ankle[2] + index * 0.06),
                  width * 0.18, ACCENT, 8)
    foot_width = width * (1.45 if variant == 4 else 1.05)
    foot_depth = width * (1.77 if variant == 5 else 1.42)
    g.tapered((ankle[0], ankle[1] - foot_depth * 0.23, -length + 0.06),
              (foot_width, foot_depth, 0.13), PRIMARY, 0.84)
    for x in (-1, 1):
        g.tapered((ankle[0] + x * foot_width * 0.28, ankle[1] - foot_depth * 0.66, -length + 0.035),
                  (foot_width * 0.34, foot_depth * 0.45, 0.075), STEEL, 0.72)


def build_thruster(g, d, variant, _side):
    width = d.width
    g.tapered((0, 0.08, 0), (width * 0.70, d.depth * 0.44, width * 0.34), STEEL, 0.86)
    count = (2, 2, 2, 2, 4, 2)[variant]
    diameter = width * (0.34, 0.49, 0.31, 0.36, 0.22, 0.26)[variant]
    offset = width * (0.32, 0.47, 0.0, 0.52, 0.31, 0.24)[variant]
    for index in range(count):
        x = offset * (1 if index % 2 else -1)
        z = (0.17 if index % 2 else -0.12) if variant == 2 else 0.24 if index > 1 else 0.08
        if variant in (1, 4):
            g.bar((x, 0.10, z), (x, 0.33, z), diameter * 0.83, SECONDARY, 16, diameter)
        else:
            g.tapered((x, 0.20, z), (diameter, 0.31, diameter * 0.94), PRIMARY, 0.78)
        g.bar((x, 0.29, z), (x, 0.36, z), diameter * 0.68, STEEL, 16)
        g.bar((x, 0.36, z), (x, 0.37, z), diameter * 0.47, ACCENT, 16)
        if variant == 3:
            g.tapered((x * 1.23, 0.18, z + 0.13), (diameter * 0.72, 0.25, 0.14),
                      PRIMARY, 0.65)
    if variant == 5:
        g.tapered((0, 0.175, 0.25), (0.26, 0.19, 0.23), SECONDARY, 0.7)
        g.bar((0, 0.175, 0.32), (0, 0.175, 0.62), 0.025, STEEL, 8)


def build_weapon(g, d, variant, _side):
    length = (0.43, 0.90, 0.55, 0.57, 0.50, 0.77)[variant]
    width = d.width * (0.20, 0.14, 0.36, 0.31, 0.30, 0.25)[variant]
    g.tapered((0, -length * 0.23, 0), (width, length * 0.63, width * 0.81), SECONDARY, 0.86)
    g.tapered((0, -length * 0.25, width * 0.40),
              (width * 0.79, length * 0.54, width * 0.26), PRIMARY, 0.91)
    g.tapered((0, 0.04, -width * 0.51), (width * 0.47, width * 0.57, width * 0.68),
              STEEL, 0.9)
    ports = ((0.0,), (0.0,), (0.0,), (-0.24, 0.24), (-0.30, 0.0, 0.30),
             (-0.25, 0.25))[variant]
    for offset in ports:
        x = offset * width
        diameter = width * (0.60 if len(ports) == 1 else 0.29)
        g.bar((x, -length * 0.41, 0.004), (x, -length, 0.004), diameter, STEEL, 12)
        g.bar((x, -length * 0.88, 0.004), (x, -length * 1.01, 0.004),
              diameter * 1.22, PRIMARY, 12)
        g.bar((x, -length * 1.01, 0.004), (x, -length * 1.014, 0.004),
              diameter * 0.75, STEEL, 12)
    if variant in (1, 5):
        for index in range(5):
            g.tapered((0, -length * (0.49 + index * 0.075), width * 0.16),
                      (width * 1.19, 0.035, width * 0.64), ACCENT, 0.86)


BUILDERS = {
    "Head": build_head, "Body": build_body, "Arm": build_arm,
    "Leg": build_leg, "Thruster": build_thruster, "Weapon": build_weapon,
}


def materials_for(key, family):
    definitions = (
        ("Steel", (0.038, 0.043, 0.050), 0.52, 0.49),
        ("Primary", family.primary, 0.22, 0.53),
        ("Secondary", family.secondary, 0.31, 0.57),
        ("Accent", family.accent, 0.14, 0.40),
    )
    materials = []
    for name, color, metallic, roughness in definitions:
        material = bpy.data.materials.new(f"M_Allied_{key}_{name}")
        material.diffuse_color = (*color, 1.0)
        material.use_nodes = True
        shader = material.node_tree.nodes.get("Principled BSDF")
        shader.inputs["Base Color"].default_value = (*color, 1.0)
        shader.inputs["Metallic"].default_value = metallic
        shader.inputs["Roughness"].default_value = roughness
        if name == "Accent":
            shader.inputs["Emission Color"].default_value = (*color, 1.0)
            shader.inputs["Emission Strength"].default_value = 0.45
        materials.append(material)
    return materials


def mesh_object(name, geometry, material_set, collection):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(geometry.vertices, [], geometry.faces)
    mesh.update()
    for material in material_set:
        mesh.materials.append(material)
    for polygon, material_index in zip(mesh.polygons, geometry.materials):
        polygon.material_index = material_index
    obj = bpy.data.objects.new(name, mesh)
    collection.objects.link(obj)
    bevel = obj.modifiers.new("Edge bevel", "BEVEL")
    bevel.width = 0.013
    bevel.segments = 2
    bevel.affect = "EDGES"
    bevel.harden_normals = True
    obj.modifiers.new("Weighted normals", "WEIGHTED_NORMAL")
    return obj


def geometry_signature(vertices):
    coordinates = sorted(tuple(round(value, 5) for value in vertex) for vertex in vertices)
    return sha256(json.dumps(coordinates, separators=(",", ":")).encode()).hexdigest()


def mount_locations(d):
    return {
        "Body": (0.0, 0.0, d.leg),
        "Head": (0.0, 0.0, d.leg + d.height * 0.86),
        "LeftArm": (d.shoulder, 0.0, d.leg + d.height * 0.66),
        "RightArm": (-d.shoulder, 0.0, d.leg + d.height * 0.66),
        "LeftLeg": (d.stance, 0.0, d.leg),
        "RightLeg": (-d.stance, 0.0, d.leg),
        "Thruster": (0.0, d.depth * 0.51, d.leg + d.height * 0.73),
        "Weapon": (-d.shoulder - d.width * 0.08, -d.width * 0.25,
                   d.leg + d.height * 0.66 - d.arm * 0.94),
    }


def collection_in(parent, name):
    collection = bpy.data.collections.new(name)
    parent.children.link(collection)
    return collection


def create_catalog(catalog, materials):
    meshes = {}
    manifest = []
    signatures = set()
    for key, family in FAMILIES.items():
        root = collection_in(catalog.collection, f"Allied_{key}_{family.name}")
        for mount, (slot, side) in MOUNTS.items():
            parts = collection_in(root, mount)
            for variant, label in enumerate(VARIANTS[slot]):
                geometry = Geometry()
                BUILDERS[slot](geometry, family, variant, side)
                name = f"SM_Allied_{key}_{mount}_{label}"
                if not geometry.vertices or not geometry.faces:
                    raise RuntimeError(f"Empty mesh for {name}")
                signature = geometry_signature(geometry.vertices)
                if signature in signatures:
                    raise RuntimeError(f"Duplicate vertex topology for {name}")
                signatures.add(signature)
                obj = mesh_object(name, geometry, materials[key], parts)
                # Catalog objects use a visual layout. Their mesh origins remain
                # at the mount so an assembled copy only needs the socket transform.
                obj.location.x = variant * 1.95
                obj["Mount"] = mount
                obj["Family"] = family.name
                obj["BaseDesign"] = f"{key}_{slot}_{label}"
                obj.asset_mark()
                obj.asset_data.description = f"{family.name} / {mount} / {label}; origin at socket."
                obj.asset_data.tags.new(f"Allied-{key}")
                obj.asset_data.tags.new(mount)
                meshes[key, mount, label] = obj
                manifest.append({
                    "object": name, "family": key, "mount": mount, "type": slot,
                    "variant": label, "base_design": f"{key}_{slot}_{label}",
                    "origin_at_socket": True, "vertices": len(geometry.vertices),
                    "polygons": len(geometry.faces), "geometry_sha256": signature,
                })
        for index, group in enumerate(root.children):
            for obj in group.objects:
                obj.location.y = index * 1.95 + list(FAMILIES).index(key) * 18.0
    return meshes, manifest


REPRESENTATIVES = {
    "A": ("Cyclops", "Standard", "Utility", "Gripper", "Standard", "Standard", "TwinPod", "Compact"),
    "B": ("Panoramic", "Wedge", "LongReach", "LongReach", "Strider", "Strider", "SurveyPack", "LongRail"),
    "C": ("Armored", "HeavyPlate", "Armored", "Armored", "WideFoot", "WideFoot", "RingPair", "TwinBarrel"),
}


def create_representatives(meshes, output):
    manifests = []
    export_scene = bpy.context.window.scene
    for index, (key, family) in enumerate(FAMILIES.items()):
        parts = collection_in(export_scene.collection, f"Allied_{key}_{family.name}")
        root = bpy.data.objects.new(f"Allied_{key}_Root", None)
        parts.objects.link(root)
        root.empty_display_size = 0.15
        sockets = {}
        chosen = {}
        for mount, variant in zip(MOUNTS, REPRESENTATIVES[key]):
            location = mount_locations(family)[mount]
            socket = bpy.data.objects.new(f"SOCKET_{mount}", None)
            parts.objects.link(socket)
            socket.empty_display_size = 0.07
            socket.parent = root
            socket.location = location
            sockets[mount] = list(location)
            asset = meshes[key, mount, variant]
            placed = asset.copy()
            placed.name = f"Preview_{key}_{mount}"
            placed.location = location
            placed.parent = root
            parts.objects.link(placed)
            chosen[mount] = asset.name
        for obj in list(bpy.context.selected_objects):
            obj.select_set(False)
        for obj in parts.objects:
            obj.select_set(True)
        bpy.context.view_layer.objects.active = root
        filename = f"SM_Allied_{key}_{family.name}.fbx"
        bpy.ops.export_scene.fbx(
            filepath=str(output / filename),
            use_selection=True,
            object_types={"MESH", "EMPTY"},
            apply_unit_scale=True,
            apply_scale_options="FBX_SCALE_UNITS",
            axis_forward="-Y",
            axis_up="Z",
            use_mesh_modifiers=True,
            bake_anim=False,
            add_leaf_bones=False,
            mesh_smooth_type="FACE",
        )
        parts.name = f"Preview_Allied_{key}_{family.name}"
        for obj in list(parts.objects):
            obj.select_set(False)
        root.location.x = (index - 1) * 2.7
        manifests.append({"family": key, "file": filename, "objects": chosen, "sockets_m": sockets})
    return manifests


def main():
    if "--" not in sys.argv or len(sys.argv[sys.argv.index("--") + 1:]) != 1:
        raise SystemExit("Expected exactly one output directory after --")
    output = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
    output.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    showcase = bpy.context.window.scene
    showcase.name = "Allied_Showcase"
    catalog = bpy.data.scenes.new("Allied_Parts_Catalog")
    for scene in (showcase, catalog):
        scene.unit_settings.system = "METRIC"
        scene.unit_settings.scale_length = 1.0
    material_sets = {key: materials_for(key, family) for key, family in FAMILIES.items()}
    models, parts = create_catalog(catalog, material_sets)
    previews = create_representatives(models, output)
    design_count = len({entry["base_design"] for entry in parts})
    if design_count != 108 or len(parts) != 144:
        raise RuntimeError(f"Unexpected catalog sizes: {design_count} designs, {len(parts)} assets")
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type == "VIEW_3D":
                area.spaces.active.shading.color_type = "MATERIAL"
                region = area.spaces.active.region_3d
                region.view_location = (0.0, 0.0, 1.05)
                region.view_distance = 8.8
    bpy.ops.wm.save_as_mainfile(filepath=str(output / "Allied.blend"), compress=True)
    manifest = {
        "unit": "meter", "up_axis": "Z", "front_axis": "-Y",
        "base_design_count": design_count, "mesh_asset_count": len(parts),
        "catalog_scene": catalog.name, "showcase_scene": showcase.name,
        "representatives": previews, "parts": parts,
    }
    (output / "AlliedManifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(f"ALLIED_CATALOG_OK designs={design_count} mesh_assets={len(parts)} previews={len(previews)}")


if __name__ == "__main__":
    main()
