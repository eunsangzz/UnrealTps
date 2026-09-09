"""Run with UnrealEditor-Cmd -run=pythonscript -script=<this file>."""
import unreal

path = "/Game/RPG/DA_RPGGrowth"
if not unreal.EditorAssetLibrary.does_asset_exist(path):
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", unreal.RPGGrowthData)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "DA_RPGGrowth", "/Game/RPG", unreal.RPGGrowthData, factory
    )
    if not asset or not unreal.EditorAssetLibrary.save_loaded_asset(asset):
        raise RuntimeError("Failed to create RPG growth data")
    unreal.log("Created " + path)
else:
    unreal.log("Preserving existing " + path)
