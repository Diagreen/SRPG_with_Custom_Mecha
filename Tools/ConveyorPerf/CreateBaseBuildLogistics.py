"""Create the fixed-layout logistics section of the BaseBuild test map."""

import unreal

ROOT = "/Game/MechaSRPG/Maps/Test"
TARGET = f"{ROOT}/L_Test_BaseBuild"
TEMPLATE = f"{ROOT}/L_Test_ConveyorCheckpoint"
assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def tile(cell, incoming=(1, 0), outgoing=(1, 0), other_in=(0, 0), other_out=(0, 0)):
    placement = unreal.ConveyorCellPlacement()
    for name, value in (("cell", cell), ("incoming", incoming), ("outgoing", outgoing),
                        ("other_incoming", other_in), ("other_outgoing", other_out)):
        placement.set_editor_property(name, unreal.IntPoint(*value))
    return placement


def build():
    if not assets.does_asset_exist(TARGET):
        assert assets.duplicate_asset(TEMPLATE, TARGET)
    assert levels.load_level(TARGET)
    layout = {actor.get_actor_label(): actor for actor in actors.get_all_level_actors()}
    ore = layout["OreBelt"]
    north, south = (0, 1), (0, -1)
    ore.set_editor_property("layout", [
        tile((0, 0)),
        tile((1, 0), other_out=north),
        tile((2, 0)),
        tile((3, 0)),
        tile((1, 1), incoming=north),
        tile((2, 1)),
        tile((3, 1)),
        tile((4, 1), outgoing=south),
        tile((4, 0), other_in=south),
        tile((5, 0)),
    ])
    ore.set_editor_property("exit_cell", unreal.IntPoint(5, 0))

    for label, location in (
        ("Smelter", (720, 0, 50)), ("AlloyBelt", (840, 0, 0)),
        ("Warehouse", (1200, 0, 50)), ("ProcessingFloor", (540, 0, -50)),
        ("ProcessingView", (1530, 780, 1350)),
    ):
        layout[label].set_actor_location(unreal.Vector(*location), False, False)
    layout["ProcessingFloor"].set_actor_scale3d(unreal.Vector(17, 10, 1))
    inventory_class = unreal.load_class(None, "/Script/MechaSRPG.ResourceInventoryComponent")
    layout["Warehouse"].get_component_by_class(inventory_class).set_editor_property("maximum_units", 64)
    layout["ConveyorCheckpoint"].set_editor_property("save_slot", "BaseBuildLogistics")
    assert levels.save_current_level()
    unreal.log("BASE_BUILD_LOGISTICS_SAVED ore_cells=10 branches=2 warehouse_capacity=64")


build()
