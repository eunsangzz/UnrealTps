"""Create the editable skill balance asset without replacing user edits."""
import unreal

path = "/Game/RPG/DA_RPGSkills"
if not unreal.EditorAssetLibrary.does_asset_exist(path):
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", unreal.RPGSkillData)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "DA_RPGSkills", "/Game/RPG", unreal.RPGSkillData, factory
    )
    if not asset or not unreal.EditorAssetLibrary.save_loaded_asset(asset):
        raise RuntimeError("Could not create skill balance asset")
    unreal.log("Created " + path)
