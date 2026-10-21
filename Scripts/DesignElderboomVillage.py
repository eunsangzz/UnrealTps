"""Rebuild the town as four walled cottage gardens with instanced vegetation.

UE 5.8 PythonScript commandlet; PythonScriptPlugin,EditorScriptingUtilities.
Stages RPG_Adventure_Elderboom_Work. Never saves the live map or vendor assets.
"""
import json
import math
import os
import random
import unreal

LIVE = '/Game/Maps/RPG_Adventure'
WORK = '/Game/Maps/RPG_Adventure_Elderboom_Work'
DEMO = '/Game/ElderboomVillage/Maps/L_ElderboomVillage'
MESH = '/Game/ElderboomVillage/Meshes/'
OWN = '/Game/RPG/World/Elderboom'
PREFIX = 'EV_Design_'
sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
rng = random.Random(922611)
cache = {}

def asset(path):
    if path not in cache:
        cache[path] = unreal.load_asset(path)
        if not cache[path]: raise RuntimeError('Missing '+path)
    return cache[path]

def read_assembly(bounds):
    result = []
    for a in sub.get_all_level_actors():
        if not isinstance(a,unreal.StaticMeshActor): continue
        p = a.get_actor_location(); c = a.static_mesh_component; m = c.static_mesh
        if not m or not (bounds[0]<p.x<bounds[1] and bounds[2]<p.y<bounds[3]): continue
        if not any(s in m.get_name() for s in ('Medieval_Modular_','SM_400x200','Wooden_Bollard','Worn_Wooden_Beam')): continue
        result.append(dict(mesh=m.get_path_name(),pos=p.to_tuple(),rot=a.get_actor_rotation().to_tuple(),scale=a.get_actor_scale3d().to_tuple(),
                           materials=[c.get_material(i).get_path_name() if c.get_material(i) else None for i in range(c.get_num_materials())]))
    return result

assert levels.load_level(DEMO)
assemblies = [read_assembly((1240,2320,1580,2040)),read_assembly((580,1260,3300,4650))]
assert len(assemblies[0])>=30 and len(assemblies[1])>=25, 'Incomplete sample cottage'
assert levels.load_level(LIVE)
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert unreal.EditorLoadingAndSavingUtils.save_map(w,WORK)
assert levels.load_level(WORK)
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()

def protected():
    result = {}
    for a in sub.get_all_level_actors():
        p = a.get_actor_location()
        if a.get_class().get_name() in ('RPGRegion','RPGFieldSpawn','RPGQuestActor','RPGBossPortal','PlayerStart','NavMeshBoundsVolume') or p.x>2250:
            row = [a.get_class().get_name(),p.to_tuple(),a.get_actor_rotation().to_tuple(),a.get_actor_scale3d().to_tuple()]
            if isinstance(a,unreal.StaticMeshActor):
                c=a.static_mesh_component
                row += [c.static_mesh.get_path_name() if c.static_mesh else None,[c.get_material(i).get_path_name() if c.get_material(i) else None for i in range(c.get_num_materials())]]
            result[a.get_name()] = row
    return result

before = protected(); removed = 0; removed_overgrown_trees = 0
for a in list(sub.get_all_level_actors()):
    name=a.get_actor_label()
    # Older hand-placed, full-sized trees intersect the new houses and camera.
    # Keep the seeded perimeter trees and all trees beyond the town boundary.
    m=a.static_mesh_component.static_mesh if isinstance(a,unreal.StaticMeshActor) else None
    overgrown=m and 'BlackAlder' in m.get_name() and a.get_actor_location().x<=2250 and not name.startswith('EV_Foliage_')
    if (name.startswith('EV_') and not name.startswith(('EV_Foliage_','EV_Ruins_'))) or name=='Village_Plaza' or overgrown:
        if overgrown: removed_overgrown_trees+=1
        sub.destroy_actor(a); removed+=1

created=[]; obstacles=[]; paths=[]
def mesh(path,pos,name,scale=(1,1,1),rot=None,materials=None,folder='Details'):
    a=sub.spawn_actor_from_class(unreal.StaticMeshActor,unreal.Vector(*pos),rot or unreal.Rotator())
    a.set_actor_label(PREFIX+name); a.set_folder_path('ElderboomVillage/Design/'+folder)
    c=a.static_mesh_component; c.set_static_mesh(asset(path)); c.set_mobility(unreal.ComponentMobility.STATIC)
    c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION); c.set_editor_property('can_ever_affect_navigation',False)
    a.set_actor_scale3d(unreal.Vector(*scale))
    if materials:
        for i,m in enumerate(materials):
            if m: c.set_material(i,asset(m))
    created.append(a)
    return a

