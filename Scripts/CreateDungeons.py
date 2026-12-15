"""Author the two dungeon levels and install their village portals. Run with UE 5.8 PythonScript."""
import math
import random
import shutil
from pathlib import Path
from datetime import datetime
import unreal as u
import runpy

dress = runpy.run_path(str(Path(u.Paths.project_dir()) / "Scripts/DressDungeonArenas.py"))["dress"]

maps = ['RPG_EmberMine', 'RPG_StarSanctum']
root = Path(u.Paths.project_content_dir()) / 'Maps'
if __name__ == "__main__":
    backup = Path(u.Paths.project_saved_dir()) / 'Backups' / ('Depths_' + datetime.now().strftime('%Y%m%d_%H%M%S'))
    backup.mkdir(parents=True)
    for name in maps + ['RPG_Adventure']:
        path = root / (name + '.umap')
        if path.is_file():
            shutil.copy2(path, backup / path.name)
    u.log('DEPTHS_BACKUP ' + str(backup))
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
editor = u.get_editor_subsystem(u.UnrealEditorSubsystem)
portal = u.load_class(None, '/Script/UnrealTPS.DungeonPortal')
mode = u.load_class(None, '/Script/UnrealTPS.RPGDungeonMode')
region = u.load_class(None, '/Script/UnrealTPS.RPGRegion')
routes = [u.DungeonRoute.CANYON, u.DungeonRoute.GROVE]
rng = random.Random(3082)
cache = {}

def asset(key):
    if key.startswith('/'):
        path=key
    elif key.startswith('M_'):
        path='/Game/RPG/World/Nature/'+key
    else:
        path='/Engine/BasicShapes/'+key
    if path not in cache:
        cache[path] = u.load_asset(path)
        if not cache[path]:
            raise ValueError(path)
    return cache[path]

