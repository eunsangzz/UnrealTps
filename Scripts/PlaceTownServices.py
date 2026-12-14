"""Place the three service NPCs on the existing RPG map without rebuilding the village."""
from pathlib import Path
from datetime import datetime
import shutil
import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
town = '/Game/Maps/RPG_Adventure'
assert levels.load_level(town)
source = Path(ue.Paths.project_content_dir()) / 'Maps/RPG_Adventure.umap'
backup = Path(ue.Paths.project_saved_dir()) / 'Backups' / ('TownServices_' + datetime.now().strftime('%Y%m%d_%H%M%S'))
backup.mkdir(parents=True)
shutil.copy2(source, backup / source.name)
npc_class = ue.load_class(None, '/Script/UnrealTPS.RPGTownNPC')
roles = [
    ('Merchant', ue.RPGTownRole.MERCHANT, (455, -480, 87), 146, 'LtBelica', 'Belica', 'PolarStrike', 'Idle_Relaxed'),
    ('Alchemist', ue.RPGTownRole.ALCHEMIST, (900, -1120, 87), 93, 'Aurora', 'Aurora', 'SpringCeremony', 'Idle'),
    ('Ranger', ue.RPGTownRole.RANGER, (1770, 345, 87), -145, 'Wraith', 'Wraith', 'ODGreen', 'Idle_NonCombat')
]
def untouched():
    return {a.get_path_name(): str(a.get_actor_transform()) for a in actors.get_all_level_actors()
            if a.get_class() != npc_class}
before = untouched()
for label, role, pos, yaw, pack, hero, skin, clip in roles:
    base = f'/Game/Paragon{pack}/Characters/Heroes/{hero}/'
    mesh = ue.load_asset(base + f'Skins/{skin}/Meshes/{hero}_{skin}')
    idle = ue.load_asset(base + 'Animations/' + clip)
    assert mesh and idle and mesh.get_editor_property('skeleton') == idle.get_editor_property('skeleton')
    name = 'Town_' + label
    matches = [a for a in actors.get_all_level_actors() if a.get_actor_label() == name]
    if matches:
        assert len(matches)==1 and matches[0].get_class() == npc_class
        actor = matches[0]
    else:
        actor = actors.spawn_actor_from_class(npc_class, ue.Vector(*pos))
        actor.set_actor_label(name)
    actor.set_actor_location_and_rotation(ue.Vector(*pos), ue.Rotator(yaw=yaw), False, False)
    actor.set_folder_path('Village/Services')
    actor.set_editor_property('service', role)
    actor.set_editor_property('idle_clip', idle)
    body = actor.get_component_by_class(ue.SkeletalMeshComponent)
    body.set_skeletal_mesh_asset(mesh)
    ue.log(f'TOWN_READY {label} {mesh.get_name()} {clip}')
assert before == untouched()
assert sum(a.get_class()==npc_class for a in actors.get_all_level_actors())==len(roles)
assert levels.save_current_level()
ue.log(f'TOWN_SAVED {len(before)} other actors preserved, backup {backup}')