def block(pos,size,name,yaw=0,visible=False,material=None):
    a=mesh('/Engine/BasicShapes/Cube',pos,name,tuple(v/100 for v in size),unreal.Rotator(yaw=yaw),[material] if material else None,'Collision' if not visible else 'Paths')
    c=a.static_mesh_component; c.set_collision_profile_name('BlockAll'); c.set_collision_enabled(unreal.CollisionEnabled.QUERY_AND_PHYSICS)
    c.set_editor_property('can_ever_affect_navigation',True)
    if not visible:
        c.set_visibility(False); c.set_hidden_in_game(True); c.set_cast_shadow(False)
    return a

def prop(name,x,y,label,scale=1,yaw=0,z=0,collision=None,rot=None):
    m=asset(MESH+name); b=m.get_bounding_box()
    a=mesh(m.get_path_name(),(x,y,z-b.min.z*scale),label,(scale,scale,scale),rot or unreal.Rotator(yaw=yaw))
    if collision:
        block((x,y,z+collision[2]/2),collision,label+'Collision',yaw)
        obstacles.append((x,y,max(collision[0],collision[1])/2+40))
    return a

pathmat=OWN+'/M_EV_FieldPath'
plazamat=OWN+'/M_EV_Plaza'
stonemat='/Game/ElderboomVillage/Materials/MI_Castle_Wall_sctv3_2K'
for a in sub.get_all_level_actors():
    if isinstance(a,unreal.StaticMeshActor) and a.get_actor_location().x<=2250 and a.get_actor_label() in ('Field_Rock','World_Boundary'):
        a.static_mesh_component.set_material(0,asset(stonemat))

def path(p1,p2,width,name):
    dx=p2[0]-p1[0];dy=p2[1]-p1[1];length=math.hypot(dx,dy)
    a=mesh('/Engine/BasicShapes/Cube',((p1[0]+p2[0])/2,(p1[1]+p2[1])/2,.7),name,((length+12)/100,width/100,.014),
           unreal.Rotator(yaw=math.degrees(math.atan2(dy,dx))),[pathmat],'Paths')
    paths.append((p1,p2,width/2+45))
    return a

# Main road surface stays flush to the existing collision floor.
for a in sub.get_all_level_actors():
    if a.get_actor_label().startswith('Travel_Road') and a.get_actor_location().x<2250:
        p=a.get_actor_location();p.z=.7;a.set_actor_location(p,False,False)
        s=a.get_actor_scale3d();s.z=.014;a.set_actor_scale3d(s)
        a.static_mesh_component.set_material(0,asset(pathmat))
paths.append(((-1500,0),(2250,0),280))
plaza=mesh('/Engine/BasicShapes/Cylinder',(0,0,1),'Plaza',(15.5,15.5,.02),materials=[plazamat],folder='Plaza')

# Footprints and garden bounds deliberately leave broad access around the plaza.
lots=[dict(id=1,center=(-1250,1660),kind=0,yaw=180,rect=(-2180,-340,850,2420),gate=(-1250,850),front=(-1250,1260)),
      dict(id=2,center=(850,1750),kind=1,yaw=-90,rect=(-70,1820,950,2530),gate=(850,950),front=(850,1310)),
      dict(id=3,center=(-1250,-1750),kind=1,yaw=90,rect=(-2180,-340,-2530,-950),gate=(-1250,-950),front=(-1250,-1310)),
      dict(id=4,center=(850,-1700),kind=0,yaw=0,rect=(-70,1820,-2460,-850),gate=(850,-850),front=(850,-1280))]
