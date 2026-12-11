"""Place native combat roles where their attacks are usable in the test arena."""
import unreal


def position_native_combat_roster(roster):
    positions = {
        "Enemy1": (-450, -450, 0),    # Hook
        "Enemy2": (-450, 225, 180),   # Probe
        "Enemy3": (-450, 450, 0),     # MaceTail
        "Enemy4": (-450, -225, 0),    # ShearCrest
        "Enemy5": (-450, 0, 360),     # DorsalCluster
    }
    for label, xyz in positions.items():
        actor = roster[label]
        actor.set_actor_location(unreal.Vector(*xyz), False, True)
        point = actor.get_actor_location()
        assert (point.x, point.y, point.z) == xyz, label


def apply_layout():
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    path = "/Game/MechaSRPG/Maps/Test/L_Test_ModularCombat"
    assert levels.load_level(path)
    roster = {actor.get_actor_label(): actor for actor in actors.get_all_level_actors()}
    position_native_combat_roster(roster)
    assert levels.save_current_level()
    assert levels.load_level(path)
    roster = {actor.get_actor_label(): actor for actor in actors.get_all_level_actors()}
    for index, (suffix, elevation) in enumerate(
        (("Hook", 0), ("Probe", 180), ("MaceTail", 0), ("ShearCrest", 0), ("DorsalCluster", 360)), 1
    ):
        enemy = roster[f"Enemy{index}"]
        assembly = enemy.get_editor_property("starting_assembly")
        weapon, = [mount for mount in assembly.get_editor_property("mounts")
                   if str(mount.get_editor_property("mount_id")) == "Weapon"]
        organ = weapon.get_editor_property("part")
        assert str(organ.get_editor_property("part_id")).endswith(f"_Organ_{suffix}"), suffix
        assert enemy.get_actor_location().z == elevation, suffix
        unreal.log(f"NATIVE_ORGAN_TERRAIN {suffix} elevation_cm={elevation}")
    unreal.log("NATIVE_ORGAN_TERRAIN_SAVED")


if __name__ in ("__main__", "__builtin__"):
    apply_layout()
