"""UE 5.8 PythonScript. Build two regional fields and two short dungeons."""
import math
import random
import runpy
import shutil
from pathlib import Path
from datetime import datetime
import unreal as u

shared = runpy.run_path(str(Path(u.Paths.project_dir()) / "Scripts/CreateDungeons.py"))
actors, levels, editor = (shared[k] for k in ("actors", "levels", "editor"))
asset, place, mesh, box, gate, rock, crystal, lamp = (shared[k] for k in
    ("asset", "place", "mesh", "box", "gate", "rock", "crystal", "lamp"))
R = u.DungeonRoute
world_class = u.load_class(None, "/Script/UnrealTPS.RPGWorldGameMode")
npc = u.load_class(None, "/Script/UnrealTPS.RPGTownNPC")
spawn = u.load_class(None, "/Script/UnrealTPS.RPGFieldSpawn")
ranged = u.load_class(None, "/Script/UnrealTPS.RangedEnemyCharacter")
maps = ["RPG_EmberCanyon", "RPG_StarGrove", "RPG_CinderPit", "RPG_MoonVault"]
root = Path(u.Paths.project_content_dir()) / "Maps"
backup = Path(u.Paths.project_saved_dir()) / "Backups" / datetime.now().strftime("Frontiers_%Y%m%d_%H%M%S_%f")
backup.mkdir(parents=True)
for name in maps + ["RPG_Adventure"]:
    path = root / (name + ".umap")
    if path.exists():
        shutil.copy2(path, backup)
u.log("DRESS backup " + str(backup))
assert levels.load_level("/Game/Maps/RPG_Adventure")
# Copy the existing village architecture by value. Do not hold editor actors across level loads.
houses = []
for number, x, y in [(4,850,-1700), (2,850,1750)]:
    parts = []
    for a in actors.get_all_level_actors():
        if not a.get_actor_label().startswith("EV_Design_House%d_" % number):
            continue
        c = a.static_mesh_component
        p = a.get_actor_location()
        parts.append((c.static_mesh.get_path_name(),(p.x-x,p.y-y,p.z),a.get_actor_scale3d().to_tuple(),
                      a.get_actor_rotation(),[c.get_material(i).get_path_name() if c.get_material(i) else None
                                              for i in range(c.get_num_materials())]))
    assert parts
    houses.append(parts)

eld = "/Game/ElderboomVillage/Meshes/"
ev = "/Game/RPG/World/Elderboom/M_EV_"
rng = random.Random(7234)


def solid(x,y,w,d,h):
    a = box(x,y,h/2,w,d,h,None,"Collision",True)
    a.static_mesh_component.set_visibility(False)
    a.static_mesh_component.set_hidden_in_game(True)
    a.static_mesh_component.set_cast_shadow(False)


def cottage(index,x,y):
    for path,(dx,dy,z),scale,rotation,mats in houses[index]:
        a = mesh(path,(x+dx,y+dy,z),tuple(100*s for s in scale),None,"Cottages")
        a.set_actor_rotation(rotation,False)
        for i,m in enumerate(mats):
            if m:
                a.static_mesh_component.set_material(i,asset(m))
    box(x,y,3,1240,620,9,"M_RuinedMasonry","Foundation")
    solid(x,y,1190,550,320)


def zone(name,x,ex,ey,blue,safe):
    a=place(shared["region"],(x,0,0),"District")
    a.set_editor_property("region_name",name)
    a.set_editor_property("region_color", u.LinearColor(.42,.87,1) if blue else u.LinearColor(1,.64,.25))
    a.set_editor_property("safe_zone",safe)
    a.set_editor_property("min_level",8 if blue else 5)
    a.set_editor_property("max_level",10 if blue else 7)
    a.get_component_by_class(u.BoxComponent).set_box_extent(u.Vector(ex,ey,2000))


def tree(x,y,scale):
    mesh(eld+"SM_BlackAlder_Forest_01",(x,y,-28),(scale,scale,scale),None,"Trees",rng.uniform(0,360))