house_boxes=[]
for lot in lots:
    i=lot['id']; x,y=lot['center']; yaw=lot['yaw']; kind=lot['kind']; angle=math.radians(yaw)
    cx,cy=(1777,1807) if kind==0 else (914,3971)
    sx,sz=(1.12,1.25) if kind==0 else (1.05,1.23)
    for j,row in enumerate(assemblies[kind]):
        dx=(row['pos'][0]-cx)*sx;dy=(row['pos'][1]-cy)*sx
        roll,pitch,old_yaw=row['rot']
        mesh(row['mesh'],(x+dx*math.cos(angle)-dy*math.sin(angle),y+dx*math.sin(angle)+dy*math.cos(angle),(row['pos'][2]-100)*sz+10),
             'House%d_%02d'%(i,j),(row['scale'][0]*sx,row['scale'][1]*sx,row['scale'][2]*sz),
             unreal.Rotator(pitch=pitch,yaw=old_yaw+yaw,roll=roll),row['materials'],'House%d'%i)
    width,depth=(1200,480) if kind==0 else (1230,590)
    block((x,y,4),(width+22,depth+20,8),'Foundation%d'%i,visible=True,material=stonemat)
    block((x,y,145),(width-25,depth-22,280),'HouseHull%d'%i)
    house_boxes.append((x-width/2-55,x+width/2+55,y-depth/2-55,y+depth/2+55))
    path((lot['gate'][0],0),lot['gate'],210,'GardenApproach%d'%i)
    path(lot['gate'],lot['front'],200,'GardenPath%d'%i)

wall_mesh=asset(MESH+'SM_Mossy_Stone_Wall_ukhgdfyga_lod3_Var1')
wall_bounds=wall_mesh.get_bounding_box(); wall_width=wall_bounds.max.x-wall_bounds.min.x
wall_count=0
def wall(p1,p2,name,height=1,collide=True):
    global wall_count
    dx=p2[0]-p1[0];dy=p2[1]-p1[1];length=math.hypot(dx,dy);yaw=math.degrees(math.atan2(dy,dx));n=max(1,math.ceil(length/295))
    for j in range(n):
        t=(j+.5)/n; h=height*rng.uniform(.93,1.06)
        mesh(wall_mesh.get_path_name(),(p1[0]+dx*t,p1[1]+dy*t,-wall_bounds.min.z*h),name+'_%02d'%j,
             ((length/n+12)/wall_width,1,h),unreal.Rotator(yaw=yaw),folder='GardenWalls')
        wall_count+=1
    if collide:
        block(((p1[0]+p2[0])/2,(p1[1]+p2[1])/2,40*height),(length,45,80*height),name+'Hull',yaw)
for lot in lots:
    x1,x2,y1,y2=lot['rect'];gx,gy=lot['gate'];i=lot['id'];back=y2 if gy==y1 else y1
    wall((x1,y1),(x1,y2),'Lot%dWest'%i)
    wall((x2,y1),(x2,y2),'Lot%dEast'%i)
    wall((x1,back),(x2,back),'Lot%dBack'%i)
    wall((x1,gy),(gx-210,gy),'Lot%dFrontL'%i)
    wall((gx+210,gy),(x2,gy),'Lot%dFrontR'%i)
    for k,xx in enumerate((gx-215,gx+215)):
        prop('SM_Wooden_Bollard_tlttae1fa_lod3',xx,gy,'GatePost%d_%d'%(i,k),1.45,collision=(38,38,115))

# Low broken stone edging gives the shared plaza a finished, walkable edge.
for deg in range(30,335,15):
    if 150<deg<210: continue
    t=math.radians(deg)
    mesh(wall_mesh.get_path_name(),(775*math.cos(t),775*math.sin(t),-wall_bounds.min.z*.14),'PlazaEdge%d'%deg,
         (.6,.7,.14),unreal.Rotator(yaw=deg+90),folder='Plaza')
prop('SM_Old_Stone_Well_ufhoagrfa_lod0_Var1',60,435,'Well',.95,z=2,collision=(255,255,100))
prop('SM_Japanese_Wooden_Well_Roof_ui2jbif_lod0',60,435,'WellRoof',1.1,z=2)
for j,(x,y,yaw) in enumerate([(-450,480,0),(505,425,180)]):
    prop('SM_Old_Wooden_Bench_udlufetqx_lod3',x,y,'PlazaBench%d'%j,.95,yaw,z=2,collision=(220,60,103))

