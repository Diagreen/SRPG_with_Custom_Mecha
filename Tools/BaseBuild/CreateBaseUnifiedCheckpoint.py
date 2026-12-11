"""Bind BaseBuild's existing K/L checkpoint to construction and core meals."""
import unreal

levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
assert levels.load_level("/Game/MechaSRPG/Maps/Test/L_Test_BaseBuild")
layout = {actor.get_actor_label(): actor for actor in actors.get_all_level_actors()}
checkpoint = layout["ConveyorCheckpoint"]
checkpoint.set_editor_property("base_construction", layout["SharedBaseClock"])
checkpoint.set_editor_property("core_supply", layout["BaseCore"])
assert levels.save_current_level()
unreal.log("BASE_UNIFIED_CHECKPOINT_SAVED")
