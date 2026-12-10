"""Connect the BaseBuild raid readout to the existing construction clock."""
import unreal

levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
clock_class = unreal.load_class(None, "/Script/MechaSRPG.BaseConstructionCoordinator")
readout_class = unreal.load_class(None, "/Script/MechaSRPG.BaseRaidReadout")
assert levels.load_level("/Game/MechaSRPG/Maps/Test/L_Test_BaseBuild")
layout = {actor.get_actor_label(): actor for actor in actors.get_all_level_actors()}
clock = layout.get("SharedBaseClock")
if not clock:
    clock = actors.spawn_actor_from_class(clock_class, unreal.Vector())
    clock.set_actor_label("SharedBaseClock")
readout = layout.get("RaidSchedule")
if not readout:
    readout = actors.spawn_actor_from_class(readout_class, unreal.Vector(500, -240, 220))
    readout.set_actor_label("RaidSchedule")
readout.set_actor_rotation(unreal.Rotator(yaw=25), False)
clock.set_editor_property("enable_clock_controls", True)
clock.set_editor_property("clock_rates", [1, 5, 20])
readout.set_editor_property("clock", clock)
assert levels.save_current_level()
unreal.log("BASE_RAID_SCHEDULE_SAVED")
