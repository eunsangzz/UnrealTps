"""Add equipment data, one blacksmith and six ore nodes without rebuilding the map."""
from pathlib import Path
from datetime import datetime
import shutil
import unreal

project = Path(unreal.Paths.project_dir())
source = project / 'Content/Maps/RPG_Adventure.umap'
backup = project / 'Saved/Backups' / ('EquipmentMap_' + datetime.now().strftime('%Y%m%d_%H%M%S'))
backup.mkdir(parents=True, exist_ok=False)
shutil.copy2(source, backup / source.name)

data_path = '/Game/RPG/DA_RPGEquipment'
if not unreal.EditorAssetLibrary.does_asset_exist(data_path):
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.load_class(None, '/Script/UnrealTPS.RPGEquipmentData'))
    data = unreal.AssetToolsHelpers.get_asset_tools().create_asset('DA_RPGEquipment', '/Game/RPG', None, factory)
    if not data or not unreal.EditorAssetLibrary.save_loaded_asset(data):
        raise RuntimeError('Equipment data save failed')

unreal.EditorLevelLibrary.load_level('/Game/Maps/RPG_Adventure')
sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
existing = {a.get_actor_label(): a for a in sub.get_all_level_actors()}
def signature(a):
    return (a.get_class().get_path_name(), str(a.get_actor_transform()))
before = {name: signature(a) for name, a in existing.items() if not name.startswith('Equipment_')}
cls = unreal.load_class(None, '/Script/UnrealTPS.RPGEquipmentActor')
placements = [('Equipment_Blacksmith', (-1530, 1080, 5), True)] + [
    ('Equipment_Ore_%02d' % (i+1), pos, False)
    for i, pos in enumerate([(3000, -450, 5), (5100, 700, 5), (7600, -500, 5),
                             (10400, 650, 5), (12200, -450, 5), (14500, 600, 5)])]
for name, pos, smith in placements:
    a = existing.get(name)
    if a and not isinstance(a, cls):
        raise RuntimeError('Actor name collision: ' + name)
    if not a:
        a = sub.spawn_actor_from_class(cls, unreal.Vector(*pos))
        a.set_actor_label(name)
    a.set_actor_location(unreal.Vector(*pos), False, False)
    a.set_editor_property('blacksmith', smith)
    a.get_component_by_class(unreal.SkeletalMeshComponent).set_visibility(smith)
    a.get_component_by_class(unreal.StaticMeshComponent).set_visibility(not smith)
    label = a.get_component_by_class(unreal.TextRenderComponent)
    label.set_text('BLACKSMITH [F]' if smith else 'ORE [F]')
    label.set_relative_location(unreal.Vector(0, 0, 205 if smith else 110), False, False)
after = {a.get_actor_label(): signature(a) for a in sub.get_all_level_actors() if not a.get_actor_label().startswith('Equipment_')}
if before != after:
    raise RuntimeError('Unrelated map actors changed; refusing to save')
if not unreal.EditorLoadingAndSavingUtils.save_current_level():
    raise RuntimeError('Equipment map save failed')
unreal.log('EQUIPMENT_CONTENT_READY: 1 blacksmith, 6 ores; %d existing actors preserved' % len(before))
