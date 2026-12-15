"""Create the lightweight entry level once. No gameplay actors are needed."""
import unreal as ue

menu = "/Game/Maps/RPG_MainMenu"
mode = ue.load_class(None, "/Script/UnrealTPS.RPGMenuMode")
assert mode, "Build UnrealTPSEditor first"
levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
if not ue.EditorAssetLibrary.does_asset_exist(menu):
    assert levels.new_level(menu, False)
else:
    assert levels.load_level(menu)
settings = editor.get_editor_world().get_world_settings()
if settings.get_editor_property("default_game_mode") != mode:
    settings.set_editor_property("default_game_mode", mode)
    assert levels.save_current_level()
assert settings.get_editor_property("default_game_mode") == mode
ue.log("MENU " + menu + " uses " + mode.get_name())
