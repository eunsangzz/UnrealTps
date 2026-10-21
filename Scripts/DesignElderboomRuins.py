"""Stage the Elderboom sample church and overgrown grounds in Ancient Ruins.

UE 5.8 PythonScript commandlet, PythonScriptPlugin,EditorScriptingUtilities.
Backs up the live map; writes only RPG_Adventure_Church_Work and owned foliage types.
"""
import datetime,hashlib,json,math,os,random,shutil,unreal

LIVE='/Game/Maps/RPG_Adventure'
WORK='/Game/Maps/RPG_Adventure_Church_Work'
DEMO='/Game/ElderboomVillage/Maps/L_ElderboomVillage'
ROOT='/Game/ElderboomVillage/Meshes/'
OWN='/Game/RPG/World/Elderboom'
PREFIX='EV_Ruins_'
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
sub=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
rng=random.Random(922173)
cache={}
def asset(path):
    if path not in cache:
        cache[path]=unreal.load_asset(path)
        if not cache[path]:raise RuntimeError('Missing '+path)
    return cache[path]

# Keep the complete three-tower assembly, including unusual modeling-tool meshes.
assert levels.load_level(DEMO)
assembly=[]
for a in sub.get_all_level_actors():
    if not isinstance(a,unreal.StaticMeshActor):continue
    c=a.static_mesh_component;m=c.static_mesh;p=a.get_actor_location()
    if not m or not (2300<p.x<4400 and 2800<p.y<4700):continue
    if not any(token in m.get_name() for token in ('Medieval_Modular_','SM_400x200','SM_77C74DB9','SM_F27FCDA4','SM_MERGED_StaticMeshActor_31','Modular_Building_Door','Wooden_Bollard')):continue
    assembly.append(dict(mesh=m.get_path_name(),pos=p.to_tuple(),rot=a.get_actor_rotation().to_tuple(),scale=a.get_actor_scale3d().to_tuple(),materials=[c.get_material(i).get_path_name() if c.get_material(i) else None for i in range(c.get_num_materials())]))
assert len(assembly)==173,len(assembly)
project=unreal.Paths.project_dir();saved=unreal.Paths.project_saved_dir()
source_file=os.path.join(project,'Content/Maps/RPG_Adventure.umap')
source_hash=hashlib.sha256(open(source_file,'rb').read()).hexdigest()
backup=os.path.join(saved,'Backups','ElderboomRuinsChurch_'+datetime.datetime.now().strftime('%Y%m%d_%H%M%S'))
os.makedirs(backup,exist_ok=True);shutil.copy2(source_file,os.path.join(backup,'RPG_Adventure.umap'))
assert levels.load_level(LIVE)
w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert unreal.EditorLoadingAndSavingUtils.save_map(w,WORK)
assert levels.load_level(WORK)
w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()

tree_moves={'EV_Foliage_Tree_058':(11350,3400),'EV_Foliage_Tree_059':(11750,4100),'EV_Foliage_Tree_060':(12750,4170),'EV_Foliage_Tree_066':(15150,3500)}
legacy=('Ruins_Courtyard','Monument_Base','Ancient_Crystal','Pillar_Base','Ancient_Pillar','Pillar_Capital','Ruined_Arch_Pier','Ruined_Arch_Lintel','Fallen_Masonry')
def editable(a):
    label=a.get_actor_label()
    return label.startswith(PREFIX) or (isinstance(a,unreal.StaticMeshActor) and (
        label in tree_moves or label.replace('Collision_','Tree_') in tree_moves or
        (a.get_actor_location().x>=9900 and (label in legacy or label=='Field_Rock'))))
def snapshot(a):
    row=[a.get_class().get_name(),a.get_actor_location().to_tuple(),a.get_actor_rotation().to_tuple(),a.get_actor_scale3d().to_tuple()]
    if isinstance(a,unreal.StaticMeshActor):
        c=a.static_mesh_component
        row.extend([c.static_mesh.get_path_name() if c.static_mesh else None,[c.get_material(i).get_path_name() if c.get_material(i) else None for i in range(c.get_num_materials())],str(c.get_collision_enabled())])
    return row
protected={a.get_name():snapshot(a) for a in sub.get_all_level_actors() if not editable(a)}
def instance_signature(c):
    result=[]
    for i in range(c.get_instance_count()):
        t=c.get_instance_transform(i,True)
        result.append((t.translation.to_tuple(),t.rotation.to_tuple(),t.scale3d.to_tuple()))
    return (c.get_instance_count(),result)
