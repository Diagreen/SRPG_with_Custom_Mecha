"""Create the modular hangar and connect it to the faction-turn combat slice."""

import unreal

ROOT = "/Game/MechaSRPG/Maps/Test"
hangar = f"{ROOT}/L_Test_Hangar"
assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
training_class = unreal.load_class(None, "/Script/MechaSRPG.CombatTurnTraining")
if not assets.does_asset_exist(hangar):
    assert assets.duplicate_asset(f"{ROOT}/L_Test_ModularLoadout", hangar)
assert levels.load_level(hangar)
training, = [actor for actor in actors.get_all_level_actors() if actor.get_class() == training_class]
destination = assets.load_asset(f"{ROOT}/L_Test_CombatSlice")
assert destination
training.set_editor_property("hangar_combat_level", destination)
training.set_editor_property("loadout_save_slot", "HangarSortie")
pilot_root = "/Game/MechaSRPG/Pilots"
vanguard_path = f"{pilot_root}/DA_Pilot_Vanguard"
pilots = [assets.load_asset(vanguard_path)]
for name in ("Atlas", "Kestrel", "Rook", "Vale"):
    path = f"{pilot_root}/DA_Pilot_{name}"
    pilot = assets.load_asset(path) if assets.does_asset_exist(path) else assets.duplicate_asset(vanguard_path, path)
    assert pilot
    pilot.set_editor_property("display_name", name)
    assert assets.save_loaded_asset(pilot)
    pilots.append(pilot)
training.set_editor_property("hangar_pilots", pilots)
limited_part = assets.load_asset("/Game/MechaSRPG/Mecha/Modular/Allied/Parts/DA_Part_Allied_A_Head_Armored")
assert limited_part
training.set_editor_property("hangar_part_stock", {limited_part.get_editor_property("part_id"): 1})
assert levels.save_current_level()
unreal.log("HANGAR_SORTIE_MAP_SAVED")
