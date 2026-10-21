"""Rebuild the authored RPG prototype map. Run through UE 5.8 Python commandlet.
Only /Game/Maps/RPG_Adventure and /Game/RPG/World materials are generated.
"""
import math
import random
import unreal

random.seed(731)
MAP = '/Game/Maps/RPG_Adventure'
ROOT = '/Game/RPG/World'
assets = unreal.AssetToolsHelpers.get_asset_tools()
unreal.EditorAssetLibrary.make_directory(ROOT)

def material(name, color, emissive=False):
    path = ROOT + '/M_' + name
    mat = unreal.load_asset(path)
    if not mat:
        mat = assets.create_asset('M_' + name, ROOT, unreal.Material, unreal.MaterialFactoryNew())
        node = unreal.MaterialEditingLibrary.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -250, 0)
        node.set_editor_property('constant', unreal.LinearColor(*color, 1))
        unreal.MaterialEditingLibrary.connect_material_property(node, '', unreal.MaterialProperty.MP_BASE_COLOR)
        if emissive:
            unreal.MaterialEditingLibrary.connect_material_property(node, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        unreal.MaterialEditingLibrary.recompile_material(mat)
        unreal.EditorAssetLibrary.save_loaded_asset(mat)
    return mat

palette = {
 'Grass':(.19,.31,.085), 'Meadow':(.27,.40,.10), 'Forest':(.09,.19,.10),
 'Road':(.49,.36,.19), 'Stone':(.32,.37,.34), 'DarkStone':(.13,.19,.18),
 'Plaster':(.77,.65,.40), 'Timber':(.17,.075,.033), 'Roof':(.38,.09,.035),
 'Leaf':(.16,.34,.065), 'Pine':(.055,.19,.10), 'Bark':(.19,.115,.055),
 'Water':(.06,.32,.40), 'Sand':(.42,.39,.25), 'Gold':(.72,.47,.08),
 'Window':(1,.63,.17), 'Rune':(.08,.8,.85), 'Flower':(.75,.55,.20),
}
mats = {name: material(name, rgb, name in ('Window','Rune')) for name,rgb in palette.items()}
meshes = {name: unreal.load_asset('/Engine/BasicShapes/' + name) for name in ('Cube','Sphere','Cylinder','Cone','Plane')}
if not unreal.EditorLoadingAndSavingUtils.new_blank_map(False):
    raise RuntimeError('Cannot create adventure map')

def actor(cls, pos, label, rot=(0,0,0)):
    a = unreal.EditorLevelLibrary.spawn_actor_from_class(cls, unreal.Vector(*pos), unreal.Rotator(pitch=rot[0], yaw=rot[1], roll=rot[2]))
    a.set_actor_label(label)
    return a

def mesh(shape, pos, size, mat, label, rot=(0,0,0), collision=True):
    a = actor(unreal.StaticMeshActor, pos, label, rot)
    c = a.static_mesh_component
    c.set_static_mesh(meshes[shape])
    c.set_material(0, mats[mat])
    a.set_actor_scale3d(unreal.Vector(*(v / 100 for v in size)))
    if not collision:
        c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        c.set_editor_property('can_ever_affect_navigation', False)
    return a

def box(pos, size, mat, label, rot=(0,0,0), collision=True):
    return mesh('Cube', pos, size, mat, label, rot, collision)

def path(p1,p2,width=480):
    x,y=p1; xx,yy=p2
    length=math.hypot(xx-x,yy-y)
    box(((x+xx)/2,(y+yy)/2,3), (length+70,width,6), 'Road','Travel_Road', (0,math.degrees(math.atan2(yy-y,xx-x)),0))

# A continuous, walkable floor; river banks leave only the bridge as a crossing.
box((-375,0,-100),(5250,10000,200),'Grass','Town_Ground')
box((5375,0,-100),(6250,10000,200),'Meadow','Meadow_Ground')
box((13575,0,-100),(7350,10000,200),'Forest','Ruins_Ground')
box((9200,0,-210),(1400,10000,120),'Sand','River_Bed')
box((9200,0,-110),(1400,10000,20),'Water','River_Surface',collision=False)
box((9200,0,10),(1500,620,40),'Timber','Bridge_Deck')
for y in (-330,330):
    box((9200,y,130),(1550,22,24),'Timber','Bridge_Railing')
    for x in range(8500,10000,250):
        box((x,y,75),(30,30,150),'Timber','Bridge_Post')
for x in range(8490,9990,80):
    box((x,0,32),(6,600,3),'Bark','Bridge_Plank_Seam',collision=False)
route=[(-1500,0),(2000,0),(4500,500),(6800,500),(8500,0),(9900,0),(12000,0),(15100,0)]
for a,b in zip(route,route[1:]): path(a,b)

# Village plaza and well.
mesh('Cylinder',(0,0,8),(1550,1550,16),'Stone','Village_Plaza')
mesh('Cylinder',(-150,450,55),(260,260,110),'DarkStone','Village_Well')
mesh('Cylinder',(-150,450,113),(210,210,10),'Water','Well_Water',collision=False)
for x in (-300,0): box((x,450,165),(25,25,330),'Timber','Well_Post')
box((-150,450,315),(410,310,30),'Roof','Well_Canopy')

def house(x,y,yaw):
    # All houses face the plaza. Rotate local coordinates as one assembly.
    angle=math.radians(yaw)
    def h(p,s,m,n,rot=(0,0,0)):
        px,py,pz=p
        return box((x+px*math.cos(angle)-py*math.sin(angle),y+px*math.sin(angle)+py*math.cos(angle),pz),s,m,n,(rot[0],rot[1]+yaw,rot[2]))
    h((0,0,200),(650,540,400),'Plaster','Village_House')
    h((0,0,28),(710,600,56),'Stone','House_Foundation')
    for xx in (-310,310):
        for yy in (-255,255): h((xx,yy,210),(25,25,420),'Timber','House_Frame')
    h((0,0,400),(700,575,28),'Timber','Roof_Beam')
    for yy,roll in [(-162,-32),(162,32)]:
        h((0,yy,474),(770,390,38),'Roof','Sloped_Roof',(0,0,roll))
    h((0,-278,127),(125,14,230),'Timber','Front_Door')
    h((0,-335,18),(180,100,36),'Stone','Doorstep')
    for xx in (-205,205):
        h((xx,-277,240),(105,10,105),'Timber','Window_Frame')
        h((xx,-284,240),(78,4,78),'Window','Warm_Window')
        h((xx,-290,240),(6,5,80),'Timber','Window_Mullion')
    h((210,100,525),(70,80,220),'Stone','Chimney')

for p in [(-1100,1100,0),(0,1350,0),(1200,1150,0),(-1000,-1250,180),(500,-1300,180),(1450,-1250,180)]: house(*p)
for y in (-700,700):
    box((2180,y,260),(90,90,520),'Timber','Village_Gate_Post')
    mesh('Cone',(2180,y,550),(170,170,130),'Roof','Gate_Cap')
box((2180,0,500),(110,1500,100),'Timber','Village_Gate')
for y in list(range(-3300,-760,150))+list(range(900,3400,150)):
    box((2150,y,140),(70,110,280),'Timber','Village_Palisade')
    mesh('Cone',(2150,y,305),(90,110,65),'Timber','Palisade_Tip')

# Ruins: collapsed cloister, broken pillars and an icy monument.
mesh('Cylinder',(14000,0,12),(2000,2000,24),'DarkStone','Ruins_Courtyard')
mesh('Cylinder',(14000,0,40),(540,540,80),'Stone','Monument_Base')
mesh('Cone',(14000,0,310),(190,190,470),'Rune','Ancient_Crystal')
for theta in range(0,360,45):
    rad=math.radians(theta)
    x,y=14000+930*math.cos(rad),930*math.sin(rad)
    height=random.choice([240,420,620])
    box((x,y,35),(220,220,70),'Stone','Pillar_Base')
    mesh('Cylinder',(x,y,height/2+70),(110,110,height),'Stone','Ancient_Pillar')
    box((x,y,height+90),(190,190,45),'DarkStone','Pillar_Capital')
for x,y in [(11800,-1500),(13200,1850),(15300,-1500)]:
    for yy in (-320,320):
        box((x,y+yy,240),(170,180,480),'Stone','Ruined_Arch_Pier')
    box((x,y,510),(190,830,120),'Stone','Ruined_Arch_Lintel')
    for j in range(5):
        mesh('Cube',(x+random.randint(-450,450),y+random.randint(-650,650),45),(140,110,90),'DarkStone','Fallen_Masonry',(0,random.randrange(180),12))

def tree(x,y,pine=False,scale=1):
    mesh('Cylinder',(x,y,200*scale),(65*scale,65*scale,400*scale),'Bark','Tree_Trunk')
    if pine:
        for z,w in [(380,430),(550,330),(700,200)]:
            mesh('Cone',(x,y,z*scale),(w*scale,w*scale,390*scale),'Pine','Pine_Canopy',collision=False)
    else:
        for dx,dy,z in [(0,0,570),(-110,20,475),(90,60,485)]:
            mesh('Sphere',(x+dx*scale,y+dy*scale,z*scale),(440*scale,400*scale,390*scale),'Leaf','Leaf_Canopy',collision=False)

for i in range(150):
    x=random.uniform(-2600,16900); y=random.uniform(-4500,4500)
    if 8150<x<10200 or abs(y)<1000 or (x<2400 and abs(y)<2200): continue
    if 11000<x<15800 and abs(y)<2400: continue
    tree(x,y,x>9900,random.uniform(.8,1.35))
for x,y in [(-1900,1900),(-2000,-1700),(1550,2300),(3400,-1800),(4400,2400),(7100,-1700),(11100,2400),(16000,2200)]: tree(x,y,x>9900,1.2)
for i in range(80):
    x=random.uniform(-2600,16900); y=random.choice([-1,1])*random.uniform(2500,4600)
    if 8300<x<10100: continue
    s=random.uniform(140,400)
    mesh('Sphere',(x,y,s*.24),(s*1.5,s,s*.7),'Stone','Field_Rock',(0,random.randrange(180),0))
# Hills and solid perimeter keep the playable space readable and enclosed.
for y in (-4950,4950):
    box((7125,y,230),(20250,160,700),'DarkStone','World_Boundary')
    for x in range(-2800,17300,850):
        if 8300<x<10100: continue
        mesh('Sphere',(x,y,170),(1500,1500,1050),'Grass' if x<9900 else 'Forest','Boundary_Hill')
for x in (-2950,17200): box((x,0,250),(130,10000,800),'DarkStone','World_Boundary')
# River banks cannot be bypassed outside the bridge.
for x in (8500,9900):
    for y in (-2800,2800): box((x,y,65),(80,4900,130),'Stone','River_Bank')

def sign(x,y,title):
    box((x,y,135),(32,32,270),'Timber','Sign_Post')
    box((x,y,240),(32,440,115),'Timber','Sign_Board')
    a=actor(unreal.TextRenderActor,(x-20,y+195,225),'Sign_'+title,(0,180,0))
    c=a.get_component_by_class(unreal.TextRenderComponent)
    c.set_text(title)
    c.set_world_size(35)
    c.set_text_render_color(unreal.Color(240,224,172,255))

sign(1920,-580,'SUNLIT MEADOW  1-3')
sign(8170,-580,'ANCIENT RUINS  4-6')
sign(10070,650,'WINDFOREST VILLAGE')

region_cls=unreal.load_class(None,'/Script/UnrealTPS.RPGRegion')
for name,x,extent,safe,lo,hi,color in [
    ('바람숲 마을',-375,2625,True,1,1,(.55,.85,.63,1)),
    ('햇살 초원',5750,3500,False,1,3,(.86,.82,.40,1)),
    ('고대 숲 폐허',13250,4000,False,4,6,(.40,.80,.88,1))]:
    a=actor(region_cls,(x,0,0),'Region_'+name)
    a.set_editor_property('region_name',name)
    a.set_editor_property('safe_zone',safe)
    a.set_editor_property('min_level',lo); a.set_editor_property('max_level',hi)
    a.set_editor_property('region_color',unreal.LinearColor(*color))
    a.get_component_by_class(unreal.BoxComponent).set_box_extent(unreal.Vector(extent,5000,2000))

spawn_cls=unreal.load_class(None,'/Script/UnrealTPS.RPGFieldSpawn')
spawns=[(3600,-900,1),(4300,1700,1),(5300,-1700,2),(6000,1800,2),(7300,-1300,3),(7400,1800,3),
        (11000,-1200,4),(11500,1400,4),(12800,-1100,5),(13000,1300,5),(15200,-1000,6),(15300,1400,6)]
for i,(x,y,level) in enumerate(spawns):
    a=actor(spawn_cls,(x,y,110),'Field_Spawn_%02d_Lv%d'%(i+1,level))
    a.set_editor_property('enemy_level',level)
    a.set_editor_property('leash_radius',1000)
    if i in (9,11): a.set_editor_property('enemy_class',unreal.load_class(None,'/Script/UnrealTPS.RangedEnemyCharacter'))
actor(unreal.PlayerStart,(-650,-100,120),'Town_PlayerStart',(0,0,0))
nav=actor(unreal.NavMeshBoundsVolume,(7100,0,350),'Adventure_Navigation')
nav.set_actor_scale3d(unreal.Vector(105,52,12))
for a in unreal.EditorLevelLibrary.get_all_level_actors():
    if isinstance(a, unreal.RecastNavMesh):
        a.set_editor_property('runtime_generation', unreal.RuntimeGenerationType.DYNAMIC)
unreal.log('NAV BOUNDS '+str(nav.get_actor_bounds(False)))
sun=actor(unreal.DirectionalLight,(0,0,3000),'Afternoon_Sun',(-42,-35,0))
sun.light_component.set_intensity(6)
actor(unreal.SkyAtmosphere,(0,0,0),'Sky_Atmosphere')
sky=actor(unreal.SkyLight,(0,0,1500),'Sky_Fill')
sky.light_component.set_editor_property('real_time_capture',True)
sky.light_component.set_intensity(1.0)
fog=actor(unreal.ExponentialHeightFog,(0,0,-350),'Forest_Haze')
fog.get_component_by_class(unreal.ExponentialHeightFogComponent).set_editor_property('fog_density',.004)
world=unreal.EditorLevelLibrary.get_editor_world()
settings=world.get_world_settings()
settings.set_editor_property('default_game_mode',unreal.load_class(None,'/Script/UnrealTPS.RPGWorldGameMode'))
settings.set_editor_property('kill_z',-10000)
unreal.EditorLevelLibrary.set_level_viewport_camera_info(unreal.Vector(-1250,-1050,750),unreal.Rotator(pitch=-15,yaw=25,roll=0))
if not unreal.EditorLoadingAndSavingUtils.save_map(world, MAP):
    raise RuntimeError('Cannot save adventure map')
# The navigation system creates its Recast actor when the saved level initializes.
unreal.EditorLevelLibrary.load_level(MAP)
navs = [a for a in unreal.EditorLevelLibrary.get_all_level_actors() if isinstance(a, unreal.RecastNavMesh)]
if not navs:
    raise RuntimeError('No Recast navigation actor after level initialization')
for a in navs:
    a.set_editor_property('runtime_generation', unreal.RuntimeGenerationType.DYNAMIC)
    unreal.log('Dynamic navigation saved: ' + a.get_name())
unreal.EditorLoadingAndSavingUtils.save_current_level()
unreal.EditorAssetLibrary.save_directory(ROOT)
unreal.log('RPG ADVENTURE CREATED: village + two fields + twelve spawns')