old_foliage={}
for a in sub.get_all_level_actors():
    if isinstance(a,unreal.InstancedFoliageActor):
        for c in a.get_components_by_class(unreal.HierarchicalInstancedStaticMeshComponent):
            if c.get_instance_count() and c.get_instance_transform(0,True).translation.x<9900:
                old_foliage[c.get_name()]=instance_signature(c)
removed=[]
for a in list(sub.get_all_level_actors()):
    label=a.get_actor_label()
    if label.startswith(PREFIX) or (a.get_actor_location().x>=9900 and label in legacy):
        removed.append(label);sub.destroy_actor(a)

created=[];no_grass=[];paths=[]
stone='/Game/ElderboomVillage/Materials/MI_Castle_Wall_sctv3_2K'
pathmat=OWN+'/M_EV_FieldPath';paving=OWN+'/M_EV_Plaza'
def mesh(path,pos,label,scale=(1,1,1),rot=None,materials=None,folder='Details'):
    a=sub.spawn_actor_from_class(unreal.StaticMeshActor,unreal.Vector(*pos),rot or unreal.Rotator())
    a.set_actor_label(PREFIX+label);a.set_folder_path('ElderboomRuins/'+folder)
    c=a.static_mesh_component;c.set_static_mesh(asset(path));c.set_mobility(unreal.ComponentMobility.STATIC)
    c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION);c.set_editor_property('can_ever_affect_navigation',False)
    a.set_actor_scale3d(unreal.Vector(*scale))
    if materials:
        for i,m in enumerate(materials):
            if m:c.set_material(i,asset(m))
    created.append(a);return a
def box(pos,size,label,visible=True,material=stone,collide=False,yaw=0):
    a=mesh('/Engine/BasicShapes/Cube',pos,label,tuple(v/100 for v in size),unreal.Rotator(yaw=yaw),[material],folder='Grounds' if visible else 'Collision')
    c=a.static_mesh_component
    if collide:
        c.set_collision_profile_name('BlockAll');c.set_collision_enabled(unreal.CollisionEnabled.QUERY_AND_PHYSICS);c.set_editor_property('can_ever_affect_navigation',True)
    if not visible:c.set_visibility(False);c.set_hidden_in_game(True);c.set_cast_shadow(False)
    return a
def prop(name,x,y,label,scale=1,yaw=0,z=0,collide=False):
    m=asset(ROOT+name);b=m.get_bounding_box()
    a=mesh(m.get_path_name(),(x,y,z-b.min.z*scale),label,(scale,scale,scale),unreal.Rotator(yaw=yaw),folder='Cemetery')
    if collide:
        width=(b.max.x-b.min.x)*scale;depth=(b.max.y-b.min.y)*scale;height=(b.max.z-b.min.z)*scale
        box((x,y,z+height/2),(width,depth,height),label+'Hull',visible=False,collide=True,yaw=yaw)
    no_grass.append((x,y,60*scale));return a
def path(p1,p2,width,label,mat=pathmat):
    dx=p2[0]-p1[0];dy=p2[1]-p1[1];length=math.hypot(dx,dy)
    box(((p1[0]+p2[0])/2,(p1[1]+p2[1])/2,6),(length+15,width,2),label,material=mat,yaw=math.degrees(math.atan2(dy,dx)))
    paths.append((p1,p2,width/2+35))

# The sample entrance faces +X. A -90 degree turn faces it toward the main road.
center=(13950,2450);sample_center=(3350,3770);scale=1.4
for i,row in enumerate(assembly):
    dx=(row['pos'][0]-sample_center[0])*scale;dy=(row['pos'][1]-sample_center[1])*scale
    roll,pitch,yaw=row['rot']
    mesh(row['mesh'],(center[0]+dy,center[1]-dx,(row['pos'][2]-100)*scale+8),'Church_%03d'%i,
         tuple(v*scale for v in row['scale']),unreal.Rotator(roll=roll,pitch=pitch,yaw=yaw-90),row['materials'],'Church')
# Simple cross-shaped collision covers the closed nave and the three towers.
footprints=[(13458,14448,1315,3290),(13782,14128,3280,3628),(13122,13472,1317,1665),(14430,14780,1317,1665)]
for i,(x1,x2,y1,y2) in enumerate(footprints):
    box(((x1+x2)/2,(y1+y2)/2,4),(x2-x1+18,y2-y1+18,8),'ChurchFoundation%d'%i,collide=True)
    box(((x1+x2)/2,(y1+y2)/2,700),(x2-x1,y2-y1,1400),'ChurchHull%d'%i,visible=False,collide=True)