def verges(blue):
    # Match the bend in M_HearthvaleGround. Keep the fork and village entrances clear.
    groups=[[] for i in range(5)]
    for x0 in range(-1700,10100,88 if blue else 118):
        for y0 in range(-3250,3250,81 if blue else 120):
            x,y=x0+rng.uniform(-31,31),y0+rng.uniform(-31,31)
            bend=500*max(0,min(1,(x-2000)/2500,(8500-x)/1700))
            if abs(y-bend)<182 or (abs(x-4700)<210 and (y-bend)*(1 if blue else -1)>0):
                continue
            if x<1550 and (abs(y)<420 or abs(y)>765 or x*x+y*y<825**2):
                continue
            if rng.random() < (.14 if blue else .28):
                continue
            scale=rng.uniform(.79,1.66 if blue else 1.31)
            kind=rng.randint(3,4) if rng.random() < (.08 if blue else .013) else rng.randrange(3)
            groups[kind].append(u.Transform(location=u.Vector(x,y,-.3),rotation=u.Rotator(yaw=rng.uniform(0,360)),
                                            scale=u.Vector(scale,scale,scale)))
    nature="/Game/RPG/World/Nature/"
    for i,kind in enumerate(["Grass1","Grass2","Grass3","FlowerTall","FlowerLow"]):
        ft=asset(nature+"FT_Nature_"+kind)
        u.InstancedFoliageActor.add_instances(editor.get_editor_world(),ft,groups[i])
    for a in actors.get_all_level_actors():
        if isinstance(a,u.InstancedFoliageActor):
            for c in a.get_components_by_class(u.HierarchicalInstancedStaticMeshComponent):
                c.set_collision_profile_name("NoCollision")
                c.set_editor_property("can_ever_affect_navigation",False)
                c.set_cast_shadow(False)
                if c.static_mesh and "Grass_Clumps" in c.static_mesh.get_name():
                    c.set_forced_lod_model(1)
                    c.set_material(0,asset(nature+"MI_Verge"))


