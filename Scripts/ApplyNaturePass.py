"""Dress the two shipped UE 5.8 maps with the project's installed nature assets.

Run BuildNatureMaterials.py first. Use -run=pythonscript with PythonScriptPlugin
and EditorScriptingUtilities. Back up both source maps before the first edit.
Only NaturePass_ actors and FT_Nature_ instances belong to this generator.
"""
import collections
import datetime
import json
import math
import os
import random
import shutil
import unreal as u

ROOT = '/Game/RPG/World/Nature'
EV = '/Game/ElderboomVillage/Meshes/'
ROCK = '/Game/ModularSciFiStation/Environment/Rocks/SM_rock_0'
PREFIX = 'NaturePass_'
MAPS = ['RPG_Adventure', 'RPG_BossRuins']
sub = u.get_editor_subsystem(u.EditorActorSubsystem)
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
editor = u.get_editor_subsystem(u.UnrealEditorSubsystem)
assets = u.EditorAssetLibrary
saved = u.Paths.project_saved_dir()
backup = os.path.join(saved, 'Backups', 'Nature_' + datetime.datetime.now().strftime('%Y%m%d_%H%M%S'))
os.makedirs(backup)
for name in MAPS:
    shutil.copy2(os.path.join(u.Paths.project_content_dir(), 'Maps', name+'.umap'), backup)
cache = {}
report = {'backup': backup}


def asset(path):
    if path not in cache:
        cache[path] = u.load_asset(path)
        if not cache[path]:
            raise RuntimeError('Missing asset ' + path)
    return cache[path]


def material(name):
    return asset(ROOT+'/M_'+name)


def paint(a, name):
    c = a.static_mesh_component
    c.modify()
    c.set_material(0, material(name))
    edits[name] += 1


def conceal(a):
    # Preserve every original blocking shape and navmesh contributor.
    c = a.static_mesh_component
    c.modify()
    c.set_visibility(False)
    c.set_cast_shadow(False)
    edits['proxy'] += 1


def spawn(path, xyz, scale, group, yaw=0, pitch=0, roll=0, surface=None, shadows=True):
    rot = u.Rotator(yaw=yaw, pitch=pitch, roll=roll)
    obj = sub.spawn_actor_from_class(u.StaticMeshActor, u.Vector(*xyz), rot)
    counts[group] += 1
    obj.set_actor_label(PREFIX+group+'_%03d' % counts[group])
    obj.set_folder_path('Nature/'+group)
    c = obj.static_mesh_component
    c.set_static_mesh(asset(path))
    c.set_mobility(u.ComponentMobility.STATIC)
    c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    c.set_editor_property('can_ever_affect_navigation', False)
    c.set_cast_shadow(shadows)
    obj.set_actor_enable_collision(False)
    obj.set_actor_scale3d(u.Vector(*scale))
    if surface:
        c.set_material(0, material(surface))
    return obj


def boulder(x, y, z, w, d, h, group, yaw=None, tilt=9, kind=None):
    path = ROCK + str(kind or rng.randint(1,4))
    box = asset(path).get_bounding_box()
    dims = (box.max-box.min).to_tuple()
    scales = tuple(v/s for v,s in zip((w,d,h),dims))
    spawn(path, (x,y,z), scales, group, rng.uniform(-180,180) if yaw is None else yaw,
          rng.uniform(-tilt,tilt), rng.uniform(-tilt,tilt), 'LichenBoulder', h>22)


def alder(x, y, z, height):
    variant = rng.choice(['Field_04','Forest_01','Field_02','Forest_05_PP'])
    path = EV+'SM_BlackAlder_'+variant
    scale = height / asset(path).get_bounding_box().max.z
    spawn(path,(x,y,z-12),(scale,scale,scale),'Canopy',rng.uniform(0,360),rng.uniform(-4,4))


def patch(x,y,scale,kind=None,z=0):
    idx = rng.randrange(3) if kind is None else kind
    groups[idx].append(u.Transform(location=u.Vector(x,y,z-.4),
                                  rotation=u.Rotator(yaw=rng.uniform(0,360)),
                                  scale=u.Vector(scale,scale,scale)))


def flowers(x,y,n):
    for _ in range(n):
        dx,dy = rng.gauss(0,35),rng.gauss(0,35)
        patch(x+dx,y+dy,rng.uniform(.52,1.01),rng.choice([3,4,4]))


