"""Enable periodic arrivals and the workforce allocation panel in BaseBuild."""
import unreal

levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
assert levels.load_level("/Game/MechaSRPG/Maps/Test/L_Test_BaseBuild")
layout = {actor.get_actor_label(): actor for actor in actors.get_all_level_actors()}
rules = unreal.BaseWorkforceRules()
for name, value in {
    "starting_managers": 2,
    "housing_capacity": 5,
    "pilot_residents": 1,
    "arrival_interval_ticks": 60,
    "research_percent": 50,
}.items():
    rules.set_editor_property(name, value)
clock = layout["SharedBaseClock"]
clock.set_editor_property("workforce_rules", rules)
clock.set_editor_property("enable_workforce", True)
assert levels.save_current_level()
unreal.log("BASE_WORKFORCE_FIXTURE_SAVED")
