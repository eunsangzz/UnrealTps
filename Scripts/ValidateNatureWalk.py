"""UE editor -ExecutePythonScript traversal check, with a separate test profile."""
import json, math, os, time, unreal as u
assert 'RPGTestSaveSlot=RPGTest_' in u.SystemLibrary.get_command_line()
u.EditorPythonScripting.set_keep_python_script_alive(True)
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
assert levels.load_level('/Game/Maps/RPG_Adventure')
route = [(0,0),(1800,0),(2800,150),(4500,500),(6800,500),(8300,0),(9200,0),(10100,0),
         (11900,0),(13950,0),(13950,1030),(13950,0),(15700,0),(16000,0),(13950,0),
         (11900,0),(10100,0),(9200,0),(8300,0),(6800,500),(4500,500),(1800,0),(0,0)]
visited = []
last = time.monotonic()
stage = 0


def finish(passed, message):
    with open(os.path.join(u.Paths.project_saved_dir(),'NatureWalk.json'),'w') as f:
        json.dump(dict(passed=passed,message=message,visited=visited),f,indent=2)
    print('NATURE_WALK_RESULT',passed,message,len(visited))
    u.unregister_ticker_callback(handle)
    levels.editor_request_end_play()
    u.SystemLibrary.quit_editor()
    return False


def tick(dt):
    global stage, last
    try:
        now = time.monotonic()
        if stage == 0:
            if now-last > 2:
                levels.editor_request_begin_play()
                stage = 1
                last = now
            return True
        worlds = u.EditorLevelLibrary.get_pie_worlds(False)
        if not worlds:
            return finish(False,'PIE not started') if now-last>30 else True
        world = worlds[0]
        player = u.GameplayStatics.get_player_pawn(world,0)
        if stage == 1:
            if now-last < 2:
                return True
            health = player.get_component_by_class(u.load_class(None,'/Script/UnrealTPS.HealthComponent'))
            health.set_invulnerable(True)
            stage = 2
            last = now
        pos = player.get_actor_location()
        x,y = route[len(visited)]
        dx,dy = x-pos.x,y-pos.y
        distance = math.hypot(dx,dy)
        if distance < 71:
            visited.append(pos.to_tuple())
            last = now
            if len(visited)==len(route):
                return finish(True,'Town to portal and back via both fields, bridge and abbey')
        elif now-last > 18:
            return finish(False,'Blocked at '+str(pos)+' heading for '+str((x,y)))
        else:
            player.add_movement_input(u.Vector(dx/distance,dy/distance,0),1,True)
            u.GameplayStatics.get_player_controller(world,0).set_control_rotation(
                u.Rotator(pitch=-9,yaw=math.degrees(math.atan2(dy,dx))))
    except Exception as err:
        return finish(False,repr(err))
    return True


handle = u.register_ticker_callback(tick)
