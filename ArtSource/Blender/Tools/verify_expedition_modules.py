"""Validate the authored enemy assemblies in the expedition encounter maps."""

import unreal


def verify_encounter(levels, actors, map_name):
    path = f"/Game/MechaSRPG/Maps/Test/{map_name}"
    assert levels.load_level(path), path
    roster = {actor.get_actor_label(): actor for actor in actors.get_all_level_actors()}
    expected_variants = {
        "L_Test_ExpeditionBasin": {"Enemy1": "Locomotion", "Enemy2": "Carapace", "Enemy3": "Head"},
        "L_Test_ExpeditionRidge": {"Enemy1": "Head", "Enemy4": "Locomotion", "Enemy5": "Carapace"},
    }[map_name]
    variants = {"Locomotion": "Locomotion_Wide", "Carapace": "Carapace_Plated", "Head": "SensoryHead_Broad"}
    organ_ids = set()
    summaries = []
    for index in range(1, 6):
        label = f"Enemy{index}"
        context = f"{map_name}/{label}"
        assembly = roster[label].get_editor_property("starting_assembly")
        assert assembly, context
        frame = assembly.get_editor_property("frame")
        assert frame and frame.get_editor_property("mesh"), context
        sockets = {str(socket.get_editor_property("mount_id")): socket
                   for socket in frame.get_editor_property("mounts")}
        parts = {str(mount.get_editor_property("mount_id")): mount.get_editor_property("part")
                 for mount in assembly.get_editor_property("mounts")}
        assert sockets.keys() == parts.keys() == {"Body", "Locomotion", "Carapace", "Head", "Weapon"}, context
        meshes = {frame.get_editor_property("mesh").get_path_name()}
        for mount_id, part in parts.items():
            assert part, (context, mount_id)
            socket = sockets[mount_id]
            assert part.get_editor_property("slot") == socket.get_editor_property("slot"), (context, mount_id)
            assert socket.get_editor_property("interface_id") in part.get_editor_property("compatible_interfaces"), (context, mount_id)
            if mount_id != "Body":
                mesh = part.get_editor_property("mesh")
                assert mesh, (context, mount_id)
                meshes.add(mesh.get_path_name())
        assert len(meshes) == 5, (context, meshes)
        for mount_id, suffix in variants.items():
            has_variant = str(parts[mount_id].get_editor_property("part_id")).endswith(f"_{suffix}")
            assert has_variant == (expected_variants.get(label) == mount_id), (context, suffix)
        organ_id = str(parts["Weapon"].get_editor_property("part_id")).split("_Organ_", 1)[1]
        organ_ids.add(organ_id)
        summaries.append(f"{label}={frame.get_editor_property('frame_id')}/{organ_id}")
    assert len(organ_ids) == 5, (map_name, organ_ids)
    unreal.log(f"EXPEDITION_MODULES_VERIFIED {map_name} " + ", ".join(summaries))


def main():
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for map_name in ("L_Test_ExpeditionBasin", "L_Test_ExpeditionRidge"):
        verify_encounter(levels, actors, map_name)


if __name__ == "__main__":
    main()
