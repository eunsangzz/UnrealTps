"""Resave project-owned maps and RPG assets after the UE 5.8 upgrade."""
import unreal

if not unreal.SystemLibrary.get_engine_version().startswith('5.8.'):
    raise RuntimeError('Run this migration with UE 5.8')

asset_paths = unreal.EditorAssetLibrary.list_assets('/Game/RPG', recursive=True, include_folder=False)
# Saving the skeleton drops its obsolete UE4 Rig reference, which UE5 cannot load.
asset_paths.append('/Game/ParagonAurora/Characters/Heroes/Aurora/Meshes/Aurora_Skeleton')
for asset_path in asset_paths:
    asset = unreal.EditorAssetLibrary.load_asset(asset_path)
    if not asset or not unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError('Failed to resave ' + asset_path)

levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
for level in ('/Game/Maps/Tutorial_AI_Patrol', '/Game/Maps/RPG_Adventure'):
    if not levels.load_level(level):
        raise RuntimeError('Failed to load ' + level)
    if not unreal.EditorLoadingAndSavingUtils.save_current_level():
        raise RuntimeError('Failed to save ' + level)
    unreal.log('UE58_RESAVED ' + level)

unreal.log('UE58_RESAVE_COMPLETE')
