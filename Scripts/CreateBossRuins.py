"""Author the boss arena and add only the named portal to the backed-up adventure map."""
import math
import os
import random
import shutil
import struct
import wave
from datetime import datetime
import unreal

project = unreal.Paths.project_dir()
root = '/Game/RPG/Boss'
tools = unreal.AssetToolsHelpers.get_asset_tools()
unreal.EditorAssetLibrary.make_directory(root)
mat = unreal.load_asset(root+'/M_Telegraph')
if not mat:
    mat = tools.create_asset('M_Telegraph', root, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    color = unreal.MaterialEditingLibrary.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector)
    color.set_editor_property('constant', unreal.LinearColor(3.0,.38,.035,1))
    opacity = unreal.MaterialEditingLibrary.create_material_expression(mat, unreal.MaterialExpressionConstant)
    opacity.set_editor_property('r', .65)
    unreal.MaterialEditingLibrary.connect_material_property(color,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    unreal.MaterialEditingLibrary.connect_material_property(opacity,'',unreal.MaterialProperty.MP_OPACITY)
    unreal.MaterialEditingLibrary.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
mat.set_editor_property('used_with_instanced_static_meshes',True)
unreal.MaterialEditingLibrary.recompile_material(mat)
unreal.EditorAssetLibrary.save_loaded_asset(mat)

# Original synthesized stone impact; no external audio dependency.
soundfile = os.path.join(project, 'Saved', 'GuardianImpact.wav')
rng = random.Random(718)
with wave.open(soundfile,'wb') as wav:
    wav.setparams((1,2,22050,0,'NONE','not compressed'))
    samples=[]
    for i in range(15435):
        t=i/22050
        value=.48*math.sin(2*math.pi*(85*t-30*t*t))*math.exp(-t*7)
        value+=rng.uniform(-.28,.28)*math.exp(-t*14)
        samples.append(struct.pack('<h',int(max(-1,min(1,value))*32767)))
    wav.writeframes(b''.join(samples))
task=unreal.AssetImportTask()
task.set_editor_property('filename', soundfile)
task.set_editor_property('destination_path',root)
task.set_editor_property('destination_name','S_GuardianImpact')
task.set_editor_property('automated',True)
task.set_editor_property('replace_existing',True)
task.set_editor_property('save',True)
tools.import_asset_tasks([task])
sound=unreal.load_asset(root+'/S_GuardianImpact')
if not sound: raise RuntimeError('Impact import failed')

if not unreal.EditorLoadingAndSavingUtils.new_blank_map(False): raise RuntimeError('New map failed')
sub=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
def actor(cls,pos,label,yaw=0):
    a=sub.spawn_actor_from_class(cls,unreal.Vector(*pos),unreal.Rotator(0,yaw,0))
    a.set_actor_label(label)
    return a
def mesh(shape,pos,size,material,label,yaw=0,collision=True):
    a=actor(unreal.StaticMeshActor,pos,label,yaw)
    a.static_mesh_component.set_static_mesh(unreal.load_asset('/Engine/BasicShapes/'+shape))
    a.static_mesh_component.set_material(0,unreal.load_asset('/Game/RPG/World/M_'+material))
    a.set_actor_scale3d(unreal.Vector(*(v/100 for v in size)))
    if not collision: a.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    return a
mesh('Cylinder',(0,0,-40),(4100,4100,80),'DarkStone','Arena_Floor')
mesh('Cube',(-2400,0,-40),(1200,800,80),'Stone','Safe_Entrance_Floor')
for y in (-450,450): mesh('Cube',(-2460,y,220),(1180,100,440),'DarkStone','Entrance_Wall')
mesh('Cube',(-3030,0,220),(100,1000,440),'DarkStone','Entrance_Back')
gate=mesh('Cube',(-1850,0,225),(80,840,450),'Rune','Guardian_Seal')
gate.set_editor_property('tags',['BossGate'])
# Solid collision ring with a single entrance gap. Decorative ruin meshes stay outside the playable path.
ruin=unreal.load_asset('/Game/ElderboomVillage/Meshes/SM_Mossy_Stone_Wall_ukhgdfyga_lod3_Var1')
if not ruin: raise RuntimeError('Existing ruin asset missing')
unreal.log('RUIN_BOUNDS '+str(ruin.get_bounding_box()))
for deg in range(0,360,10):
    if 165<=deg<=195: continue
    theta=math.radians(deg)
    mesh('Cube',(2070*math.cos(theta),2070*math.sin(theta),240),(140,390,480),'Stone','Arena_Boundary',deg)
    if deg%20==0:
        a=actor(unreal.StaticMeshActor,(2120*math.cos(theta),2120*math.sin(theta),0),'Ancient_Moss_Wall',deg+90)
        a.static_mesh_component.set_static_mesh(ruin)
        a.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        a.set_actor_scale3d(unreal.Vector(2,2,2))
for deg in range(0,360,30):
    if deg==180: continue
    theta=math.radians(deg); x,y=1920*math.cos(theta),1920*math.sin(theta)
    mesh('Cube',(x,y,35),(180,180,70),'Stone','Ancient_Pillar_Base')
    mesh('Cylinder',(x,y,290),(110,110,510),'Stone','Ancient_Pillar')
    mesh('Cube',(x,y,560),(170,170,50),'DarkStone','Ancient_Capital')
    mesh('Sphere',(x,y,600),(65,65,65),'Rune','Ancient_Light',collision=False)
for deg in range(0,360,5):
    theta=math.radians(deg)
    mesh('Cube',(1750*math.cos(theta),1750*math.sin(theta),2),(8,140,3),'Rune','Arena_Rune_Ring',deg,False)
for y in (-500,500):
    mesh('Cube',(-1850,y,300),(240,190,600),'Stone','Entrance_Arch_Pier')
mesh('Cube',(-1850,0,625),(260,1200,160),'Stone','Entrance_Arch')
portalcls=unreal.load_class(None,'/Script/UnrealTPS.RPGBossPortal')
portal=actor(portalcls,(-2690,160,55),'Guardian_Return')
portal.set_editor_property('return_to_town',True)
actor(unreal.PlayerStart,(-2400,0,115),'Boss_Entrance_Start')
regioncls=unreal.load_class(None,'/Script/UnrealTPS.RPGRegion')
for title,pos,extent,safe in [('수호자의 전당',(0,0,0),(2200,2200,1500),False),('안전한 입구',(-2450,0,0),(570,430,1500),True)]:
    a=actor(regioncls,pos,'Region_'+title)
    a.set_editor_property('region_name',title)
    a.set_editor_property('safe_zone',safe)
    a.set_editor_property('min_level',5); a.set_editor_property('max_level',6)
    a.get_component_by_class(unreal.BoxComponent).set_box_extent(unreal.Vector(*extent))
nav=actor(unreal.NavMeshBoundsVolume,(-450,0,350),'Boss_Navigation')
nav.set_actor_scale3d(unreal.Vector(29,24,12))
sun=actor(unreal.DirectionalLight,(0,0,2500),'Ruins_Sun')
sun.set_actor_rotation(unreal.Rotator(-45,-30,0),False)
sun.light_component.set_intensity(5)
actor(unreal.SkyAtmosphere,(0,0,0),'Sky_Atmosphere')
sky=actor(unreal.SkyLight,(0,0,1800),'Sky_Fill')
sky.light_component.set_editor_property('real_time_capture',True)
sky.light_component.set_intensity(1.2)
world=unreal.EditorLevelLibrary.get_editor_world()
world.get_world_settings().set_editor_property('default_game_mode',unreal.load_class(None,'/Script/UnrealTPS.RPGBossGameMode'))
world.get_world_settings().set_editor_property('kill_z',-10000)
unreal.EditorLevelLibrary.set_level_viewport_camera_info(unreal.Vector(-2900,-2000,1600),unreal.Rotator(-22,35,0))
if not unreal.EditorLoadingAndSavingUtils.save_map(world,'/Game/Maps/RPG_BossRuins'): raise RuntimeError('Boss save failed')
unreal.EditorLevelLibrary.load_level('/Game/Maps/RPG_BossRuins')
for a in sub.get_all_level_actors():
    if isinstance(a,unreal.RecastNavMesh): a.set_editor_property('runtime_generation',unreal.RuntimeGenerationType.DYNAMIC)
unreal.EditorLoadingAndSavingUtils.save_current_level()
boss=unreal.load_asset('/Game/ParagonMinions/Characters/Buff/Buff_White/Meshes/Buff_White')
unreal.log('BOSS_BOUNDS '+str(boss.get_bounds()))

# Back up BEFORE any adventure edits, preserving all NPCs, herbs, scenery and spawns.
backup=os.path.join(project,'Saved','Backups','BossRuins_'+datetime.now().strftime('%Y%m%d_%H%M%S'))
os.makedirs(backup,exist_ok=True)
shutil.copy2(os.path.join(project,'Content','Maps','RPG_Adventure.umap'),backup)
unreal.log('ADVENTURE_BACKUP '+backup)
unreal.EditorLevelLibrary.load_level('/Game/Maps/RPG_Adventure')
existing={a.get_actor_label():a for a in sub.get_all_level_actors()}
if 'Guardian_Entrance' not in existing: actor(portalcls,(16000,0,55),'Guardian_Entrance',180)
if 'Guardian_Entrance_Sign' not in existing:
    sign=actor(unreal.TextRenderActor,(16000,-190,320),'Guardian_Entrance_Sign',180)
    sign.text_render.set_text('GUARDIAN  [F]\nRECOMMENDED Lv.5-6')
    sign.text_render.set_world_size(36)
if not unreal.EditorLoadingAndSavingUtils.save_current_level(): raise RuntimeError('Adventure portal save failed')
unreal.log('BOSS_RUINS_READY')