box((13950,400,6),(3000,1800,2),'Forecourt',material=paving)
path((15100,0),(16120,0),480,'PortalApproach',paving)
path((12400,0),(12400,1850),220,'CemeteryApproach')
path((12400,1850),(12400,3590),200,'CemeteryWalk')
paths.append(((9900,0),(17200,0),310))

wall_asset=asset(ROOT+'SM_Mossy_Stone_Wall_ukhgdfyga_lod3_Var1');wall_bounds=wall_asset.get_bounding_box()
wall_count=0
def wall(p1,p2,label,height=1,collide=True):
    global wall_count
    dx=p2[0]-p1[0];dy=p2[1]-p1[1];length=math.hypot(dx,dy);yaw=math.degrees(math.atan2(dy,dx));n=max(1,math.ceil(length/290))
    for j in range(n):
        t=(j+.5)/n;h=height*rng.uniform(.7,1.06)
        mesh(wall_asset.get_path_name(),(p1[0]+dx*t,p1[1]+dy*t,-wall_bounds.min.z*h),label+'_%02d'%j,((length/n+10)/(wall_bounds.max.x-wall_bounds.min.x),1,h),unreal.Rotator(yaw=yaw),folder='BrokenWalls')
        wall_count+=1
    if collide:box(((p1[0]+p2[0])/2,(p1[1]+p2[1])/2,30*height),(length,44,60*height),label+'Hull',visible=False,collide=True,yaw=yaw)

# Partial walls leave open combat spaces and multiple ways around the church.
for i,(p1,p2,h) in enumerate([((11870,2190),(12190,2190),.9),((12610,2190),(12900,2190),.7),
    ((11870,2190),(11870,2810),1),((11870,3050),(11870,3730),.7),
    ((11870,3730),(12900,3730),.8),((12900,3000),(12900,3730),.55),
    ((12600,500),(12600,830),.8),((12600,830),(13100,830),.65),
    ((15170,470),(15170,820),1),((14830,820),(15170,820),.65),
    ((13500,3850),(14000,3850),.75),((14300,3850),(14820,3850),.65),
    ((14600,2400),(14970,2400),.45),((14970,2400),(14970,2870),.8),
    ((13580,-1940),(14070,-1940),.65),((14530,-1940),(15040,-1940),.85),
    ((13580,-1940),(13580,-2320),.65),((15040,-1940),(15040,-2320),.65)]):wall(p1,p2,'Remnant%02d'%i,h)

grave_count=0
for x in (12060,12720):
    for y in (2440,2780,3120,3460):
        for dx in (-95,95):
            name='SM_Mossy_Gravestone_wjuvdeuqx_lod3_Var1' if grave_count%3==0 else 'SM_Old_Gravestone_wjuvdfeqx_lod3_Var1'
            prop(name,x+dx,y+rng.uniform(-25,25),'Grave%02d'%grave_count,rng.uniform(.85,1.2),rng.uniform(-10,10),collide=True)
            grave_count+=1
# Low fallen stones accent the wall ends without protruding onto paths.
for i,(x,y) in enumerate([(12820,3670),(11900,3000),(14920,2990),(14650,3940),(13480,-2130),(15100,-2160)]):
    mesh(wall_asset.get_path_name(),(x,y,12),'FallenWall%d'%i,(.55,.8,.3),unreal.Rotator(pitch=12,yaw=rng.uniform(0,360),roll=60),folder='BrokenWalls')
for i,(x,y,yaw) in enumerate([(13500,950,0),(14450,950,180)]):
    prop('SM_Old_Wooden_Bench_uchpfjefa_lod3',x,y,'ForecourtBench%d'%i,1.1,yaw,collide=True)

# Retain the randomized forest; move only four trees that would cover the church or graves.
actors={a.get_actor_label():a for a in sub.get_all_level_actors()}
for label,(x,y) in tree_moves.items():
    for key in (label,label.replace('Tree_','Collision_')):
        a=actors.get(key)
        if a:
            p=a.get_actor_location();a.set_actor_location(unreal.Vector(x,y,p.z),False,False)
for a in sub.get_all_level_actors():
    if isinstance(a,unreal.StaticMeshActor) and a.get_actor_label()=='Field_Rock' and a.get_actor_location().x>=9900:
        a.static_mesh_component.set_material(0,asset(stone))

def segment_distance(x,y,a,b):
    dx=b[0]-a[0];dy=b[1]-a[1];t=max(0,min(1,((x-a[0])*dx+(y-a[1])*dy)/(dx*dx+dy*dy)))
    return math.hypot(x-a[0]-dx*t,y-a[1]-dy*t)
