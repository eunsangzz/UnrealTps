"""Stage textured meadow/forest terrain, hills and paths in the adventure map.

Run in UE 5.8 PythonScript commandlet with PythonScriptPlugin and
EditorScriptingUtilities. Saves only a working map and two project materials.
Preserves every actor, transform, mesh and collision setting.
"""
import json
import os
import unreal

SOURCE = '/Game/Maps/RPG_Adventure'
WORK = '/Game/Maps/RPG_Adventure_Elderboom_Work'
ROOT = '/Game/RPG/World/Elderboom'
TEXTURES = '/Game/ElderboomVillage/Textures/'
FUNCTIONS = '/Engine/Functions/Engine_MaterialFunctions01/Texturing/'
lib = unreal.MaterialEditingLibrary
sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

def asset(path):
    obj = unreal.load_asset(path)
    if not obj:
        raise RuntimeError('Missing '+path)
    return obj

def build_material(name, is_path=False):
    existing = unreal.load_asset(ROOT+'/'+name)
    if existing:
        return existing
    unreal.EditorAssetLibrary.make_directory(ROOT)
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name,ROOT,unreal.Material,unreal.MaterialFactoryNew())
    mat.set_editor_property('tangent_space_normal',False)
    def node(cls):
        return lib.create_material_expression(mat,cls)
    def link(a,out,b,pin):
        if not lib.connect_material_expressions(a,out,b,pin):
            raise RuntimeError('Failed material link: '+a.get_class().get_name()+'.'+out+' -> '+b.get_class().get_name()+'.'+pin)
    def scalar(value):
        n = node(unreal.MaterialExpressionConstant)
        n.set_editor_property('r',value)
        return n
    def vector(value):
        n = node(unreal.MaterialExpressionConstant3Vector)
        n.set_editor_property('constant',unreal.LinearColor(*value,1))
        return n
    size = vector((400,400,400))
    world_space = node(unreal.MaterialExpressionStaticBool)
    world_space.set_editor_property('value',True)
    def sample(texture_name, normal=False):
        tex = node(unreal.MaterialExpressionTextureObject)
        tex.set_editor_property('texture',asset(TEXTURES+texture_name))
        if normal:
            tex.set_editor_property('sampler_type',unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        func = node(unreal.MaterialExpressionMaterialFunctionCall)
        assert func.set_material_function(asset(FUNCTIONS+('WorldAlignedNormal' if normal else 'WorldAlignedTexture')))
        link(tex,'',func,'TextureObject')
        link(size,'',func,'TextureSize')
        if normal:
            link(world_space,'',func,'WorldSpace')
        return func
    floor_color = sample('T_Mossy_Forest_Floor_wgsuea3_4K_D')
    floor_normal = sample('T_Mossy_Forest_Floor_wgsuea3_4K_N',True)
    color_output = 'XYZ Texture'
    normal_output = 'XYZ Texture'
    if is_path:
        # Brown packed-earth trail, distinct from moss and leaf litter.
        desat = node(unreal.MaterialExpressionDesaturation)
        link(floor_color,'XYZ Texture',desat,'')
        link(scalar(.85),'',desat,'Fraction')
        color = node(unreal.MaterialExpressionMultiply)
        link(desat,'',color,'A')
        link(vector((1.1,.82,.54)),'',color,'B')
        color_output = ''
        normal = floor_normal
    else:
        meadow_color = sample('T_Mossy_Ground_xiboab2r_4K_D')
        meadow_normal = sample('T_Mossy_Ground_xiboab2r_4K_N',True)
        pos = node(unreal.MaterialExpressionWorldPosition)
        x = node(unreal.MaterialExpressionComponentMask)
        x.set_editor_property('r',True)
        link(pos,'',x,'')
        offset = node(unreal.MaterialExpressionSubtract)
        offset.set_editor_property('const_b',8500)
        link(x,'',offset,'A')
        blend = node(unreal.MaterialExpressionDivide)
        blend.set_editor_property('const_b',2500)
        link(offset,'',blend,'A')
        fade = node(unreal.MaterialExpressionSaturate)
        link(blend,'',fade,'')
        color = node(unreal.MaterialExpressionLinearInterpolate)
        link(meadow_color,'XYZ Texture',color,'A')
        link(floor_color,'XYZ Texture',color,'B')
        link(fade,'',color,'Alpha')
        color_output = ''
        normal_blend = node(unreal.MaterialExpressionLinearInterpolate)
        link(meadow_normal,'XYZ Texture',normal_blend,'A')
        link(floor_normal,'XYZ Texture',normal_blend,'B')
        link(fade,'',normal_blend,'Alpha')
        normal = node(unreal.MaterialExpressionNormalize)
        link(normal_blend,'',normal,'')
        normal_output = ''
    assert lib.connect_material_property(color,color_output,unreal.MaterialProperty.MP_BASE_COLOR)
    assert lib.connect_material_property(normal,normal_output,unreal.MaterialProperty.MP_NORMAL)
    assert lib.connect_material_property(scalar(.92),'',unreal.MaterialProperty.MP_ROUGHNESS)
    lib.layout_material_expressions(mat)
    lib.recompile_material(mat)
    assert unreal.EditorAssetLibrary.save_loaded_asset(mat)
    return mat

def target_kind(a):
    if not isinstance(a,unreal.StaticMeshActor):
        return None
    label = a.get_actor_label()
    if label in ('Town_Ground','Meadow_Ground','Ruins_Ground') or label.startswith('Boundary_Hill'):
        return 'terrain'
    if label.startswith('Travel_Road'):
        return 'path'
    return None

def snapshot():
    rows = {}
    for a in sub.get_all_level_actors():
        row = dict(label=a.get_actor_label(),cls=a.get_class().get_name(),
                   pos=a.get_actor_location().to_tuple(),rot=a.get_actor_rotation().to_tuple(),scale=a.get_actor_scale3d().to_tuple())
        if isinstance(a,unreal.StaticMeshActor):
            c = a.static_mesh_component
            row.update(mesh=c.static_mesh.get_path_name() if c.static_mesh else None,
                       collision=str(c.get_collision_enabled()),profile=str(c.get_collision_profile_name()))
            if not target_kind(a):
                row['materials'] = [c.get_material(i).get_path_name() if c.get_material(i) else None for i in range(c.get_num_materials())]
        # Labels in the prototype are not unique; object names are.
        rows[a.get_name()] = row
    return rows

assert levels.load_level(SOURCE)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert unreal.EditorLoadingAndSavingUtils.save_map(world,WORK)
assert levels.load_level(WORK)
before = snapshot()
materials = dict(terrain=build_material('M_EV_FieldTerrain'),path=build_material('M_EV_FieldPath',True))
changed = []
for a in sub.get_all_level_actors():
    kind = target_kind(a)
    if not kind:
        continue
    old = a.static_mesh_component.get_material(0)
    a.static_mesh_component.set_material(0,materials[kind])
    changed.append(dict(actor=a.get_name(),label=a.get_actor_label(),kind=kind,
                        previous=old.get_path_name() if old else None,material=materials[kind].get_path_name()))
if before != snapshot():
    raise RuntimeError('Actor geometry, collision or unrelated materials changed')
assert all(any(row['label']==name for row in changed) for name in ('Town_Ground','Meadow_Ground','Ruins_Ground'))
# Component SetMaterial does not necessarily dirty its package in a commandlet.
# Force a map save even when the editor's dirty-level list is empty.
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert unreal.EditorLoadingAndSavingUtils.save_map(world,WORK)
report = dict(working_map=WORK,preserved_actors=len(before),terrain=sum(r['kind']=='terrain' for r in changed),
              paths=sum(r['kind']=='path' for r in changed),changes=changed)
with open(os.path.join(unreal.Paths.project_saved_dir(),'ElderboomFieldGroundReport.json'),'w',encoding='utf-8') as f:
    json.dump(report,f,ensure_ascii=False,indent=2)
unreal.log('ELDERBOOM_FIELD_GROUND_STAGED '+str(len(changed)))
