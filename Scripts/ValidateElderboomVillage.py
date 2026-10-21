"""Rendered PIE walking check. Run using -ExecutePythonScript, not a commandlet.

Requires a unique -RPGTestSaveSlot=RPGTest_<name>. Outputs screenshots and
Saved/ElderboomWalkReport.json. Uses movement input, never teleports the pawn.
"""
import unreal, time, os, json, re
if not re.search(r'RPGTestSaveSlot=RPGTest_[\w-]+',unreal.SystemLibrary.get_command_line()):
    raise RuntimeError('An isolated RPGTestSaveSlot is required')
unreal.EditorPythonScripting.set_keep_python_script_alive(True)
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
levels.load_level('/Game/Maps/RPG_Adventure')
levels.editor_set_game_view(True)
unreal.EditorLevelLibrary.set_level_viewport_camera_info(unreal.Vector(-2450,-2900,2100),unreal.Rotator(pitch=-27,yaw=43,roll=0))
start=time.monotonic(); stage=0; stage_start=start; route_index=0; results=[]; frames=[]
route=[(-450,-150),(-450,-450),(1700,-450),(2650,0),(3400,450),(2650,0),(1700,-450),(-450,-450),(-650,-100)]
def finish(ok,reason):
    global handle
    with open(os.path.join(unreal.Paths.project_saved_dir(),'ElderboomWalkReport.json'),'w') as f: json.dump(dict(passed=ok,reason=reason,reached=results,frames=len(frames),mean_tick_ms=(sum(frames)/len(frames)*1000 if frames else 0)),f,indent=2)
    unreal.log('ELDERBOOM_WALK '+str(ok)+' '+reason)
    unreal.unregister_ticker_callback(handle)
    levels.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()
def tick(dt):
    global stage, stage_start, route_index
    now=time.monotonic()
    try:
        if stage==0 and now-start>50:
            unreal.AutomationLibrary.take_high_res_screenshot(1440,900,os.path.join(unreal.Paths.project_saved_dir(),'Automation/ElderboomOverview.png'))
            stage=1; stage_start=now
        elif stage==1 and now-stage_start>5:
            levels.editor_request_begin_play(); stage=2; stage_start=now
        elif stage==2 and now-stage_start>12:
            worlds=unreal.EditorLevelLibrary.get_pie_worlds(False)
            if not worlds:
                if now-stage_start>30: finish(False,'PIE world unavailable')
                return
            w=worlds[0]; p=unreal.GameplayStatics.get_player_pawn(w,0)
            if not p:
                finish(False,'No playable pawn'); return
            unreal.SystemLibrary.execute_console_command(w,'HighResShot 1280x720 filename="'+os.path.join(unreal.Paths.project_saved_dir(),'Automation/ElderboomPlayer.png')+'"')
            stage=3; stage_start=now
        elif stage==3:
            w=unreal.EditorLevelLibrary.get_pie_worlds(False)[0]
            p=unreal.GameplayStatics.get_player_pawn(w,0)
            if not p:
                finish(False,'Pawn lost during walk'); return
            pos=p.get_actor_location(); x,y=route[route_index]; dx=x-pos.x; dy=y-pos.y; dist=(dx*dx+dy*dy)**.5
            frames.append(dt)
            if dist<70:
                results.append(dict(target=[x,y],actual=list(pos.to_tuple())))
                route_index+=1; stage_start=now
                if route_index==len(route): finish(True,'Walked spawn, quest approach, exit, first field and return'); return
            elif now-stage_start>30:
                finish(False,'Blocked en route to '+str((x,y))+' at '+str(pos)); return
            else:
                p.add_movement_input(unreal.Vector(dx/dist,dy/dist,0),1,True)
                pc=unreal.GameplayStatics.get_player_controller(w,0)
                pc.set_control_rotation(unreal.MathLibrary.find_look_at_rotation(pos,unreal.Vector(x,y,pos.z-50)))
    except Exception as e:
        finish(False,repr(e))
def core_tick(dt):
    tick(dt)
    return True
handle=unreal.register_ticker_callback(core_tick)