def glow_mat(name,rgb):
    path='/Game/RPG/Dungeons'
    if not u.EditorAssetLibrary.does_asset_exist(path+'/'+name):
        mat=u.AssetToolsHelpers.get_asset_tools().create_asset(name,path,u.Material,u.MaterialFactoryNew())
        mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
        node=u.MaterialEditingLibrary.create_material_expression(mat,u.MaterialExpressionConstant3Vector)
        node.set_editor_property('constant',u.LinearColor(*rgb,1))
        assert u.MaterialEditingLibrary.connect_material_property(node,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
        u.MaterialEditingLibrary.recompile_material(mat)
        assert u.EditorAssetLibrary.save_loaded_asset(mat)
    return path+'/'+name

fire = glow_mat('M_EmberVein',(5.4,1.1,.12))
ice = glow_mat('M_AstralVein',(.16,2.5,6.2))
stone='M_RuinedMasonry'
wood='M_OakCrossing'
seal='M_SealStone'
copper='M_CopperOre'
serial=0
prefix='Depths_'
def place(cls,xyz,name,yaw=0):
    global serial
    serial+=1
    a=actors.spawn_actor_from_class(cls,u.Vector(*xyz),u.Rotator(yaw=yaw))
    a.set_actor_label(prefix+name+'_'+str(serial))
    a.set_folder_path('Dungeons/'+name)
    return a

def mesh(shape,xyz,size,mat,name,yaw=0,solid=False):
    a=place(u.StaticMeshActor,xyz,name,yaw)
    c=a.static_mesh_component
    c.set_static_mesh(asset(shape))
    if mat: c.set_material(0,asset(mat))
    a.set_actor_scale3d(u.Vector(*(v/100 for v in size)))
    if solid:
        c.set_collision_profile_name('BlockAll')
    else:
        c.set_collision_profile_name('NoCollision')
        c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
        c.set_editor_property('can_ever_affect_navigation',False)
    return a

def box(x,y,z,w,d,h,mat,name='Stone',solid=False):
    return mesh('Cube',(x,y,z),(w,d,h),mat,name,0,solid)

def rock(x,y,z,w,d,h,mat):
    model='/Game/ModularSciFiStation/Environment/Rocks/SM_rock_0'+str(rng.randint(1,4))
    bb=asset(model).get_bounding_box()
    dims=(bb.max-bb.min).to_tuple()
    mesh(model,(x,y,z),tuple(v*100/s for v,s in zip((w,d,h),dims)),mat,'Rock',rng.uniform(-18,18))

def lamp(x,y,z,blue,energy=7000,reach=870):
    a=place(u.PointLight,(x,y,z),'Lighting')
    c=a.light_component
    c.set_mobility(u.ComponentMobility.MOVABLE)
    c.set_cast_shadows(False)
    c.set_light_color(u.LinearColor(.18,.54,1) if blue else u.LinearColor(1,.32,.09))
    c.set_intensity(energy * (.036 if blue else .06))
    c.set_attenuation_radius(reach)

def crystal(x,y,z,w,h,mat):
    mesh('Cone',(x,y,z+h*.25),(w,w,h*.5),mat,'Crystal')
    lower=mesh('Cone',(x,y,z-h*.25),(w,w,h*.5),mat,'Crystal')
    lower.set_actor_rotation(u.Rotator(pitch=180),False)

def gate(x,y,route,blue):
    mat=ice if blue else fire
    a=place(portal,(x,y,96),'Portal')
    a.set_editor_property('route',route)
    for side in [-1,1]:
        yy=y+side*119
        box(x,yy,120,65,54,240,stone if blue else wood,'Gate')
        box(x,yy,4,94,94,18,seal,'Gate')
        box(x,yy,238,83,75,15,mat,'Gate')
        box(x,yy,265,90,78,35,stone,'Gate')
    box(x,y,304,85,348,40,stone if blue else wood,'Gate')
    box(x,y,281,86,198,5,mat,'Gate')
    crystal(x,y,135,69,169,mat)
    mesh('Cylinder',(x,y,6),(195,195,11),seal,'Gate')
    mesh('Cylinder',(x,y,14),(130,130,6),mat,'Gate')

def door(x,y,width):
    a=box(x,y,300,42,width,600,seal,'Door',True)
    a.set_editor_property('tags',['DungeonDoor'])
    for side in [-1,1]:
        box(x,y+side*(width*.5+50),330,180,100,660,stone,'Arch',True)
        for h in (65,522):
            box(x,y+side*(width*.5+50),h,200,118,20,tint,'Arch')
    box(x,y,625,200,width+266,101,stone,'Arch')

def tower(x,y):
    for z,w,h,m in [(58,214,116,stone),(135,161,36,tint),(510,128,720,stone),
                    (882,162,32,tint),(950,210,104,stone)]:
        mesh('Cylinder',(x,y,z),(w,w,h),m,'Colonnade')
    crystal(x,y,1120,68,202,tint)
    for sy in [-1,1]:
        box(x,y+sy*63,530,13,6,543,tint,'Inlay')

def sidewall(x,y,side,half,blue):
    yy=y+side*(half+60)
    box(x,yy,315,2400,120,630,stone if blue else 'M_LichenBoulder','Wall',True)
    if blue:
        for dx in (-1040,-520,0,520,1040):
            tower(x+dx,yy)
            for z in (90,530):
                box(x+dx,yy-side*64,z,495,22,23,seal,'Trim')
        for dx in (-800,0,800):
            lamp(x+dx,yy-side*145,285,True,8500)
            model='/Game/ElderboomVillage/Meshes/SM_BlackAlder_Forest_01'
            mesh(model,(x+dx,yy+side*560,-60),(110,110,120),None,'Tree')
    else:
        for dx in range(-1200,1201,300):
            rock(x+dx,yy+side*205,350,590,630,rng.uniform(1010,1570),'M_LichenBoulder')
            rock(x+dx,yy,40,360,280,rng.uniform(125,245),copper)
        for dx in (-910,0,910):
            for n in range(4):
                crystal(x+dx+n*41,yy-side*117,104,44,rng.randint(185,335),tint)
            lamp(x+dx,yy-side*184,247,False,11500)
        for dx in (-1060,-355,355,1060):
            box(x+dx,yy-side*62,372,110,100,762,wood,'Shoring')
            box(x+dx,yy-side*62,679,160,151,92,copper,'Shoring')
            if side>0:
                box(x+dx,y,787,124,half*2+273,115,wood,'Shoring')
                box(x+dx,y,716,72,212,31,tint,'Lantern')
                lamp(x+dx,y,625,False,10500,1050)

def layout(blue, small=False):
    global tint
    tint=ice if blue else fire
    last=1 if small else 2
    shift=600 if blue else -600
    floor='M_AbbeyPaving' if blue else 'M_GuardianPaving'
    box(-300,0,-45,1400,900,90,floor,'Vestibule',True)
    box(-1040,0,315,80,1050,630,stone,'Vestibule',True)
    for s in (-1,1):
        box(-300,510*s,315,1400,120,630,stone,'Vestibule',True)
    gate(-795,0,u.DungeonRoute.RETURN,blue)
    door(270,0,900)
    for j in range(1,last+1):
        x=j*3200
        box(x,shift/2,-45,800,660,90,wood if not blue else floor,'Bridge',True)
        for s in [-1,1]:
            box(x,shift/2+385*s,310,800,110,620,stone,'Bridge',True)
            box(x,shift/2+319*s,85,800,15,9,tint,'Trim')
        door(x,shift/2,660)
        lamp(x-170,shift/2,410,blue,11000)
    for j in range(last+1):
        x=j*3200+1600
        y=shift if j==1 else 0
        half=([1080,1440,1240] if blue else [970,1120,1160])[j]
        box(x,y,-45,2400,half*2,90,floor,'Floor',True)
        for side in (-1,1):
            sidewall(x,y,side,half,blue)
            # Close the two ends apart from the matching entrance/exit opening.
            if j==last and side==1:
                box(x+1260,y,340,120,2*half,680,stone,'Wall',True)
                continue
            center,width=(0,900) if j==0 and side==-1 else (shift/2,660)
            for a,b in [(y-half,center-width/2),(center+width/2,y+half)]:
                box(x+side*1260,(a+b)/2,330,120,b-a,660,stone,'Wall',True)
                span=b-a
                wall=x+side*1192
                for z in (38,556):
                    box(wall,(a+b)/2,z,38,span,46,seal if blue else wood,'Trim')
                if blue:
                    tower(wall,(a+b)/2)
                    for k in (-1,1):
                        crystal(wall-side*48,(a+b)/2+span*.29*k,315,43,158,tint)
                else:
                    for k in range(3):
                        rock(wall,(a+b)/2+(k-1)*span*.29,71,208,span*.39,140+k*63,copper)
                    for k in (-1,1):
                        post=(a+b)/2+span*.32*k
                        box(wall,post,315,70,57,630,wood,'Shoring')
                        box(wall-side*48,post,223,26,30,72,tint,'Lantern')
        if blue:
            lamp(x,y,480,True,15500,1100)
            # Sunken courtyard with twin inlaid rings and an eight-point compass.
            mesh('Cylinder',(x,y,1),(1580,1580,2),'M_WellCourt','Dais')
            for rad in [624,768]:
                for deg in range(0,360,10):
                    t=math.radians(deg)
                    mesh('Cube',(x+rad*math.cos(t),y+rad*math.sin(t),2.9),
                         (9,rad*.161,1),tint,'Compass',deg)
            for deg in range(0,360,45):
                t=math.radians(deg)
                mesh('Cube',(x+686*math.cos(t),y+686*math.sin(t),3.1),(58,58,1),tint,'Compass',deg+45)
            for s in [-1,1]:
                for dx in (-715,715):
                    crystal(x+dx,y+s*(half-112),362,96,485,tint)
        else:
            for s in (-1,1):
                box(x,y+112*s,2,2400,9,3,seal,'Rail')
            for k in range(-1100,1200,135):
                box(x+k,y,1,32,312,1.9,wood,'Sleeper')
            for dx in (-950,-120,890):
                rock(x+dx,y,1140,1650,3660,680,'M_LichenBoulder')
    gate(x+890,y,u.DungeonRoute.FINISH,blue)
    for s in (-1,1):
        if blue: tower(x+1070,y+s*560)
        else: rock(x+1200,y+s*660,570,630,780,1710,'M_LichenBoulder')
        if small:
            # Crystal seams in the adit, and a ring of burial markers in the vault.
            for dx in (-960,-520,0,490,970):
                if blue:
                    mesh('/Game/ElderboomVillage/Meshes/SM_Old_Gravestone_wjuvdfeqx_lod3_Var1',
                         (x+dx,y+s*(half-110),0),(200,200,200),None,'Memorial',180 if s<0 else 0)
                else:
                    for k in range(3):
                        crystal(x+dx+65*k,y+s*(half-170),240,75,360+72*k,tint)
            if not blue:
                for dx in range(-900,1000,300):
                    mesh('/Game/ElderboomVillage/Meshes/SM_Wooden_Barrel_uc2ichvqx_lod3',
                         (x+dx,y+s*(half-235),0),(220,220,220),None,'Supply')
    place(u.PlayerStart,(-382,0,112),'Player')
    for safe,xc,ex in [(True,-360,624),(False,4870,4605)]:
        a=place(region,(xc,0,0),'Zone')
        a.set_editor_property('region_name','안전한 입구' if safe else (('달그늘 묘실' if blue else '숯불 갱도') if small else ('별빛 성소' if blue else '잿불 광산')))
        a.set_editor_property('safe_zone',safe)
        a.set_editor_property('min_level',(10 if blue else 7)-int(small))
        a.set_editor_property('max_level',(12 if blue else 9)-2*int(small))
        a.get_component_by_class(u.BoxComponent).set_box_extent(u.Vector(ex,1900,1800))
    # Register the walkable floors with the world navigation system.
    nav=place(u.NavMeshBoundsVolume,(4100,0,300),'Navigation')
    nav.set_actor_scale3d(u.Vector(54,22,9))
    sun=place(u.DirectionalLight,(0,0,2600),'Lighting')
    sun.set_actor_rotation(u.Rotator(pitch=-56,yaw=-24),False)
    sun.light_component.set_mobility(u.ComponentMobility.MOVABLE)
    sun.light_component.set_intensity(2.5 if blue else 1.4)
    sun.light_component.set_light_color(u.LinearColor(.47,.69,1) if blue else u.LinearColor(1,.61,.38))
    place(u.SkyAtmosphere,(0,0,0),'Sky')
    sky=place(u.SkyLight,(0,0,2200),'Sky')
    sky.light_component.set_mobility(u.ComponentMobility.MOVABLE)
    sky.light_component.set_editor_property('real_time_capture',True)
    sky.light_component.set_intensity(.86 if blue else .6)
    lamp(-260,0,440,blue,15500,1100)
    lamp(x+690,y,430,blue,13000,900)
    volume=place(u.PostProcessVolume,(0,0,0),'Exposure')
    volume.set_editor_property('unbound',True)
    settings=volume.get_editor_property('settings')
    for name,value in [('auto_exposure_bias',-.64 if blue else -.9),('bloom_intensity',.24),('motion_blur_amount',.14)]:
        settings.set_editor_property('override_'+name,True)
        settings.set_editor_property(name,value)
    volume.set_editor_property('settings',settings)
    world=editor.get_editor_world()
    world.get_world_settings().set_editor_property('default_game_mode',mode)
    world.get_world_settings().set_editor_property('kill_z',-10000)
    levels.set_level_viewport_camera_info(u.Vector(-640,0,365),u.Rotator(pitch=-8),'')

if __name__ == "__main__":
    for index,name in enumerate(maps):
        blue=bool(index)
        tint=ice if blue else fire
        assert u.EditorLoadingAndSavingUtils.new_blank_map(False)
        layout(blue)
        dress(blue)
        world=editor.get_editor_world()
        assert u.EditorLoadingAndSavingUtils.save_map(world,'/Game/Maps/'+name)
        # Reload once so UE creates a persistent navigation actor for the moving doors.
        assert levels.load_level('/Game/Maps/'+name)
        navs=[a for a in actors.get_all_level_actors() if isinstance(a,u.RecastNavMesh)]
        assert navs, 'Missing navigation for '+name
        for a in navs:
            a.set_editor_property('runtime_generation',u.RuntimeGenerationType.DYNAMIC)
        assert levels.save_current_level()
        u.log('DEPTHS_MAP '+name)

    assert levels.load_level('/Game/Maps/RPG_Adventure')
    prefix='DepthsLobby_'
    def signature():
        return {a.get_path_name():str(a.get_actor_transform()) for a in actors.get_all_level_actors()
                if not a.get_actor_label().startswith(prefix)}
    before=signature()
    for a in actors.get_all_level_actors():
        if a.get_actor_label().startswith(prefix):
            actors.destroy_actor(a)
    gate(1270,-452,routes[0],False)
    gate(1270,452,routes[1],True)
    assert signature()==before
    assert sum(a.get_class()==portal for a in actors.get_all_level_actors())==2
    assert levels.save_current_level()
    u.log('DEPTHS_READY '+str(len(before)))
