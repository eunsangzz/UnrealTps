"""Stage a compact Elderboom town without rebuilding the RPG world.

Run with UE 5.8 PythonScript commandlet and PythonScriptPlugin,
EditorScriptingUtilities enabled. Writes RPG_Adventure_Elderboom_Work and
three project-owned materials under /Game/RPG/World/Elderboom.
The original map and vendor assets are never saved by this script.
"""
import json
import math
import os
import re
import unreal

SOURCE = '/Game/Maps/RPG_Adventure'
WORK = '/Game/Maps/RPG_Adventure_Elderboom_Work'
DEMO = '/Game/ElderboomVillage/Maps/L_ElderboomVillage'
ROOT = '/Game/ElderboomVillage/Meshes/'
sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

def load(path):
    obj = unreal.load_asset(path)
    if not obj:
        raise RuntimeError('Missing asset: ' + path)
    return obj

def ground_material(name, texture_name, base_color=None):
    """World-space tiling; optional soft blend into the existing field palette."""
    root = '/Game/RPG/World/Elderboom'
    path = root + '/' + name
    mat = unreal.load_asset(path)
    if mat:
        return mat
    unreal.EditorAssetLibrary.make_directory(root)
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name,root,unreal.Material,unreal.MaterialFactoryNew())
    lib = unreal.MaterialEditingLibrary
    def expr(cls):
        return lib.create_material_expression(mat,cls)
    pos = expr(unreal.MaterialExpressionWorldPosition)
    mask = expr(unreal.MaterialExpressionComponentMask)
    mask.set_editor_property('r',True); mask.set_editor_property('g',True)
    if not lib.connect_material_expressions(pos,'',mask,''):
        raise RuntimeError('Cannot connect world-position UVs')
    uv = expr(unreal.MaterialExpressionMultiply)
    uv.set_editor_property('const_b',.0025)
    lib.connect_material_expressions(mask,'',uv,'A')
    tex = expr(unreal.MaterialExpressionTextureSample)
    tex.set_editor_property('texture',load('/Game/ElderboomVillage/Textures/'+texture_name))
    lib.connect_material_expressions(uv,'',tex,'UVs')
    color = tex
    output = 'RGB'
    if base_color:
        base = expr(unreal.MaterialExpressionConstant3Vector)
        base.set_editor_property('constant',unreal.LinearColor(*base_color,1))
        center = expr(unreal.MaterialExpressionConstant3Vector)
        center.set_editor_property('constant',unreal.LinearColor(-375,0,0,1))
        fade = expr(unreal.MaterialExpressionSphereMask)
        fade.set_editor_property('attenuation_radius',2800)
        fade.set_editor_property('hardness_percent',60)
        lib.connect_material_expressions(pos,'',fade,'A')
        lib.connect_material_expressions(center,'',fade,'B')
        color = expr(unreal.MaterialExpressionLinearInterpolate)
        lib.connect_material_expressions(base,'',color,'A')
        lib.connect_material_expressions(tex,'RGB',color,'B')
        lib.connect_material_expressions(fade,'',color,'Alpha')
        output = ''
    lib.connect_material_property(color,output,unreal.MaterialProperty.MP_BASE_COLOR)
    rough = expr(unreal.MaterialExpressionConstant)
    rough.set_editor_property('r',.9)
    lib.connect_material_property(rough,'',unreal.MaterialProperty.MP_ROUGHNESS)
    lib.recompile_material(mat)
    if not unreal.EditorAssetLibrary.save_loaded_asset(mat):
        raise RuntimeError('Cannot save '+path)
    return mat

# Read one complete cottage assembly, including its per-instance roof materials.
# Its wall footprint is x=1252..2302, y=1607..2007; ground is z=100.
if not levels.load_level(DEMO):
    raise RuntimeError('Cannot load Elderboom demo')
assembly = []
for a in sub.get_all_level_actors():
    if not isinstance(a, unreal.StaticMeshActor):
        continue
    p = a.get_actor_location()
    c = a.static_mesh_component
    m = c.static_mesh
    if not m or not (1240 < p.x < 2320 and 1580 < p.y < 2040):
        continue
    if not any(s in m.get_name() for s in ('Medieval_Modular_', 'SM_400x200', 'Wooden_Bollard')):
        continue
    assembly.append(dict(mesh=m.get_path_name(), pos=p.to_tuple(),
                         rot=a.get_actor_rotation().to_tuple(), scale=a.get_actor_scale3d().to_tuple(),
                         materials=[c.get_material(i).get_path_name() if c.get_material(i) else None
                                    for i in range(c.get_num_materials())]))
if len(assembly) < 30:
    raise RuntimeError('Incomplete cottage assembly: %d' % len(assembly))

if not levels.load_level(SOURCE):
    raise RuntimeError('Cannot load RPG source')
