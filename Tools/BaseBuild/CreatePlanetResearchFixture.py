"""Configure the provisional planetary research project in BaseBuild."""
import unreal

levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
assert levels.load_level("/Game/MechaSRPG/Maps/Test/L_Test_BaseBuild")
layout = {actor.get_actor_label(): actor for actor in actors.get_all_level_actors()}
project = unreal.PlanetResearchProject()
project.set_editor_property("research_id", "ImprovedPower")
project.set_editor_property("material_cost", {"Alloy": 2})
project.set_editor_property("required_worker_ticks", 4)
clock = layout["SharedBaseClock"]
clock.set_editor_property("research_project", project)
clock.set_editor_property("research_workers", 1)
assert levels.save_current_level()
unreal.log("PLANET_RESEARCH_FIXTURE_SAVED")