def foliage(world):
    result = {}
    for i,kind in enumerate(['Grass1','Grass2','Grass3','FlowerTall','FlowerLow']):
        dest = ROOT+'/FT_Nature_'+kind
        if not assets.does_asset_exist(dest):
            ft = assets.duplicate_asset('/Game/RPG/World/Elderboom/FT_EV_Design_'+kind,dest)
            ft.set_editor_property('cast_shadow',False)
            ft.set_editor_property('cull_distance',u.Int32Interval(min=3800,max=6400))
            assert assets.save_loaded_asset(ft,only_if_is_dirty=False)
        ft = asset(dest)
        u.InstancedFoliageActor.remove_all_instances(world,ft)
        if groups[i]:
            u.InstancedFoliageActor.add_instances(world,ft,groups[i])
        result[kind] = len(groups[i])
    for a in sub.get_all_level_actors():
        if isinstance(a,u.InstancedFoliageActor):
            for c in a.get_components_by_class(u.HierarchicalInstancedStaticMeshComponent):
                if c.static_mesh and c.static_mesh.get_name().startswith(('SM_Grass_Clumps','SM_02_04','SM_05_05')):
                    c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
                    c.set_editor_property('can_ever_affect_navigation',False)
                    c.set_cast_shadow(False)
                    if 'Grass_Clumps' in c.static_mesh.get_name():
                        c.set_forced_lod_model(1)
                        c.set_material(0,asset(ROOT+'/MI_Verge'))
    return result


def haze(a, boss=False):
    fog = a.get_component_by_class(u.ExponentialHeightFogComponent)
    fog.modify()
    fog.set_editor_property('fog_density',.007 if boss else .013)
    fog.set_editor_property('fog_height_falloff',.23)
    fog.set_editor_property('start_distance',1250.)
    fog.set_editor_property('fog_inscattering_luminance',u.LinearColor(.21,.29,.34,1))


def smooth(t):
    t = max(0,min(1,t))
    return t*t*(3-2*t)


def road(x):
    if x>9900:
        return 58*math.sin((x-9900)*.0022)*smooth((x-9900)/700)*(1-smooth((x-11500)/1000))
    return (500*smooth((x-2000)/2500)*(1-smooth((x-6800)/1700))
            +(46*math.sin(x*.0025)+21*math.sin(x*.0056))*smooth((x-1700)/1600)*(1-smooth((x-7400)/1050)))


def verge(actors):
    protected = [(a.get_actor_location().x,a.get_actor_location().y)
                 for a in actors if a.get_actor_label().startswith(('Quest_Herb','Field_Spawn','Equipment_Ore','Guardian_Entrance'))]
    # Leave the old town gardens and graveyard foliage untouched; fill the bare meadow and gaps.
    for x0 in range(2200,16950,78):
        if 8370<x0<10040:
            continue
        for y0 in range(-4200,4200,78):
            x,y = x0+rng.uniform(-36,36),y0+rng.uniform(-36,36)
            dist = abs(y-road(x))
            if dist<190 or (x>9900 and 10500<x<16400 and -2150<y<3900):
                continue
            if any((x-a)**2+(y-b)**2<138**2 for a,b in protected):
                continue
            density = .73+.21*math.sin(x*.005+y*.002)+.17*math.cos(y*.009-x*.003)
            if rng.random()>density:
                continue
            height = rng.uniform(.78,1.65)*min(1,dist/360)
            patch(x,y,height)
            if rng.random()<.026 and x<8200 and dist>365:
                flowers(x,y,rng.randint(4,9))
    for side in (-1,1):
        for x in range(-1610,16600,44):
            if 8240<x<10130 or (12300<x<15500) or abs(x)<842 or min(abs(x+1250),abs(x-850))<169:
                continue
            y = road(x)+side*rng.uniform(167,276)
            if any((x-a)**2+(y-b)**2<133**2 for a,b in protected):
                continue
            if rng.random()<.8:
                patch(x,y,rng.uniform(.45,1.1),z=0)
            if rng.random()<.12:
                w = rng.uniform(18,51)
                boulder(x,y,4,w,w*.78,w*.33,'PathStones',tilt=4,kind=1)
    for a in actors:
        if a.get_actor_label().startswith('EV_Foliage_Tree'):
            p = a.get_actor_location()
            if p.x<2200 or abs(p.y)>4050:
                continue
            for _ in range(14):
                patch(p.x+rng.gauss(0,81),p.y+rng.gauss(0,81),rng.uniform(1,1.95))