if any(a.get_actor_label().startswith('EV_Design_') for a in sub.get_all_level_actors()):
    raise RuntimeError('The detailed garden village is already installed. Use DesignElderboomVillage.py to rebuild it.')
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if not unreal.EditorLoadingAndSavingUtils.save_map(world, WORK):
    raise RuntimeError('Cannot create working copy')
if not levels.load_level(WORK):
    raise RuntimeError('Cannot open working copy')
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()

def snapshot():
    result = {}
    for a in sub.get_all_level_actors():
        if a.get_class().get_name() in ('RPGRegion', 'RPGFieldSpawn', 'RPGQuestActor', 'RPGBossPortal', 'PlayerStart', 'NavMeshBoundsVolume'):
            result[a.get_actor_label()] = [a.get_class().get_name(), list(a.get_actor_location().to_tuple()), list(a.get_actor_scale3d().to_tuple())]
    return result

before = snapshot()
original_names = ('Village_House', 'House_Foundation', 'House_Frame', 'Roof_Beam', 'Sloped_Roof',
                  'Front_Door', 'Doorstep', 'Window_Frame', 'Warm_Window', 'Window_Mullion', 'Chimney',
                  'Village_Well', 'Well_Water', 'Well_Post', 'Well_Canopy',
                  'Village_Gate_Post', 'Gate_Cap', 'Village_Gate', 'Village_Palisade', 'Palisade_Tip')
removed = []
for a in list(sub.get_all_level_actors()):
    name = a.get_actor_label()
    legacy = any(re.fullmatch(re.escape(prefix) + r'(?:_?\d+)?', name) for prefix in original_names)
    p = a.get_actor_location()
    town_tree = -2700 < p.x < 2200 and abs(p.y) < 2700 and name.startswith(('Tree_Trunk', 'Leaf_Canopy', 'Pine_Canopy'))
    if (name.startswith('EV_') and not name.startswith('EV_Foliage_')) or (isinstance(a, unreal.StaticMeshActor) and (legacy or town_tree)):
        removed.append(name)
        sub.destroy_actor(a)

spawned = []
def mesh(path, pos, label, scale=(1,1,1), rotation=None, materials=None):
    a = sub.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*pos), rotation or unreal.Rotator())
    a.set_actor_label('EV_' + label)
    a.set_folder_path('ElderboomVillage')
    c = a.static_mesh_component
    c.set_static_mesh(load(path))
    c.set_mobility(unreal.ComponentMobility.STATIC)
    c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    c.set_editor_property('can_ever_affect_navigation', False)
    if materials:
        for i, mat in enumerate(materials):
            if mat:
                c.set_material(i, load(mat))
    a.set_actor_scale3d(unreal.Vector(*scale))
    spawned.append(a)
    return a

def blocker(pos, size, label, hidden=True):
    a = mesh('/Engine/BasicShapes/Cube', pos, label, tuple(v / 100 for v in size))
    c = a.static_mesh_component
    c.set_collision_profile_name('BlockAll')
    c.set_collision_enabled(unreal.CollisionEnabled.QUERY_AND_PHYSICS)
    c.set_editor_property('can_ever_affect_navigation', True)
    if hidden:
        c.set_visibility(False)
        c.set_hidden_in_game(True)
        c.set_cast_shadow(False)
    else:
        c.set_material(0, load('/Game/ElderboomVillage/Materials/MI_Castle_Wall_sctv3_2K'))
    return a

# Local source geometry is transformed as a unit, preserving pitch and roll.
houses = [(-1250, 1350, 0), (550, 1500, 0), (-1250, -1400, 180), (550, -1450, 180)]
for index, (x, y, yaw) in enumerate(houses, 1):
    angle = math.radians(yaw)
    for j, row in enumerate(assembly):
        dx, dy = (row['pos'][0]-1777)*1.15, (row['pos'][1]-1807)*1.15
        pos = (x+dx*math.cos(angle)-dy*math.sin(angle), y+dx*math.sin(angle)+dy*math.cos(angle), (row['pos'][2]-100)*1.25+22)
        roll, pitch, old_yaw = row['rot']
        mesh(row['mesh'], pos, 'House%d_%02d' % (index,j),
             (row['scale'][0]*1.15,row['scale'][1]*1.15,row['scale'][2]*1.25),
             unreal.Rotator(pitch=pitch,yaw=old_yaw+yaw,roll=roll),row['materials'])
    blocker((x,y,10),(1230,480,20),'Foundation%d'%index,False)
    # Exteriors only: a simple solid hull closes door apertures and prevents camera clipping.
    blocker((x,y,157),(1200,446,290),'HouseCollision%d'%index)

def prop(name, x,y, label, scale=1, yaw=0, z=0, collision=None):
    m = load(ROOT+name)
    b = m.get_bounding_box()
    a = mesh(m.get_path_name(),(x,y,z-b.min.z*scale),label,(scale,scale,scale),unreal.Rotator(yaw=yaw))
    if collision:
        blocker((x,y,z+collision[2]/2),collision,label+'Collision')
    return a

