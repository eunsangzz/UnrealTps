"""Build only the two secret levels with UE PythonScript. Field gates are runtime actors."""
import math
import random
import runpy
import shutil
from datetime import datetime
from pathlib import Path
import unreal as u

d = runpy.run_path(str(Path(u.Paths.project_dir()) / "Scripts/CreateDungeons.py"))
actors, levels, editor = (d[k] for k in ("actors","levels","editor"))
box, mesh, lamp, rock, gate, place, crystal = (d[k] for k in ("box","mesh","lamp","rock","gate","place","crystal"))
mode = u.load_class(None, "/Script/UnrealTPS.RPGWorldGameMode")
names = ["RPG_AshCave","RPG_MirrorCave"]
root = Path(u.Paths.project_content_dir()) / "Maps"
backup = Path(u.Paths.project_saved_dir()) / "Backups" / datetime.now().strftime("Caves_%Y%m%d_%H%M%S_%f")
backup.mkdir(parents=True)
for name in names:
    src = root / (name+".umap")
    if src.exists():
        shutil.copy2(src,backup)
u.log("CAVE backup "+str(backup))


def build(blue):
    rng = random.Random(81 if blue else 47)
    sign = -1 if blue else 1
    glow = d["ice" if blue else "fire"]
    stone = "M_LichenBoulder"
    # The entrance tunnel and three alternating spurs form a walkable S bend.
    def wall(x,y,w,h):
        y *= sign
        box(x,y,430,w,h,900,stone,"Bedrock",True)
        count = max(1,math.ceil(max(w,h)/340))
        for j in range(count):
            t = (j+.5)/count-.5
            px,py = (x+w*t,y) if w>h else (x,y+h*t)
            rock(px,py,rng.uniform(300,470),min(w+145,590),min(h+145,590),rng.uniform(1090,1630),stone)
            if j%2==0:
                rock(px,py,41,min(w+266,694),min(h+266,694),rng.uniform(200,441),stone)

    box(1650,0,-46,5300,3140,92,"M_AbbeyPaving" if blue else "M_GuardianPaving","Ground",True)
    box(1650,0,913,5400,3250,90,stone,"Roof",True)
    wall(-965,0,130,3200)
    wall(4270,0,140,3200)
    for side in (-1,1):
        wall(1700,side*1535,5240,130)
        wall(-200,side*942,1400,1084)
    wall(1250,-460,420,2020)
    wall(2400,460,460,2020)
    wall(3370,-790,310,1360)
    for x in range(-720,4300,530):
        for y in (-1150,-380,390,1160):
            rock(x,y,911,1040,1290,rng.uniform(430,720),stone)
            if rng.random()<.72:
                a=mesh("Cone",(x,y,645),(168,168,rng.randint(231,408)),stone,"Stalactite")
                a.set_actor_rotation(u.Rotator(pitch=180),False)
    # Different landmarks and light rhythms, with no direct line of sight to the cache.
    for x,y,face in [(850,-328,1),(1230,735,1),(1660,-420,-1),(2400,-752,-1),
                     (2860,450,1),(3280,110,1),(3890,1210,-1),(4010,-1210,1)]:
        for j in (-1,0,1):
            height = rng.randint(135,305) if j else rng.randint(317,476)
            crystal(x+54*j,y*sign,height*.46,67 if j else 87,height,glow)
        rock(x,y*sign,23,240,174,126,stone)
        lamp(x,(y+face*105)*sign,228,blue,14500,807)
    for x,y in [(-252,0),(595,240),(1260,1080),(1800,-25),(2300,-1035),(2900,-153),
                (3450,580),(3920,23),(3770,-944)]:
        lamp(x,y*sign,410,blue,19500 if blue else 11600,1060)
    if blue:
        # Collapsed star shrine. Suspended facets repeat above the broken columns.
        for x,y in [(740,1210),(1710,1240),(1870,-1280),(2920,-1220),(2920,1210),(3850,1160)]:
            for z,w,h,m in [(40,186,80,stone),(92,154,18,glow),(270,117,340,"M_RuinedMasonry"),
                            (440,147,32,stone)]:
                mesh("Cylinder",(x,y*sign,z),(w,w,h),m,"Shrine",solid=True)
            crystal(x,y*sign,539,48,114,glow)
        for j in range(120):
            size=rng.uniform(2,8)
            mesh("Sphere",(rng.randint(500,4150),rng.randint(-1350,1350),rng.randint(230,650)),
                 (size,size,size),glow,"Stardust")
        for x,y in [(1260,1050),(2400,-1030),(3370,628)]:
            for deg in range(0,360,24):
                a=math.radians(deg)
                mesh("Cube",(x+221*math.cos(a),y*sign+221*math.sin(a),1),(6,77,2),glow,"Inlay",deg)
    else:
        for x in (-471,240):
            for y in (-308,308):
                box(x,y,272,58,58,544,"M_OakCrossing","Timber",True)
            box(x,0,531,98,760,68,"M_OakCrossing","Timber",True)
        for x,y in [(730,-905),(1840,1090),(2820,-1200),(3830,1030)]:
            for j in (0,1):
                mesh("/Game/ElderboomVillage/Meshes/SM_Wooden_Barrel_uc2ichvqx_lod3",
                     (x+94*j,y,2),(190,190,190),None,"CacheDebris",j*57)
        for x,y in [(1350,1210),(2420,-1200),(3300,1140)]:
            for j in range(17):
                mesh("Cube",(x+j*33-250,y+rng.randint(-25,25),1),(47,8,2),glow,"Seams",rng.uniform(-44,44))
    gate(-719,0,u.DungeonRoute.RETURN,blue)
    place(u.PlayerStart,(-215,0,112),"Arrival")
    area=place(d["region"],(1650,0,0),"Cave")
    area.set_editor_property("region_name","거울별 동굴" if blue else "잿빛 심굴")
    area.set_editor_property("region_color",u.LinearColor(.45,.91,1) if blue else u.LinearColor(1,.64,.25))
    area.set_editor_property("safe_zone",True)
    area.get_component_by_class(u.BoxComponent).set_box_extent(u.Vector(2900,1850,1720))
    nav=place(u.NavMeshBoundsVolume,(1650,0,290),"Navigation")
    nav.set_actor_scale3d(u.Vector(29,19,10))
    volume=place(u.PostProcessVolume,(0,0,0),"Exposure")
    volume.set_editor_property("unbound",True)
    settings=volume.get_editor_property("settings")
    for key,value in [("auto_exposure_bias",-.54),("bloom_intensity",.32),("motion_blur_amount",.12)]:
        settings.set_editor_property("override_"+key,True)
        settings.set_editor_property(key,value)
    volume.set_editor_property("settings",settings)
    editor.get_editor_world().get_world_settings().set_editor_property("default_game_mode",mode)
    levels.set_level_viewport_camera_info(u.Vector(-482,0,264),u.Rotator(pitch=-9),"")


for i,name in enumerate(names):
    path="/Game/Maps/"+name
    assert u.EditorLoadingAndSavingUtils.new_blank_map(False)
    build(bool(i))
    assert u.EditorLoadingAndSavingUtils.save_map(editor.get_editor_world(),path)
    assert levels.load_level(path)
    members=actors.get_all_level_actors()
    assert sum(a.get_class()==d["portal"] for a in members)==1
    navs=[a for a in members if isinstance(a,u.RecastNavMesh)]
    assert navs
    for a in navs:
        a.set_editor_property("runtime_generation",u.RuntimeGenerationType.DYNAMIC)
    assert levels.save_current_level()
    u.log("CAVE verified "+name+" "+str(len(members)))