def banks():
    for side,x0 in [(-1,8500),(1,9900)]:
        for s in (-1,1):
            for t in range(465,4980,163):
                y = s*(t+rng.uniform(-25,25))
                x = x0-side*rng.uniform(0,63)
                boulder(x,y,8,rng.uniform(225,335),rng.uniform(165,268),rng.uniform(245,355),
                        'Shore',90+rng.uniform(-20,20))
                if rng.random()<.72:
                    boulder(x-side*165,y+23,-105,rng.uniform(102,288),rng.uniform(97,180),rng.uniform(79,185),'Shallows')
                for _ in range(9):
                    patch(x0+side*rng.uniform(64,225),y+rng.uniform(-65,65),rng.uniform(1.18,2.2))
            for t in [920,1910,3700]:
                alder(x0+side*rng.uniform(106,185),s*(t+rng.uniform(-120,120)),0,rng.uniform(840,1310))
    # Thick aged planks retain the old deck collision and the open space between the railings.
    for i in range(31):
        x = 8475+i*48
        spawn('/Engine/BasicShapes/Cube',(x,rng.uniform(-4,4),29.3),( .465,rng.uniform(6.1,6.34),.085),
              'BridgePlanks',rng.uniform(-.45,.45),surface='OakCrossing',shadows=False)


def wild_edge():
    # Outer cliffs and canopy break the skyline behind the existing movement blockers.
    for s in (-1,1):
        for x in range(-3350,18200,655):
            river = 8270<x<10130
            y = s*rng.uniform(5120,5600)
            h = rng.uniform(1160,2470)
            boulder(x,y,h*.23, rng.uniform(1100,1940),1580,h,'Ridgeline',rng.uniform(-24,24))
            alder(x+rng.uniform(-250,250),y, rng.uniform(425,900),rng.uniform(1270,2280))
            if not river and rng.random()<.64:
                alder(x,s*rng.uniform(4530,4770),445,rng.uniform(820,1600))
        for y in range(-5030,5300,565):
            x = -3490 if s<0 else 17780
            h = rng.uniform(1160,2420)
            boulder(x,y,h*.24,rng.uniform(960,1650),1340,h,'Ridgeline',90+rng.uniform(-18,18))
            alder(x,y,rng.uniform(430,830),rng.uniform(1060,1820))
            boulder(x-s*540,y,149,830,370,rng.uniform(541,880),'Foothills',90+rng.uniform(-9,9))
    for x,y in [(10200,-2050),(10400,-1730),(10810,3100),(12100,-3170),(13850,-2510),
                (14320,-2690),(15210,-2330),(16220,-1540),(16420,1300),(16530,2090),
                (16660,-590),(16610,520),(11380,-2670),(11760,2740)]:
        alder(x,y,0,rng.uniform(1050,1730))


def trail_proxy(tag):
    return tag.startswith(('Travel_Road','EV_Design_GardenApproach','EV_Design_GardenPath',
                           'EV_Ruins_CemeteryApproach','EV_Ruins_CemeteryWalk','EV_Ruins_PortalApproach'))


def flush_paths():
    # The old, raised road strips cast dark vertical seams across the blended trail.
    # Keep their XY footprint and collision profile. Align their top to the continuous ground.
    for a in sub.get_all_level_actors():
        if not isinstance(a,u.StaticMeshActor):
            continue
        tag = a.get_actor_label()
        if trail_proxy(tag) or tag=='EV_Ruins_Forecourt':
            p = a.get_actor_location()
            z = 1.5 if tag=='EV_Ruins_Forecourt' else .05-50*a.get_actor_scale3d().z
            a.set_actor_location(u.Vector(p.x,p.y,z),False,True)


