"""Create matching 500-cell conveyor performance maps in the Unreal editor."""

import unreal

ROOT = "/Game/MechaSRPG/Maps/Test"
WIDTH = 25
HEIGHT = 20
CELL_SIZE = 120
assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
conveyor_class = unreal.load_class(None, "/Script/MechaSRPG.ConveyorLine")


def place(actor_class, label, location, rotation=None):
    actor = actors.spawn_actor_from_class(actor_class, unreal.Vector(*location), rotation or unreal.Rotator())
    assert actor, label
    actor.set_actor_label(label)
    return actor


def loop_layout():
    route = [(x, 0) for x in range(WIDTH)]
    for y in range(1, HEIGHT):
        columns = range(WIDTH - 1, 0, -1) if y % 2 else range(1, WIDTH)
        route.extend((x, y) for x in columns)
    route.extend((0, y) for y in range(HEIGHT - 1, 0, -1))
    assert len(route) == len(set(route)) == 500
    tiles = []
    for i, (x, y) in enumerate(route):
        px, py = route[i - 1]
        nx, ny = route[(i + 1) % len(route)]
        tile = unreal.ConveyorCellPlacement()
        tile.set_editor_property("cell", unreal.IntPoint(x, y))
        tile.set_editor_property("incoming", unreal.IntPoint(x - px, y - py))
        tile.set_editor_property("outgoing", unreal.IntPoint(nx - x, ny - y))
        tiles.append(tile)
    return tiles


def build(loaded):
    count = 2000 if loaded else 0
    path = f"{ROOT}/L_Test_ConveyorPerf{count:04d}"
    assert levels.load_level(path) if assets.does_asset_exist(path) else levels.new_level(path, False)
    lines = [actor for actor in actors.get_all_level_actors() if actor.get_class() == conveyor_class]
    if lines:
        line, = lines
    else:
        floor = place(unreal.StaticMeshActor, "BenchmarkFloor", (0, 0, -50))
        floor.static_mesh_component.set_static_mesh(assets.load_asset("/Engine/BasicShapes/Cube"))
        floor.set_actor_scale3d(unreal.Vector(36, 31, 1))
        light = place(unreal.DirectionalLight, "BenchmarkKey", (0, 0, 400), unreal.Rotator(pitch=-58, yaw=-25))
        light.get_component_by_class(unreal.DirectionalLightComponent).set_mobility(unreal.ComponentMobility.MOVABLE)
        place(unreal.SkyLight, "BenchmarkFill", (0, 0, 300))
        place(unreal.PlayerStart, "BenchmarkView", (0, 0, 4300), unreal.Rotator(pitch=-88, yaw=0))
        line = place(conveyor_class, "BenchmarkLoop", (-(WIDTH - 1) * CELL_SIZE / 2, -(HEIGHT - 1) * CELL_SIZE / 2, 0))
    for name, path_name in (("belt_mesh", "Cube"), ("item_mesh", "Sphere")):
        mesh = assets.load_asset(f"/Engine/BasicShapes/{path_name}")
        assert line.get_editor_property(name).set_static_mesh(mesh) or line.get_editor_property(name).static_mesh == mesh
    line.set_editor_property("layout", loop_layout())
    line.set_editor_property("step_seconds", 0.1)
    line.set_editor_property("initial_fill_resource", "Ore" if loaded else "None")
    assert levels.save_current_level()
    unreal.log(f"CONVEYOR_PERF_FIXTURE_SAVED cells=500 items={count} map={path}")


build(False)
build(True)
