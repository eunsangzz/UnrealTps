"""Render the staged church; check navigation and walk the altered grounds in PIE.

Requires -RPGTestSaveSlot=RPGTest_<unique>. The pawn starts this focused walking
check at the eastern bridge exit; only the initial placement is a teleport.
"""
import json,math,os,re,time,unreal
assert re.search(r'RPGTestSaveSlot=RPGTest_[\w-]+',unreal.SystemLibrary.get_command_line())
unreal.EditorPythonScripting.set_keep_python_script_alive(True)
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert levels.load_level('/Game/Maps/RPG_Adventure_Church_Work')
levels.editor_set_game_view(True)
unreal.EditorLevelLibrary.set_level_viewport_camera_info(unreal.Vector(11100,-2050,3150),unreal.Rotator(pitch=-29,yaw=55))
saved=unreal.Paths.project_saved_dir();start=time.monotonic();since=start
stage=0;index=0;results=[];nav_results=[];frames=[];shot_name=None
route=[(11100,0),(12500,0),(13950,0),(13950,1080),(13950,0),
       (12400,0),(12400,1850),(12400,2420),(12400,3300),(12400,1850),(12400,0),
       (13950,0),(15100,0),(15800,0),(16000,-400),(15100,-400),(13950,0),(12000,0),(10150,0)]
def finish(ok,reason):
    with open(os.path.join(saved,'RuinsChurchWalkReport.json'),'w') as f:json.dump(dict(passed=ok,reason=reason,reached=results,navigation=nav_results,frames=len(frames),mean_tick_ms=sum(frames)/len(frames)*1000 if frames else 0),f,indent=2)
    unreal.log('RUINS_CHURCH_WALK '+str(ok)+' '+reason)
    unreal.unregister_ticker_callback(handle);levels.editor_request_end_play();unreal.SystemLibrary.quit_editor()
def shot(w,name):
    unreal.SystemLibrary.execute_console_command(w,'HighResShot 1440x900 filename="'+os.path.join(saved,'Automation/'+name+'.png')+'"')
def tick(dt):
    global stage,since,index,shot_name
    now=time.monotonic()
    try:
        if now-start>420:finish(False,'Validation timed out');return False
        if stage==0 and now-since>35:
            unreal.AutomationLibrary.take_high_res_screenshot(1600,1000,os.path.join(saved,'Automation/RuinsChurchOverview.png'))
            stage=1;since=now
        elif stage==1 and now-since>5:
            levels.editor_request_begin_play();stage=2;since=now
        elif stage==2 and now-since>12:
            w=unreal.EditorLevelLibrary.get_pie_worlds(False)[0]
            p=unreal.GameplayStatics.get_player_pawn(w,0)
            health=p.get_component_by_class(unreal.load_class(None,'/Script/UnrealTPS.HealthComponent'))
            health.set_invulnerable(True)
            checks=[('Town to church',(2000,0,80),(13950,1050,80)),('Bridge to portal',(10100,0,80),(15800,0,80)),('Cemetery access',(12400,0,80),(12400,3300,80))]
            for i,(x,y) in enumerate([(11000,-1200),(11500,1400),(12800,-1100),(13000,1300),(15200,-1000),(15300,1400)]):
                checks.append(('Ruins spawn '+str(i+1),(x,y,110),(13950,0,80)))
            for name,a,b in checks:
                path=unreal.NavigationSystemV1.find_path_to_location_synchronously(w,unreal.Vector(*a),unreal.Vector(*b),p)
                valid=bool(path and path.is_valid() and not path.is_partial())
                nav_results.append(dict(name=name,passed=valid))
                if not valid:finish(False,'Navigation failed: '+name);return False
            p.set_actor_location(unreal.Vector(10100,0,170),False,True)
            stage=3;since=now
        elif stage==3:
            w=unreal.EditorLevelLibrary.get_pie_worlds(False)[0];p=unreal.GameplayStatics.get_player_pawn(w,0)
            pc=unreal.GameplayStatics.get_player_controller(w,0)
            pos=p.get_actor_location();x,y=route[index];dx=x-pos.x;dy=y-pos.y;dist=math.hypot(dx,dy)
            frames.append(dt)
            if dist<65:
                results.append(dict(target=[x,y],actual=pos.to_tuple()))
                unreal.log('CHURCH_WAYPOINT '+str(index)+' '+str(pos))
                if index in (2,7):
                    pc.set_control_rotation(unreal.Rotator(pitch=2 if index==2 else -10,yaw=90))
                    shot_name='RuinsChurchPlayer' if index==2 else 'RuinsChurchCemetery'
                    stage=4
                index+=1;since=now
                if index==len(route):finish(True,'Walked bridge exit, church forecourt, cemetery, boss portal and return');return False
            elif now-since>25:
                finish(False,'Blocked toward '+str((x,y))+' at '+str(pos));return False
            else:
                p.add_movement_input(unreal.Vector(dx/dist,dy/dist,0),1,True)
                pc.set_control_rotation(unreal.Rotator(pitch=-10,yaw=math.degrees(math.atan2(dy,dx))))
        elif stage==4 and now-since>2:
            shot(unreal.EditorLevelLibrary.get_pie_worlds(False)[0],shot_name);stage=5;since=now
        elif stage==5 and now-since>2:stage=3;since=now
    except Exception as e:finish(False,repr(e));return False
    return True
handle=unreal.register_ticker_callback(tick)