def resources(a):
    # Keep interaction bounds, cooldown and visibility under the original actor.
    for c in a.get_components_by_class(u.StaticMeshComponent):
        key = c.get_name()
        if key=='Ore':
            c.modify()
            c.set_static_mesh(asset(ROCK+'2'))
            c.set_material(0,material('CopperOre'))
            c.set_relative_scale3d(u.Vector(1.22,.86,1.16))
            edits['Ore'] += 1
        elif key.startswith('HerbPart'):
            c.modify()
            i = int(key[-1])
            name = 'SM_02_04' if i==4 else 'SM_05_05'
            c.set_static_mesh(asset(EV+name))
            c.set_material(0,c.static_mesh.get_material(0))
            t = math.pi*i*.5
            r = 0 if i==4 else 17
            c.set_relative_location(u.Vector(r*math.cos(t),r*math.sin(t),-5),False,True)
            c.set_relative_rotation(u.Rotator(yaw=i*77),False,True)
            size = 1.02 if i==4 else .76
            c.set_relative_scale3d(u.Vector(size,size,size))
            edits['Herb'] += 1


def adventure(actors):
    for a in actors:
        tag = a.get_actor_label()
        p = a.get_actor_location()
        if tag.startswith(('Equipment_Ore','Quest_Herb')):
            resources(a)
        if tag=='Forest_Haze':
            haze(a)
        if not isinstance(a,u.StaticMeshActor):
            continue
        if tag.endswith('_Ground'):
            paint(a,'HearthvaleGround')
        elif trail_proxy(tag):
            conceal(a)
        elif tag=='EV_Design_Plaza':
            paint(a,'WellCourt')
        elif tag=='EV_Ruins_Forecourt':
            paint(a,'AbbeyPaving')
        elif tag=='Field_Rock':
            conceal(a)
            scale = a.get_actor_scale3d()
            boulder(p.x,p.y,p.z,scale.x*114,scale.y*118,scale.z*128,'Outcrops',a.get_actor_rotation().yaw)
        elif tag=='Boundary_Hill':
            conceal(a)
            boulder(p.x,p.y,194,1680,1660,rng.uniform(1120,1570),'Foothills',rng.uniform(-23,23))
        elif tag=='River_Bank':
            conceal(a)
        elif tag in ['World_Boundary','River_Bed']:
            paint(a,'LichenBoulder')
        elif tag=='River_Surface':
            paint(a,'Brook')
        elif tag=='Bridge_Plank_Seam':
            conceal(a)
        elif tag.startswith(('Bridge_','Sign_Post','Sign_Board')):
            paint(a,'OakCrossing')
    wild_edge()
    banks()
    verge(actors)
    # Patchy ground cover between the flagstones and the overgrown cemetery.
    for i in range(1450):
        x,y = rng.uniform(10500,16300),rng.uniform(-2140,1340)
        if abs(y-road(x))<255 or (12300<x<15580 and -585<y) or (abs(x-12400)<165 and y>0):
            continue
        if math.sin(x*.008)+math.cos(y*.011) > -.57:
            patch(x,y,rng.uniform(.74,1.54))
    for x0,y0 in [(12560,-545),(15410,-535),(13210,-552),(15520,1050),(12340,710),(15980,-480)]:
        for _ in range(47):
            patch(x0+rng.gauss(0,85),y0+rng.gauss(0,39),rng.uniform(.8,1.42))
        flowers(x0,y0,8)


def arena_light(actors):
    # The darker rim can pull auto-exposure up until the attack telegraph washes out.
    # Limit adaptation locally to the arena without changing the global renderer.
    for a in actors:
        tag = a.get_actor_label()
        if tag=='Ruins_Sun':
            a.light_component.set_intensity(3.6)
        elif tag=='Sky_Fill':
            a.light_component.set_intensity(1.65)
        elif tag.startswith(PREFIX+'Crags_'):
            a.static_mesh_component.set_cast_shadow(False)
    volume = sub.spawn_actor_from_class(u.PostProcessVolume,u.Vector(0,0,0))
    volume.set_actor_label(PREFIX+'ArenaExposure')
    volume.set_editor_property('unbound',True)
    settings = volume.get_editor_property('settings')
    for name,value in [('auto_exposure_bias',-.18),('bloom_intensity',.26)]:
        settings.set_editor_property('override_'+name,True)
        settings.set_editor_property(name,value)
    volume.set_editor_property('settings',settings)


