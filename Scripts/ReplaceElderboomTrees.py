"""Replace town/field prototype trees with seeded Elderboom foliage.

UE 5.8 PythonScript commandlet, PythonScriptPlugin + EditorScriptingUtilities.
Stages RPG_Adventure_Elderboom_Work; leaves the live map and vendor assets intact.
Existing root positions and all non-tree actors are preserved.
"""
import json
import os
import random
import re
import unreal

SOURCE = '/Game/Maps/RPG_Adventure'
WORK = '/Game/Maps/RPG_Adventure_Elderboom_Work'
ROOT = '/Game/ElderboomVillage/Meshes/'
SEED = 20260922
sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

def old_trunk(a):
    return bool(re.fullmatch(r'Tree_Trunk(?:_?\d+)?|EV_Tree\d+',a.get_actor_label()))

def tree_actor(a):
    label = a.get_actor_label()
    return isinstance(a,unreal.StaticMeshActor) and (old_trunk(a) or
        bool(re.fullmatch(r'(?:Leaf_Canopy|Pine_Canopy)(?:_?\d+)?|EV_Tree\d+Collision',label)) or
        label.startswith('EV_Foliage_'))

def snapshot():
    rows = {}
    for a in sub.get_all_level_actors():
        if tree_actor(a):
            continue
        row = [a.get_class().get_name(), a.get_actor_location().to_tuple(),
               a.get_actor_rotation().to_tuple(),a.get_actor_scale3d().to_tuple()]
        if isinstance(a,unreal.StaticMeshActor):
            c = a.static_mesh_component
            row.append(c.static_mesh.get_path_name() if c.static_mesh else None)
            row.append([c.get_material(i).get_path_name() if c.get_material(i) else None for i in range(c.get_num_materials())])
        rows[a.get_actor_label()] = row
    return rows

assert levels.load_level(SOURCE), 'Cannot load adventure map'
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert unreal.EditorLoadingAndSavingUtils.save_map(world,WORK), 'Cannot stage map'
assert levels.load_level(WORK), 'Cannot open staged map'
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
before = snapshot()
anchors = []
removed = 0
for a in list(sub.get_all_level_actors()):
    if not tree_actor(a):
        continue
    if old_trunk(a) or a.get_actor_label().startswith('EV_Foliage_Tree_'):
        p = a.get_actor_location()
        b = a.static_mesh_component.static_mesh.get_bounding_box()
        anchors.append((p.x,p.y,p.z+b.min.z*a.get_actor_scale3d().z))
    sub.destroy_actor(a)
    removed += 1
if len(anchors) < 20:
    raise RuntimeError('Expected existing town and field trees; found %d'%len(anchors))
anchors.sort()
rng = random.Random(SEED)
names = ['SM_BlackAlder_Field_04','SM_BlackAlder_Field_02','SM_BlackAlder_Forest_01','SM_BlackAlder_Forest_05_PP']
meshes = {n:unreal.load_asset(ROOT+n) for n in names}
if not all(meshes.values()):
    raise RuntimeError('Missing Elderboom tree mesh')
cylinder = unreal.load_asset('/Engine/BasicShapes/Cylinder')
placements = []
for i,(x,y,z) in enumerate(anchors):
    if x < 2250:
        region = 'Town'
        height = rng.uniform(600,1000)
        name = rng.choice([names[0],names[0],names[1],names[3]])
    elif x < 9900:
        region = 'Meadow'
        height = rng.uniform(800,1400)
        name = rng.choice([names[0],names[1],names[1],names[2]])
    else:
        region = 'Forest'
        height = rng.uniform(1000,1600)
        name = rng.choice([names[0],names[2],names[2],names[3]])
    m = meshes[name]
    b = m.get_bounding_box()
    scale = height/(b.max.z-b.min.z)
    yaw = rng.uniform(0,360)
    a = sub.spawn_actor_from_class(unreal.StaticMeshActor,unreal.Vector(x,y,z-b.min.z*scale),unreal.Rotator(yaw=yaw))
    a.set_actor_label('EV_Foliage_Tree_%03d'%i)
    a.set_folder_path('ElderboomVillage/Trees/'+region)
    a.set_actor_scale3d(unreal.Vector(scale,scale,scale))
    c = a.static_mesh_component
    c.set_static_mesh(m)
    c.set_mobility(unreal.ComponentMobility.STATIC)
    c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    c.set_editor_property('can_ever_affect_navigation',False)
    # Only the trunk blocks movement/camera/nav. Leaves remain passable.
    radius = min(30,max(15,height*.02))
    trunk_height = min(400,height*.4)
    hull = sub.spawn_actor_from_class(unreal.StaticMeshActor,unreal.Vector(x,y,z+trunk_height/2))
    hull.set_actor_label('EV_Foliage_Collision_%03d'%i)
    hull.set_folder_path('ElderboomVillage/Trees/'+region)
    hull.set_actor_scale3d(unreal.Vector(radius/50,radius/50,trunk_height/100))
    hc = hull.static_mesh_component
    hc.set_static_mesh(cylinder)
    hc.set_mobility(unreal.ComponentMobility.STATIC)
    hc.set_collision_profile_name('BlockAll')
    hc.set_collision_enabled(unreal.CollisionEnabled.QUERY_AND_PHYSICS)
    hc.set_editor_property('can_ever_affect_navigation',True)
    hc.set_visibility(False)
    hc.set_hidden_in_game(True)
    hc.set_cast_shadow(False)
    placements.append(dict(label=a.get_actor_label(),region=region,mesh=name,root=[x,y,z],height_cm=round(height,1),scale=round(scale,5),yaw=round(yaw,2)))

if before != snapshot():
    raise RuntimeError('Non-tree actor state changed')
if any(old_trunk(a) or re.match(r'^(Leaf_Canopy|Pine_Canopy)',a.get_actor_label()) for a in sub.get_all_level_actors()):
    raise RuntimeError('Prototype trees remain')
assert unreal.EditorLoadingAndSavingUtils.save_current_level(), 'Cannot save trees'
report = dict(seed=SEED,working_map=WORK,removed_actors=removed,trees=len(placements),
              preserved_non_tree_actors=len(before),placements=placements)
with open(os.path.join(unreal.Paths.project_saved_dir(),'ElderboomTreesReport.json'),'w',encoding='utf-8') as f:
    json.dump(report,f,ensure_ascii=False,indent=2)
unreal.log('ELDERBOOM_TREES_STAGED '+str(len(placements)))
