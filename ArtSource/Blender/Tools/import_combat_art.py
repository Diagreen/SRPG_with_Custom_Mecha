import os
import unreal

ROOT = "/Game/MechaSRPG"
ART = f"{ROOT}/Environment/BlenderCombat"
MAPS = f"{ROOT}/Maps/Test"
assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def import_mesh(filename, name, folder=ART, combine=True):
    existing = assets.load_asset(f"{folder}/{name}") if assets.does_asset_exist(f"{folder}/{name}") else None
    if isinstance(existing, unreal.StaticMesh):
        return existing
    task = unreal.AssetImportTask()
    task.filename = filename
    task.destination_path = folder
    task.destination_name = name
    task.automated = True
    task.save = True
    options = unreal.FbxImportUI()
    options.set_editor_property("automated_import_should_detect_type", False)
    options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    options.set_editor_property("import_as_skeletal", False)
    options.set_editor_property("import_materials", True)
    options.set_editor_property("import_textures", False)
    options.static_mesh_import_data.set_editor_property("combine_meshes", combine)
    options.static_mesh_import_data.set_editor_property("auto_generate_collision", False)
    task.options = options
    asset_tools.import_asset_tasks([task])
    meshes = [obj for obj in task.get_objects() if isinstance(obj, unreal.StaticMesh)]
    if len(meshes) != 1:
        raise RuntimeError(f"Expected one static mesh for {name}, got {meshes}")
    mesh = meshes[0]
    if mesh.get_name() != name:
        if not assets.rename_asset(mesh.get_path_name(), f"{folder}/{name}"):
            raise RuntimeError(f"Cannot rename static mesh {mesh.get_path_name()}")
    bounds = mesh.get_bounds()
    if bounds.box_extent.z <= 0:
        raise RuntimeError(f"Invalid mesh bounds: {name}")
    unreal.log(f"BLENDER_IMPORT {name} HEIGHT={2 * bounds.box_extent.z:.3f}")
    return mesh


def place_mesh(mesh, label, x, y, height, yaw):
    actor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, 0))
    actor.set_actor_label(label)
    component = actor.static_mesh_component
    component.set_static_mesh(mesh)
    component.set_collision_profile_name("NoCollision")
    bounds = mesh.get_bounds()
    scale = height / (2 * bounds.box_extent.z)
    actor.set_actor_scale3d(unreal.Vector(scale, scale, scale))
    actor.set_actor_rotation(unreal.Rotator(yaw=yaw), False)
    actor.set_actor_location(
        unreal.Vector(x, y, -(bounds.origin.z - bounds.box_extent.z) * scale),
        False,
        True,
    )
    return actor


def spawn(cls, label, location, rotation=None):
    actor = actors.spawn_actor_from_class(cls, location, rotation or unreal.Rotator())
    actor.set_actor_label(label)
    return actor


def apply_body_preview(unit, mesh, height, yaw, max_footprint):
    components = {comp.get_name(): comp for comp in unit.get_components_by_class(unreal.StaticMeshComponent)}
    body = components["Body"]
    body.set_static_mesh(mesh)
    bounds = mesh.get_bounds()
    extent = bounds.box_extent
    scale = min(height / (2 * extent.z), max_footprint / (2 * max(extent.x, extent.y)))
    body.set_editor_property("relative_scale3d", unreal.Vector(scale, scale, scale))
    body.set_editor_property("relative_rotation", unreal.Rotator(yaw=yaw))
    body.set_editor_property("relative_location", unreal.Vector(0, 0, -(bounds.origin.z - bounds.box_extent.z) * scale))
    for arm in ("LeftArm", "RightArm"):
        components[arm].set_static_mesh(None)


def create_playable_previews(exports):
    template = f"{MAPS}/L_Test_SquadBattle"
    for family in ("A", "B", "C"):
        preview = f"{MAPS}/L_Test_BlenderSquad{family}"
        if not assets.does_asset_exist(preview) and not assets.duplicate_asset(template, preview):
            raise RuntimeError(f"Cannot create {preview}")
        if not levels.load_level(preview):
            raise RuntimeError(f"Cannot load {preview}")
        by_label = {actor.get_actor_label(): actor for actor in actors.get_all_level_actors()}
        by_label["SquadBattle"].set_editor_property("mission_title", f"Blender squad preview {family}")
        for side, label, height, yaw in (("Allied", "Ally", 125, 0), ("Native", "Enemy", 113, 0)):
            for i in (1, 2):
                apply_body_preview(by_label[f"{label} {i}"], exports[(side, family)], height, yaw, 185)
        if not levels.save_current_level():
            raise RuntimeError(f"Cannot save {preview}")
        unreal.log(f"BLENDER_PLAYABLE_PREVIEW_SAVED {family}")


def main():
    source = os.environ["MECHA_BLENDER_EXPORTS"]
    exports = {}
    for side in ("Allied", "Native"):
        for family in ("A", "B", "C"):
            name = f"SM_{side}_{family}"
            exports[(side, family)] = import_mesh(os.path.join(source, f"{side}_{family}.fbx"), name)

    name = f"{MAPS}/L_Test_BlenderCombatArt"
    if assets.does_asset_exist(name):
        if not levels.load_level(name):
            raise RuntimeError(f"Cannot load {name}")
        for actor in actors.get_all_level_actors():
            if actor.get_actor_label().startswith("ArtPreview_"):
                actors.destroy_actor(actor)
    elif not levels.new_level(name, False):
        raise RuntimeError(f"Cannot create {name}")

    floor = spawn(unreal.StaticMeshActor, "ArtPreview_Floor", unreal.Vector(0, 0, -46))
    floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
    floor.set_actor_scale3d(unreal.Vector(27, 26, 0.9))
    light = spawn(
        unreal.DirectionalLight,
        "ArtPreview_Key",
        unreal.Vector(0, 0, 600),
        unreal.Rotator(pitch=-54, yaw=155),
    )
    light.get_component_by_class(unreal.DirectionalLightComponent).set_mobility(unreal.ComponentMobility.MOVABLE)
    sky = spawn(unreal.SkyLight, "ArtPreview_Sky", unreal.Vector(0, 0, 400))
    sky.get_component_by_class(unreal.SkyLightComponent).set_mobility(unreal.ComponentMobility.MOVABLE)
    spawn(unreal.PlayerStart, "ArtPreview_Start", unreal.Vector(1070, 0, 400),
          unreal.Rotator(pitch=-12, yaw=180))

    for i, family in enumerate(("A", "B", "C")):
        y = (i - 1) * 385
        place_mesh(exports[("Allied", family)], f"ArtPreview_Allied_{family}", 135, y, 185, 0)
        place_mesh(exports[("Native", family)], f"ArtPreview_Native_{family}", -210, y, 175, 0)
        for x, z, prefix in ((135, 221, "Allied"), (-210, 211, "Native")):
            label = spawn(unreal.TextRenderActor, f"ArtPreview_{prefix}_{family}_Label", unreal.Vector(x, y, z))
            component = label.get_component_by_class(unreal.TextRenderComponent)
            component.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER)
            component.set_world_size(20)
            component.set_text(f"{prefix} {family}")
    actors.clear_actor_selection_set()
    if not levels.save_current_level():
        raise RuntimeError(f"Cannot save {name}")
    unreal.log("BLENDER_COMBAT_ART_SIX_MESHES_SAVED")
    create_playable_previews(exports)


if __name__ == "__main__":
    main()
