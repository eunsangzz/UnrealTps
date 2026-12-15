"""Dress existing dungeon maps, or call dress() when regenerating a dungeon."""
from pathlib import Path
from datetime import datetime
import shutil
import unreal as u

TAG = "RPGDungeonScenery"
MODELS = {
    "Barrel": "SM_Wooden_Barrel_uc2ichvqx_lod3",
    "Logs": "SM_Chopped_Wood_Pile_rlCaz_lod3_Var1",
    "Wheel": "SM_Wooden_Wheel_ugciag2ga_lod3_Var1",
    "Anvil": "SM_Blacksmith_Anvil_uckmegpfa_lod3",
    "Beam": "SM_Worn_Wooden_Beam_tgmsdc0fa_lod3",
    "Wall": "SM_Mossy_Stone_Wall_ukhgdfyga_lod3_Var1",
    "Stele": "SM_Old_Gravestone_wjuvdfeqx_lod3_Var1",
    "Tablet": "SM_Mossy_Gravestone_wjuvdeuqx_lod3_Var1",
}


def dress(blue):
    actors = u.get_editor_subsystem(u.EditorActorSubsystem)
    meshes = {k: u.load_asset("/Game/ElderboomVillage/Meshes/" + v) for k, v in MODELS.items()}
    assert all(meshes.values()), "Missing ElderBoom Village mesh"
    for actor in actors.get_all_level_actors():
        if actor.actor_has_tag(TAG):
            assert actors.destroy_actor(actor)
    placed = []

    def prop(kind, x, y, z, scale, yaw=0, pitch=0, roll=0):
        # Anchor by rotated bounds so off-center source pivots sit on the floor.
        a = actors.spawn_actor_from_class(u.StaticMeshActor, u.Vector(x, y, z),
                                         u.Rotator(yaw=yaw, pitch=pitch, roll=roll))
        c = a.static_mesh_component
        c.set_static_mesh(meshes[kind])
        c.set_collision_profile_name("NoCollision")
        a.set_actor_enable_collision(False)
        c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
        c.set_editor_property("can_ever_affect_navigation", False)
        a.set_actor_scale3d(u.Vector(*(scale if isinstance(scale, tuple) else [scale]*3)))
        center, extent = a.get_actor_bounds(False)
        a.set_actor_location(a.get_actor_location()+u.Vector(x, y, z+extent.z)-center, False, True)
        a.set_editor_property("tags", [TAG])
        a.set_actor_label("Scenery_%s_%03d" % (kind, len(placed)))
        a.set_folder_path("Dungeons/Scenery/" + kind)
        placed.append(a)

    for side in (-1, 1):
        for i, half in enumerate([1080, 1440, 1240] if blue else [970, 1120, 1160]):
            x = 1600 + i * 3200
            y = (600 if blue else -600) if i == 1 else 0
            edge = y + side*half
            if blue:
                for offset in (-260, 260):
                    prop("Wall", x+offset, edge-side*45, -9, (1.39, 1.6, 1.3))
                    prop("Stele", x+offset, edge-side*63, 93, 1.45, 180 if side < 0 else 0)
                    for dx in (-133, 133):
                        prop("Tablet", x+offset+dx, edge-side*52, 93, 1.15, 180 if side < 0 else 0)
            else:
                prop("Logs", x-645, edge-side*126, -13, 1.22, 83)
                prop("Wheel", x-592, edge-side*263, -6, 1.13, 0, 0, side*77)
                prop("Barrel", x+570, edge-side*153, -5, 2.35, side*18)
                prop("Barrel", x+663, edge-side*174, -4, 1.84, -side*9)

        # Frame the exit without obscuring the boss or the portal interaction.
        if blue:
            for yy, scale in ((313, 2.68), (849, 2.27), (1080, 1.55)):
                prop("Stele", 9138, side*yy, -4, scale, -90)
            for yy in (317, 917):
                prop("Wall", 9095, side*yy, -9, (1.22, 1.56, 1.13), 90)
            for yy in (232, 395, 832, 994):
                prop("Tablet", 9040, side*yy, -2, 1.58, -90)
        else:
            prop("Beam", 8945, side*364, -20, (3.5, 3.5, 2.32))
            prop("Beam", 8940, side*272, 302, (2.3, 2.3, 1.05), roll=-side*42)
            prop("Anvil", 8870, side*322, -3, 2.02, 90)
            prop("Logs", 9015, side*940, -17, 1.64, 8)
            prop("Wheel", 8840, side*884, -6, 1.57 if side > 0 else 1.23, 90, 0, -78)
            prop("Barrel", 8880, side*1087, -6, 2.8 if side > 0 else 2.1, side*28)
    if not blue:
        prop("Beam", 8940, 0, 497, (3.4, 3.4, 3.9), roll=90)
    u.log("DRESS %s %d" % ("StarSanctum" if blue else "EmberMine", len(placed)))
    return len(placed)


def update_maps():
    maps = ["RPG_EmberMine", "RPG_StarSanctum"]
    root = Path(u.Paths.project_content_dir()) / "Maps"
    backup = Path(u.Paths.project_saved_dir()) / "Backups" / datetime.now().strftime("Scenery_%Y%m%d_%H%M%S_%f")
    backup.mkdir(parents=True)
    for name in maps:
        shutil.copy2(root / (name + ".umap"), backup)
    u.log("DRESS backup " + str(backup))
    levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
    actors = u.get_editor_subsystem(u.EditorActorSubsystem)
    for name in maps:
        path = "/Game/Maps/" + name
        assert levels.load_level(path)
        count = dress(name == "RPG_StarSanctum")
        assert levels.save_current_level()
        assert levels.load_level(path)
        props = [a for a in actors.get_all_level_actors() if a.actor_has_tag(TAG)]
        assert len(props) == count
        assert all(a.static_mesh_component.get_collision_enabled() == u.CollisionEnabled.NO_COLLISION for a in props)
        u.log("DRESS verified " + path)


if __name__ == "__main__":
    update_maps()