# Each yard has a different collection of everyday props.
prop('SM_Blacksmith_Anvil_uckmegpfa_lod3',-1730,1150,'SmithAnvil',1.3,yaw=25,collision=(95,85,90))
prop('SM_Chopped_Wood_Pile_rlCaz_lod3_Var1',-1910,2010,'SmithTimber',1.2,yaw=90,collision=(280,290,135))
prop('SM_Old_Wooden_Bench_uchpfjefa_lod3',-1720,2190,'SmithBench',1.15,yaw=90,collision=(220,50,60))
prop('SM_Campfire_uenpfeifa_lod3_Var1',-1840,1420,'ColdHearth',1.15)
for j,(x,y) in enumerate([(-750,1140),(-645,1230),(-2020,2180),(1310,1230),(1415,1210),(-1840,-1280),(1270,-1270),(1340,-1200)]):
    prop('SM_Wooden_Barrel_uc2ichvqx_lod3',x,y,'Barrel%d'%j,rng.uniform(1.1,1.5),yaw=rng.uniform(0,360),collision=(65,65,85))
for j,(x,y,s) in enumerate([(1450,2110,1.15),(1550,2300,.9),(1320,2280,1.05)]):
    prop('SM_Round_Hay_Bale_rlCay_lod3',x,y,'Hay%d'%j,s,yaw=20*j,collision=(180,150,165))
prop('SM_Old_Wooden_Trough_ugrxdbsfa_lod3_Var1',1570,1540,'FarmTrough',1.15,collision=(95,310,100))
prop('SM_Chopped_Wood_Pile_rlCaz_lod3_Var1',-1840,-2180,'CottageWood',1,yaw=180,collision=(230,255,110))
prop('SM_Old_Wooden_Bench_udlufetqx_lod3',-740,-1260,'CottageBench',1,yaw=180,collision=(230,60,115))
prop('SM_Old_Wooden_Carafe_udzjebtfa_lod3_Var1',1350,-1290,'GardenCarafe',.9)
prop('SM_Old_Metal_Pot_ufljdc2fa_lod3_Var1',1430,-1270,'GardenPot',1.4)
prop('SM_Wooden_Wheel_ugciag2ga_lod3_Var1',-1870,-1450,'CottageWheel',.9,z=80,rot=unreal.Rotator(pitch=75,yaw=25))

# Small planted beds in the southeast garden; stone edges are low enough to step over.
beds=[]
for j,(x,y) in enumerate([(1320,-2120),(1320,-2310),(420,-2150)]):
    mesh('/Engine/BasicShapes/Cube',(x,y,3),'BedSoil%d'%j,(3.4,1.3,.06),materials=[pathmat],folder='Gardens')
    for side in (-1,1):
        wall((x-175,y+side*78),(x+175,y+side*78),'Bed%dEdge%d'%(j,side),height=.18,collide=False)
    beds.append((x,y))

# Timber entrance frames the route into the meadow, with no overhead collision.
for side in (-1,1):
    wall((2135,side*620),(2135,side*1060),'EntranceWall%d'%side,height=1.3)
    prop('SM_Worn_Wooden_Beam_tgmsdc0fa_lod3',2135,side*590,'EntrancePost%d'%side,1.65,collision=(65,65,400))
beam=asset(MESH+'SM_Worn_Wooden_Beam_tgmsdc0fa_lod3'); bb=beam.get_bounding_box()
mesh(beam.get_path_name(),(2135,70,390),'EntranceLintel',(1.7,1.7,5.1),unreal.Rotator(roll=90),folder='Entrance')

# Pull four trees away from the new garden walls. Field trees remain untouched.
tree_moves={'EV_Foliage_Tree_001':(-2470,-2760),'EV_Foliage_Tree_002':(-2470,2760),
            'EV_Foliage_Tree_014':(1630,-2930),'EV_Foliage_Tree_015':(1620,3000)}
actors={a.get_actor_label():a for a in sub.get_all_level_actors()}
for label,(x,y) in tree_moves.items():
    tree=actors.get(label)
    if not tree: continue
    p=tree.get_actor_location(); tree.set_actor_location(unreal.Vector(x,y,p.z),False,False)
    hull=actors.get(label.replace('Tree_','Collision_'))
    if hull:
        p=hull.get_actor_location();hull.set_actor_location(unreal.Vector(x,y,p.z),False,False)

def distance_segment(x,y,a,b):
    dx=b[0]-a[0];dy=b[1]-a[1]
    t=max(0,min(1,((x-a[0])*dx+(y-a[1])*dy)/(dx*dx+dy*dy)))
    return math.hypot(x-a[0]-t*dx,y-a[1]-t*dy)
