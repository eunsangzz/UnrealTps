"""Rendered walkthrough of the staged garden village; isolated test save required."""
import json
import os
import re
import time
import unreal

if not re.search(r'RPGTestSaveSlot=RPGTest_[\w-]+', unreal.SystemLibrary.get_command_line()):
    raise RuntimeError('An isolated RPGTestSaveSlot is required')
unreal.EditorPythonScripting.set_keep_python_script_alive(True)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert levels.load_level('/Game/Maps/RPG_Adventure_Elderboom_Work')
levels.editor_set_game_view(True)
unreal.EditorLevelLibrary.set_level_viewport_camera_info(
    unreal.Vector(-2600,-3500,2900),unreal.Rotator(pitch=-34,yaw=52))
saved = unreal.Paths.project_saved_dir()
start = time.monotonic()
stage = 0
stage_start = start
route_index = 0
results = []
frames = []
route = [(-450,-150),(-1250,0),(-1250,1020),(-1250,1190),(-1250,0),
         (850,0),(850,1100),(850,1250),(850,0),
         (850,-1010),(850,-1190),(850,0),
         (-1250,0),(-1250,-1100),(-1250,-1230),(-1250,0),
         (-450,-450),(1700,-450),(2650,0),(3400,450),
         (2650,0),(1700,-450),(-450,-450),(-650,-100)]

def finish(ok, reason):
    with open(os.path.join(saved,'VillageDesignWalkReport.json'),'w') as f:
        json.dump(dict(passed=ok,reason=reason,reached=results,frames=len(frames),
                       mean_tick_ms=sum(frames)/len(frames)*1000 if frames else 0),f,indent=2)
    unreal.log('VILLAGE_DESIGN_WALK '+str(ok)+' '+reason)
    unreal.unregister_ticker_callback(handle)
    levels.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()

def shot(world, name):
    unreal.SystemLibrary.execute_console_command(world,'HighResShot 1440x900 filename="'+os.path.join(saved,'Automation/'+name+'.png')+'"')

def tick(dt):
    global stage,stage_start,route_index
    now = time.monotonic()
    try:
        if now-start>480:
            finish(False,'Walkthrough timed out'); return False
        if stage==0 and now-start>45:
            unreal.AutomationLibrary.take_high_res_screenshot(1600,1000,os.path.join(saved,'Automation/VillageDesignOverview.png'))
            stage=1;stage_start=now
        elif stage==1 and now-stage_start>5:
            levels.editor_request_begin_play();stage=2;stage_start=now
        elif stage==2 and now-stage_start>12:
            worlds=unreal.EditorLevelLibrary.get_pie_worlds(False)
            if not worlds:
                if now-stage_start>30: finish(False,'PIE unavailable'); return False
                return True
            w=worlds[0]; p=unreal.GameplayStatics.get_player_pawn(w,0)
            if not p: finish(False,'No player pawn'); return False
            shot(w,'VillageDesignPlayer')
            stage=3;stage_start=now
        elif stage==3 and now-stage_start>3:
            stage=4;stage_start=now
        elif stage==4:
            w=unreal.EditorLevelLibrary.get_pie_worlds(False)[0]
            p=unreal.GameplayStatics.get_player_pawn(w,0)
            if not p: finish(False,'Pawn lost');return False
            pos=p.get_actor_location();x,y=route[route_index]
            dx=x-pos.x;dy=y-pos.y;dist=(dx*dx+dy*dy)**.5
            frames.append(dt)
            if dist<65:
                results.append(dict(target=[x,y],actual=list(pos.to_tuple())))
                unreal.log('VILLAGE_WAYPOINT '+str(route_index)+' '+str(pos))
                if route_index==6: shot(w,'VillageDesignGarden')
                route_index+=1;stage_start=now
                if route_index==len(route):
                    finish(True,'Walked quest approach, all four garden gates, field exit and return');return False
            elif now-stage_start>30:
                finish(False,'Blocked en route to '+str((x,y))+' at '+str(pos));return False
            else:
                p.add_movement_input(unreal.Vector(dx/dist,dy/dist,0),1,True)
                pc=unreal.GameplayStatics.get_player_controller(w,0)
                pc.set_control_rotation(unreal.MathLibrary.find_look_at_rotation(pos,unreal.Vector(x,y,pos.z-70)))
    except Exception as e:
        finish(False,repr(e));return False
    return True

handle=unreal.register_ticker_callback(tick)