def field(blue):
    sign=1 if blue else -1
    glow=shared["ice" if blue else "fire"]
    stone="M_LichenBoulder" if blue else "M_CopperOre"
    box(4250,0,-52,12300,7000,104,"M_HearthvaleGround","Terrain",True)
    # Sunken pavers form a spur from the bend to the small dungeon.
    for j,y in enumerate(range(475,sign*2780,sign*99)):
        for side in (-1,1):
            mesh("Cube",(4700+side*78+rng.uniform(-4,4),y,0),(149,96,rng.uniform(3,6)),
                 "M_AbbeyPaving" if blue else "M_OakCrossing","Trail",rng.uniform(-1.2,1.2))
    verges(blue)
    if blue:
        mesh(eld+"SM_Old_Stone_Well_ufhoagrfa_lod0_Var1",(120,550,3),(108,108,108),None,"Spring")
        mesh(eld+"SM_Japanese_Wooden_Well_Roof_ui2jbif_lod0",(120,550,4),(110,110,110),None,"Spring")
        solid(120,550,212,211,173)
    else:
        mesh(eld+"SM_Chopped_Wood_Pile_rlCaz_lod3_Var1",(160,553,0),(120,120,120),None,"Timber")
        mesh(eld+"SM_Blacksmith_Anvil_uckmegpfa_lod3",(411,524,3),(148,148,148),None,"Timber",75)
        solid(160,553,228,241,126)
    mesh("Cylinder",(0,0,2),(1640,1640,2),ev+"Plaza","Square")
    zone("별내림 숲" if blue else "불씨 협곡",4250,6200,3600,blue,False)
    zone("달샘 마을" if blue else "화롯골",-150,1750,1750,blue,True)
    for side in (-1,1):
        cottage(0 if side<0 else 1,-740,side*1100)
        cottage(0 if side<0 else 1,735,side*1100)
        for x in (-1260,1250):
            tree(x,side*645,82)
        solid(4250,side*3520,12400,60,2600)
        solid(4250+side*6170,0,60,7120,2600)
        for x in range(-1950,11000,645):
            h=rng.randint(790,1700) if blue else rng.randint(1400,2990)
            rock(x,side*3840,h*.32,1120,1250,h,stone)
            if blue or x<1300:
                tree(x+145,side*rng.randint(3170,3740),rng.randint(110,169))
            if blue:
                tree(x+390,side*rng.randint(2820,3400),rng.randint(79,150))
        for y in range(-3100,3400,640):
            h=rng.randint(1330,3180)
            rock(4250+side*rng.randint(6390,7020),y,h*.21,1640,1460,h,"M_LichenBoulder")
            if blue:
                tree(4250+side*6190,y,rng.randint(143,220))
        for x in (1930,3380,5770,7570,8870):
            y=side*rng.randint(1680,2220)
            if blue:
                tree(x+75,side*rng.randint(1120,1520),rng.randint(98,155))
            else:
                rock(x-112,y+side*590,356,1170,1140,rng.randint(1010,2060),"M_LichenBoulder")
            rock(x,y,115,650,640,rng.randint(460,890),stone)
            solid(x,y,380,340,235)
            if blue:
                for dx in (-240,200,340):
                    tree(x+dx,y+side*rng.randint(30,500),rng.randint(65,129))
            else:
                for k in range(3):
                    crystal(x+k*61,y-side*240,245,91,rng.randint(275,465),glow)
        for x in (1760,4540,9170):
            y=side*(500 if x!=4540 else 750)
            if x==4540 and side==sign:
                continue
            box(x,y,140,77,77,280,"M_RuinedMasonry" if blue else "M_OakCrossing","Beacon")
            box(x,y,270,95,95,19,glow,"Beacon")
            crystal(x,y,383,67,162,glow)
            lamp(x,y,348,blue,8500,680)
        for j in range(42):
            x=rng.randint(1620,9500)
            if abs(x-4700)<470:
                continue
            y=side*rng.randint(340,3060)
            if blue or j%3:
                mesh(eld+"SM_Grass_Clumps_rbojr_Var1_lod1",(x,y,-3),(180,180,149),None,"Grass",rng.randint(0,359))
            else:
                rock(x,y,8,184,143,96,stone)
        for j in range(2):
            mesh(eld+"SM_Wooden_Barrel_uc2ichvqx_lod3",(715+90*j,side*670,0),(156,156,156),None,"Supplies")
    # Three gates, with the west gate always returning to the central village.
    gate(-1400,0,R.HOME,blue)
    gate(9470,0,R.SANCTUM if blue else R.MINE,blue)
    gate(4700,sign*2670,R.VAULT if blue else R.PIT,blue)
    for side in (-1,1):
        rock(9720,side*623,434,715,840,1360,stone)
        crystal(9430,side*338,279,109,512,glow)
        crystal(4700+side*285,sign*2670,178,78,343,glow)
    # Small landmarks guide the player to the fork and distinguish the two trails.
    for x in (3000,4140,5720,7440):
        for side in (-1,1):
            y=400+side*rng.randint(720,1030)
            if blue:
                tree(x,y,83)
                if side>0:
                    mesh(eld+"SM_Mossy_Stone_Wall_ukhgdfyga_lod3_Var1",(x,y-140,-9),(141,109,104),None,"Remnants",17)
            else:
                rock(x,y,110,411,389,rng.randint(260,512),"M_LichenBoulder")
                if side<0:
                    crystal(x+103,y+135,153,55,274,glow)
    place(u.PlayerStart,(-470,0,115),"Arrival")
    vendor=place(npc,(320,-409,88),"Apothecary",124)
    vendor.set_editor_property("service",u.RPGTownRole.APOTHECARY)
    base="/Game/ParagonAurora/Characters/Heroes/Aurora/"
    vendor.set_editor_property("idle_clip",asset(base+"Animations/Idle"))
    vendor.get_component_by_class(u.SkeletalMeshComponent).set_skeletal_mesh_asset(asset(base+"Skins/SpringCeremony/Meshes/Aurora_SpringCeremony"))
    skin=asset("/Game/ParagonMinions/Characters/Minions/"+("Dusk_Minions/Meshes/Minion_Lane_Melee_Dusk" if blue else "Down_Minions/Meshes/Minion_Lane_Melee_Core_Dawn"))
    for i,(x,y,rank) in enumerate([(2510,530,0),(3270,-730,0),(4300,960,1),(5100,-980,1),
                                    (6200,470,1),(7010,-810,2),(8140,730,2),(8400,-920,2)]):
        a=place(spawn,(x,sign*y,111),"Wildlife",180)
        a.set_editor_property("enemy_level",(8 if blue else 5)+rank)
        a.set_editor_property("leash_radius",1370)
        if i in (2,5):
            a.set_editor_property("enemy_class",ranged)
        else:
            a.set_editor_property("local_skin",skin)
    nav=place(u.NavMeshBoundsVolume,(4250,0,290),"Navigation")
    nav.set_actor_scale3d(u.Vector(64,37,10))
    sun=place(u.DirectionalLight,(0,0,2830),"Sun")
    sun.set_actor_rotation(u.Rotator(pitch=-39 if blue else -27,yaw=22),False)
    sun.light_component.set_mobility(u.ComponentMobility.MOVABLE)
    sun.light_component.set_intensity(3.7 if blue else 3.35)
    volume=place(u.PostProcessVolume,(0,0,0),"Exposure")
    volume.set_editor_property("unbound",True)
    settings=volume.get_editor_property("settings")
    for key,value in [("auto_exposure_bias",-.45 if blue else -.87),("bloom_intensity",.2),("motion_blur_amount",.1)]:
        settings.set_editor_property("override_"+key,True)
        settings.set_editor_property(key,value)
    volume.set_editor_property("settings",settings)
    sun.light_component.set_light_color(u.LinearColor(.56,.78,1) if blue else u.LinearColor(1,.68,.36))
    place(u.SkyAtmosphere,(0,0,0),"Sky")
    sky=place(u.SkyLight,(0,0,2230),"Sky")
    sky.light_component.set_mobility(u.ComponentMobility.MOVABLE)
    sky.light_component.set_editor_property("real_time_capture",True)
    sky.light_component.set_intensity(.94)
    editor.get_editor_world().get_world_settings().set_editor_property("default_game_mode",world_class)
    levels.set_level_viewport_camera_info(u.Vector(-1210,0,650),u.Rotator(pitch=-22),"")