def clear(x,y):
    if 12410<x<15490 and -540<y<1340:return False
    if any(x1-65<x<x2+65 and y1-65<y<y2+65 for x1,x2,y1,y2 in footprints):return False
    if any(segment_distance(x,y,a,b)<width for a,b,width in paths):return False
    if any(math.hypot(x-ox,y-oy)<radius for ox,oy,radius in no_grass):return False
    return True
specs=[('Grass1','SM_Grass_Clumps_rbojr_Var1_lod1'),('Grass2','SM_Grass_Clumps_rbojr_Var2_lod1'),('Grass3','SM_Grass_Clumps_rbojr_Var3_lod1'),('Flower','SM_05_05')]
types=[];groups=[[] for _ in specs]
for suffix,name in specs:
    dest=OWN+'/FT_EV_Ruins_'+suffix
    ft=unreal.EditorAssetLibrary.load_asset(dest) if unreal.EditorAssetLibrary.does_asset_exist(dest) else unreal.EditorAssetLibrary.duplicate_asset(OWN+'/FT_EV_Design_Grass1',dest)
    assert ft;ft.set_editor_property('mesh',asset(ROOT+name));ft.set_editor_property('cast_shadow',False)
    ft.set_editor_property('cull_distance',unreal.Int32Interval(min=5000,max=7000))
    unreal.EditorAssetLibrary.save_loaded_asset(ft,only_if_is_dirty=False)
    unreal.InstancedFoliageActor.remove_all_instances(w,ft);types.append(ft)
before_components={c.get_name() for a in sub.get_all_level_actors() if isinstance(a,unreal.InstancedFoliageActor) for c in a.get_components_by_class(unreal.HierarchicalInstancedStaticMeshComponent)}
for xx in range(10800,16500,90):
    for yy in range(-2900,4110,90):
        x=xx+rng.uniform(-34,34);y=yy+rng.uniform(-34,34)
        if not clear(x,y) or rng.random()<.18:continue
        group=rng.randrange(3);s=rng.uniform(.85,1.6)
        z=-asset(ROOT+specs[group][1]).get_bounding_box().min.z*s
        groups[group].append(unreal.Transform(location=unreal.Vector(x,y,z),rotation=unreal.Rotator(yaw=rng.uniform(0,360)),scale=unreal.Vector(s,s,s)))
        if 11700<x<13000 and 2100<y<3800 and rng.random()<.15:
            s=rng.uniform(.6,.95);groups[3].append(unreal.Transform(location=unreal.Vector(x+25,y,0),rotation=unreal.Rotator(yaw=rng.uniform(0,360)),scale=unreal.Vector(s,s,s)))
for ft,transforms in zip(types,groups):unreal.InstancedFoliageActor.add_instances(w,ft,transforms)
for a in sub.get_all_level_actors():
    if isinstance(a,unreal.InstancedFoliageActor):
        for c in a.get_components_by_class(unreal.HierarchicalInstancedStaticMeshComponent):
            if c.get_name() in before_components:continue
            c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION);c.set_editor_property('can_ever_affect_navigation',False);c.set_cast_shadow(False)
            if 'Grass_Clumps' in c.static_mesh.get_name():c.set_forced_lod_model(1)

after={a.get_name():snapshot(a) for a in sub.get_all_level_actors()}
assert all(after.get(k)==v for k,v in protected.items()),'Protected gameplay/town/field actors changed'
for a in sub.get_all_level_actors():
    if isinstance(a,unreal.InstancedFoliageActor):
        for c in a.get_components_by_class(unreal.HierarchicalInstancedStaticMeshComponent):
            if c.get_name() in old_foliage:
                assert old_foliage[c.get_name()]==instance_signature(c),'Existing vegetation changed'
assert unreal.EditorLoadingAndSavingUtils.save_map(w,WORK)
report=dict(working_map=WORK,source_sha256=source_hash,backup=backup,church_parts=len(assembly),church_center=center,church_scale=scale,
            removed=len(removed),created=len(created),wall_segments=wall_count,gravestones=grave_count,moved_trees=tree_moves,
            foliage={name:len(group) for (name,_),group in zip(specs,groups)},protected_actors=len(protected),protected_foliage={k:v[0] for k,v in old_foliage.items()})
with open(os.path.join(saved,'RuinsChurchReport.json'),'w',encoding='utf8') as f:json.dump(report,f,ensure_ascii=False,indent=2)
unreal.log('RUINS_CHURCH_STAGED '+json.dumps(report))
