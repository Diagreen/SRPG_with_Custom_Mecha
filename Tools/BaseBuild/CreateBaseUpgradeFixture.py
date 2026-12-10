"""Configure the three provisional BaseBuild upgrade tiers."""
import unreal

levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
assert levels.load_level("/Game/MechaSRPG/Maps/Test/L_Test_BaseBuild")
layout = {actor.get_actor_label(): actor for actor in actors.get_all_level_actors()}

def tier(cap, alloy=None, research=None):
    definition = unreal.BaseUpgradeLevel()
    definition.set_editor_property("infrastructure_grade_cap", cap)
    if alloy is not None:
        definition.set_editor_property("material_cost", {"Alloy": alloy})
    if research is not None:
        definition.set_editor_property("unlocked_research", {research})
    return definition

clock = layout["SharedBaseClock"]
clock.set_editor_property("upgrade_levels", [tier(1), tier(2, 2, "ImprovedPower"), tier(3, 3)])
clock.set_editor_property("upgrade_stock_owner", layout["Warehouse"])
assert levels.save_current_level()
unreal.log("BASE_UPGRADE_TIERS_SAVED")