for i,name in enumerate(maps):
    path="/Game/Maps/"+name
    assert u.EditorLoadingAndSavingUtils.new_blank_map(False)
    if i<2:
        field(bool(i))
    else:
        shared["layout"](i==3,True)
    assert u.EditorLoadingAndSavingUtils.save_map(editor.get_editor_world(),path)
    assert levels.load_level(path)
    members=actors.get_all_level_actors()
    assert sum(a.get_class()==npc for a in members)==(1 if i<2 else 0)
    assert sum(a.get_class()==spawn for a in members)==(8 if i<2 else 0)
    assert sum(a.get_class()==shared["portal"] for a in members)==(3 if i<2 else 2)
    navs=[a for a in members if isinstance(a,u.RecastNavMesh)]
    assert navs
    for a in navs:
        a.set_editor_property("runtime_generation",u.RuntimeGenerationType.DYNAMIC)
    assert levels.save_current_level()
    u.log("DRESS verified "+name+" "+str(len(members)))

# Reroute the two existing entrances only after all destinations exist.
assert levels.load_level("/Game/Maps/RPG_Adventure")
gates=[a for a in actors.get_all_level_actors() if a.get_class()==shared["portal"]]
assert len(gates)==2
assert {a.get_actor_location().y<0 for a in gates}=={True,False}
for a in gates:
    a.set_editor_property("route",R.CANYON if a.get_actor_location().y<0 else R.GROVE)
assert levels.save_current_level()
u.log("DRESS connected both paths")