def arena(actors):
    for a in actors:
        tag = a.get_actor_label()
        if not isinstance(a,u.StaticMeshActor):
            continue
        if tag=='Guardian_Seal':
            paint(a,'SealStone')
        elif tag in ('Arena_Floor','Safe_Entrance_Floor'):
            paint(a,'GuardianPaving')
        elif tag.startswith(('Ancient_Pillar','Ancient_Capital','Entrance_','Arena_Boundary')):
            paint(a,'RuinedMasonry')
        elif tag=='Arena_Rune_Ring':
            conceal(a)
    fog = sub.spawn_actor_from_class(u.ExponentialHeightFog,u.Vector(0,0,-260))
    fog.set_actor_label(PREFIX+'Haze')
    haze(fog,True)
    # Keep the arena, rune line and the entrance clear for dodges and the guardian's warning plane.
    for deg in range(-160,161,10):
        t = math.radians(deg)
        x,y = math.cos(t),math.sin(t)
        h = rng.uniform(870,1840)
        boulder(2520*x,2520*y,h*.29,rng.uniform(790,1190),1010,h,'Crags',deg+90)
        if deg%20==0 or rng.random()<.47:
            alder(2460*x,2460*y,rng.uniform(230,495),rng.uniform(950,1920))
        for j in range(3):
            t2 = t+math.radians(j*3-3)
            cx,cy = math.cos(t2),math.sin(t2)
            boulder(1990*cx,1990*cy,36,rng.uniform(119,248),rng.uniform(165,259),rng.uniform(120,386),'Scree',deg+90)
            for _ in range(6):
                angle = t2+rng.uniform(-.03,.03)
                r = rng.uniform(1800,1940)
                patch(r*math.cos(angle),r*math.sin(angle),rng.uniform(.83,1.85))
            patch(1980*cx,1980*cy,rng.uniform(1.55,2.5),z=478)
        if deg%30==0:
            flowers(1870*x,1870*y,6)
    for sign in (-1,1):
        for x in range(-3070,-1850,203):
            boulder(x,sign*441,61,298,242,rng.uniform(221,400),'Scree',0)
            for _ in range(9):
                patch(x+rng.uniform(-75,75),sign*rng.uniform(270,360),rng.uniform(.93,1.77))
            boulder(x,sign*720,250,680,555,rng.uniform(990,1460),'Crags',0)
        alder(-2460,sign*891,338,1440)
    boulder(-3530,0,375,1870,1030,1720,'Crags',90)
    arena_light(sub.get_all_level_actors())


def protected():
    rows = {}
    for a in sub.get_all_level_actors():
        if a.get_actor_label().startswith(PREFIX) or isinstance(a,u.InstancedFoliageActor):
            continue
        row = [a.get_class().get_name(), a.get_actor_location().to_tuple(), a.get_actor_rotation().to_tuple(),
               a.get_actor_scale3d().to_tuple(), a.get_actor_enable_collision()]
        if isinstance(a,u.StaticMeshActor):
            c = a.static_mesh_component
            row += [c.static_mesh.get_path_name() if c.static_mesh else None, str(c.get_collision_enabled()),
                    str(c.get_collision_profile_name())]
        rows[a.get_name()] = row
    return rows


for name in MAPS:
    path = '/Game/Maps/'+name
    assert levels.load_level(path)
    world = editor.get_editor_world()
    rng = random.Random(284 if name==MAPS[0] else 285)
    edits,counts = collections.Counter(),collections.Counter()
    groups = [[] for _ in range(5)]
    old = [a for a in sub.get_all_level_actors() if a.get_actor_label().startswith(PREFIX)]
    if old:
        sub.destroy_actors(old)
        assert not any(a.get_actor_label().startswith(PREFIX) for a in sub.get_all_level_actors())
    if name==MAPS[0]:
        flush_paths()
    before = protected()
    (adventure if name==MAPS[0] else arena)(sub.get_all_level_actors())
    plants = foliage(world)
    if before != protected():
        raise RuntimeError('Gameplay actor, transform, mesh or collision changed in '+name)
    assert u.EditorLoadingAndSavingUtils.save_map(world,path)
    report[name] = dict(protected=len(before),added=counts,changed=edits,foliage=plants)
    print('NATURE_PASS',name,report[name])
with open(os.path.join(saved,'NaturePass.json'),'w') as f:
    json.dump(report,f,indent=2)
