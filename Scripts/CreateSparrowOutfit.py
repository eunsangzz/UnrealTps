"""Build project-owned material variants, preserving the original Fab pack."""
import unreal as ue

ROOT = "/Game/RPG/Archer"
MESH = "/Game/ParagonSparrow/Characters/Heroes/Sparrow/Skins/Rogue/Meshes/Sparrow_Rogue"
OUTFIT = {
    "Legs": (0, {"Legs_Leather_intA": (.044, .032, .025), "Legs_Leather_intB": (.018, .011, .009),
                 "Leg_Fabric_intA": (.009, .009, .011), "Leg_Fabric_intB": (.02, .019, .018)}),
    "Tunic": (1, {"Arm_Fabric_intG": (.065, .055, .043), "Arm_Fabric_intA": (.026, .023, .022),
                  "Arm_Fabric_intB": (.04, .035, .028), "Arm_Wool_intB": (.05, .045, .04),
                  "Arm_Wool_intD": (.07, .06, .051), "Arm_Fabric_layer1_intA": (.022, .021, .019),
                  "Arm_Fabric_layer1_intB": (.046, .04, .032)}),
    "Bow": (2, {"wood_int": (.081, .019, .018), "wood_scr": (.245, .106, .055)}),
    "Cloak": (3, {"Cloak_whool_intA": (.16, .144, .103), "Cloak_whool_intB": (.115, .111, .094),
                  "Cloak_whool_intC": (.07, .064, .049), "Cloak_Scatter_Silk_Color_Base": (.076, .066, .051),
                  "Cloak_Scatter_Silk_Color_intA": (.029, .027, .023), "Cloak_Scatter_Silk_Color_intB": (.054, .049, .039),
                  "Cloak_Scatter_Silk_Color_intC": (.019, .017, .014), "Cloak_Leather_intBasic": (.08, .059, .04)}),
    "Belt": (4, {"BowColor": (1, .045, .01), "Chestandbag_ThinLeather_intA": (.084, .049, .031),
                 "Chestandbag_Base_Silk_Color": (.052, .048, .04), "Chestandbag_Scatter_Silk_Color_A": (.028, .024, .021),
                 "Chestandbag_Scatter_Silk_Color_B": (.036, .031, .027)}),
    "String": (5, {"Color": (61000, 3400, 590)}),
}

mesh = ue.load_asset(MESH)
tools = ue.AssetToolsHelpers.get_asset_tools()
editor = ue.EditorAssetLibrary
materials = ue.MaterialEditingLibrary
for part, (index, colors) in OUTFIT.items():
    name = "MI_Rogue_" + part
    path = ROOT + "/" + name
    parent = mesh.materials[index].material_interface
    available = {str(key) for key in materials.get_vector_parameter_names(parent)}
    assert colors.keys() <= available, (part, colors.keys() - available)
    instance = ue.load_asset(path) if editor.does_asset_exist(path) else tools.create_asset(
        name, ROOT, ue.MaterialInstanceConstant, ue.MaterialInstanceConstantFactoryNew())
    materials.set_material_instance_parent(instance, parent)
    for param, rgb in colors.items():
        materials.set_material_instance_vector_parameter_value(instance, param, ue.LinearColor(*rgb, 1.0))
    materials.update_material_instance(instance)
    assert editor.save_loaded_asset(instance, False), path
    ue.log("SPARROW " + path)