prop('SM_Old_Stone_Well_ufhoagrfa_lod0_Var1',-150,480,'Well',.9,z=16,collision=(250,250,95))
prop('SM_Japanese_Wooden_Well_Roof_ui2jbif_lod0',-150,480,'WellRoof',1.1,z=16)
for i,(x,y,yaw) in enumerate([(-650,620,0),(460,620,180)]):
    prop('SM_Old_Wooden_Bench_udlufetqx_lod3',x,y,'Bench%d'%i,yaw=yaw,collision=(230,65,110))
for i,(x,y) in enumerate([(-1770,960),(-1660,960),(1050,1090),(1100,-1070),(-1740,-1020)]):
    prop('SM_Wooden_Barrel_uc2ichvqx_lod3',x,y,'Barrel%d'%i,1.35,collision=(58,58,80))
prop('SM_Chopped_Wood_Pile_rlCaz_lod3_Var1',-1200,-1760,'Firewood',1,yaw=180,collision=(225,255,110))
prop('SM_Old_Wooden_Trough_ugrxdbsfa_lod3_Var1',1280,1440,'Trough',1,collision=(80,265,85))
prop('SM_Round_Hay_Bale_rlCay_lod3',1280,-1650,'Hay',1,collision=(160,130,145))

# Low fences frame the exit; the central 12 m opening stays clear.
for side in (-1,1):
    for i in range(6):
        y = side*(650+i*300)
        prop('SM_Modular_Fence_ufflaitdw_lod3_Var2',2150,y,'Fence%d_%d'%(side,i),yaw=side*90)
    blocker((2150,side*1525,60),(45,1770,120),'FenceCollision%d'%side)

if not any(a.get_actor_label().startswith('EV_Foliage_Tree_') for a in sub.get_all_level_actors()):
    for i,(x,y,s) in enumerate([(-2150,2100,.6),(-2250,-2200,.55),(1550,2550,.6),(1550,-2500,.55)]):
        prop('SM_BlackAlder_Field_04',x,y,'Tree%d'%i,s,collision=(65,65,300))
for i,(x,y) in enumerate([(-1860,1060),(-1610,1020),(-910,1060),(980,1160),(1220,1790),(-1840,-1750),(-850,-1740),(940,-1760),(1820,1150),(1820,-1050)]):
    prop('SM_Grass_Clumps_rbojr_Var1_lod1',x,y,'Grass%d'%i,1.5)

ground = unreal.load_asset('/Game/RPG/World/Elderboom/M_EV_FieldTerrain') or ground_material('M_EV_Ground','T_Mossy_Ground_xiboab2r_4K_D',(.19,.31,.085))
road = unreal.load_asset('/Game/RPG/World/Elderboom/M_EV_FieldPath') or ground_material('M_EV_Path','T_Mossy_Forest_Floor_wgsuea3_4K_D',(.49,.36,.19))
plaza = ground_material('M_EV_Plaza','T_Castle_Wall_sctv3_2K_D')
for a in sub.get_all_level_actors():
    if isinstance(a,unreal.StaticMeshActor):
        name = a.get_actor_label()
        if name == 'Town_Ground':
            a.static_mesh_component.set_material(0,ground)
        elif name == 'Village_Plaza':
            a.static_mesh_component.set_material(0,plaza)
        elif name.startswith('Travel_Road') and a.get_actor_location().x < 2200:
            a.static_mesh_component.set_material(0,road)

# The existing route, quest position, safe region, field and boss actors are retained.
after = snapshot()
if before != after:
    raise RuntimeError('Gameplay actor transforms changed unexpectedly')
if sum(a.get_class().get_name()=='RPGFieldSpawn' for a in sub.get_all_level_actors()) != 12:
    raise RuntimeError('Expected twelve field spawns')
settings = world.get_world_settings()
if settings.get_editor_property('default_game_mode').get_name() != 'RPGWorldGameMode':
    raise RuntimeError('Incorrect adventure GameMode')
unreal.EditorLevelLibrary.set_level_viewport_camera_info(unreal.Vector(-2450,-2900,2100),unreal.Rotator(pitch=-27,yaw=43,roll=0))
if not unreal.EditorLoadingAndSavingUtils.save_current_level():
    raise RuntimeError('Cannot save staged village')
report = dict(working_map=WORK, assembly_parts=len(assembly), houses=len(houses), removed=len(removed),
              added=len(spawned), preserved_gameplay=after)
with open(os.path.join(unreal.Paths.project_saved_dir(),'ElderboomApplyReport.json'),'w',encoding='utf-8') as f:
    json.dump(report,f,ensure_ascii=False,indent=2)
unreal.log('ELDERBOOM_STAGE_COMPLETE '+json.dumps({k:v for k,v in report.items() if k!='preserved_gameplay'}))
