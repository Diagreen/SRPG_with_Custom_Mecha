"""Configure core meals and provisional survival values in BaseBuild."""
import unreal

levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
assert levels.load_level("/Game/MechaSRPG/Maps/Test/L_Test_BaseBuild")
layout = {actor.get_actor_label(): actor for actor in actors.get_all_level_actors()}
core = layout.get("BaseCore")
if core is None:
    station_class = unreal.load_class(None, "/Script/MechaSRPG.FactoryStation")
    core = actors.spawn_actor_from_class(station_class, unreal.Vector(500, 220, 50))
    core.set_actor_label("BaseCore")
inventory_class = unreal.load_class(None, "/Script/MechaSRPG.ResourceInventoryComponent")
stock = core.get_component_by_class(inventory_class)
assert stock is not None
stock.set_editor_property("starting_stock", {"Food": 20, "Water": 20})
clock = layout["SharedBaseClock"]
clock.set_editor_property("meal_stock_owner", core)
clock.set_editor_property("survival_rules", unreal.BaseSurvivalRules())
assert levels.save_current_level()
unreal.log("BASE_SURVIVAL_FIXTURE_SAVED")