def clear_ground(x,y):
    if math.hypot(x,y)<820: return False
    if any(x1<x<x2 and y1<y<y2 for x1,x2,y1,y2 in house_boxes): return False
    if any(distance_segment(x,y,a,b)<width for a,b,width in paths): return False
    if any(math.hypot(x-ox,y-oy)<r for ox,oy,r in obstacles): return False
    return True

# Five foliage types use native instancing, so dense ground cover stays editable.
foliage_specs=[('Grass1','SM_Grass_Clumps_rbojr_Var1_lod1'),('Grass2','SM_Grass_Clumps_rbojr_Var2_lod1'),
               ('Grass3','SM_Grass_Clumps_rbojr_Var3_lod1'),('FlowerTall','SM_02_04'),('FlowerLow','SM_05_05')]
foliage_types=[]; groups=[[] for _ in foliage_specs]
for suffix,mesh_name in foliage_specs:
    dest=OWN+'/FT_EV_Design_'+suffix
    ft=unreal.load_asset(dest)
    if not ft: ft=unreal.EditorAssetLibrary.duplicate_asset('/Game/ElderboomVillage/Foliages/SMF_flower_02_04',dest)
    assert ft
    ft.set_editor_property('mesh',asset(MESH+mesh_name))
    ft.set_editor_property('cast_shadow',False)
    ft.set_editor_property('cull_distance',unreal.Int32Interval(min=4500,max=6500))
    unreal.EditorAssetLibrary.save_loaded_asset(ft,only_if_is_dirty=False)
    unreal.InstancedFoliageActor.remove_all_instances(w,ft)
    foliage_types.append(ft)

def instance(group,x,y,scale):
    m=asset(MESH+foliage_specs[group][1]);b=m.get_bounding_box()
    groups[group].append(unreal.Transform(location=unreal.Vector(x,y,-b.min.z*scale),rotation=unreal.Rotator(yaw=rng.uniform(0,360)),scale=unreal.Vector(scale,scale,scale)))
for x0 in range(-2700,2140,72):
    for y0 in range(-3850,3850,72):
        x=x0+rng.uniform(-29,29);y=y0+rng.uniform(-29,29)
        if not clear_ground(x,y): continue
        if rng.random()<.08: continue
        instance(rng.randrange(3),x,y,rng.uniform(.8,1.55))
        # Irregular flowers near gardens and the western green verge.
        if abs(y)<2750 and rng.random()<.075:
            instance(rng.choice([3,4]),x+rng.uniform(-30,30),y+rng.uniform(-30,30),rng.uniform(.65,1.15))
for x,y in beds:
    for dx in (-120,-60,0,60,120):
        for dy in (-32,32): instance(4,x+dx,y+dy,.7)
for ft,transforms in zip(foliage_types,groups):
    unreal.InstancedFoliageActor.add_instances(w,ft,transforms)
for a in sub.get_all_level_actors():
    if isinstance(a,unreal.InstancedFoliageActor):
        for c in a.get_components_by_class(unreal.HierarchicalInstancedStaticMeshComponent):
            c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
            c.set_editor_property('can_ever_affect_navigation',False)
            c.set_cast_shadow(False)
            # The supplied grass billboard LOD shows bright cross-shaped cards.
            # These small lod1 meshes are already reduced; keep their blade geometry.
            if c.static_mesh and 'Grass_Clumps' in c.static_mesh.get_name():
                c.set_forced_lod_model(1)

if protected()!=before: raise RuntimeError('Field or gameplay actors changed')
unreal.EditorLevelLibrary.set_level_viewport_camera_info(unreal.Vector(-2950,-3300,2400),unreal.Rotator(pitch=-27,yaw=43))
assert unreal.EditorLoadingAndSavingUtils.save_map(w,WORK)
report=dict(working_map=WORK,removed_actors=removed,added_static_actors=len(created),houses=4,walled_gardens=4,
            removed_overgrown_trees=removed_overgrown_trees,
            sample_parts=[len(a) for a in assemblies],stone_wall_segments=wall_count,
            foliage={name:len(instances) for (name,_),instances in zip(foliage_specs,groups)},
            protected_actors=len(before),lots=lots)
with open(os.path.join(unreal.Paths.project_saved_dir(),'VillageDesignReport.json'),'w',encoding='utf-8') as f:
    json.dump(report,f,ensure_ascii=False,indent=2)
unreal.log('VILLAGE_DESIGN_STAGED '+json.dumps(report))
