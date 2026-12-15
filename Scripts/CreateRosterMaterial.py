"""Create the transparent Slate material for the menu-only scene capture."""
import unreal as u

root = "/Game/RPG/UI/Menu"
tools = u.AssetToolsHelpers.get_asset_tools()
assets = u.EditorAssetLibrary
lib = u.MaterialEditingLibrary


def asset(name, cls, factory):
    path = root + "/" + name
    if assets.does_asset_exist(path):
        return u.load_asset(path)
    return tools.create_asset(name,root,cls,factory())


# A tiny default is sufficient. The widget provides the actual HDR texture at runtime.
target = asset("RT_RosterDefault", u.TextureRenderTarget2D, u.TextureRenderTargetFactoryNew)
target.set_editor_property("size_x", 8)
target.set_editor_property("size_y", 8)
target.set_editor_property("render_target_format",u.TextureRenderTargetFormat.RTF_RGBA16F)
assert assets.save_loaded_asset(target, False)
mat = asset("M_RosterCharacter",u.Material,u.MaterialFactoryNew)
lib.delete_all_material_expressions(mat)
mat.set_editor_property("material_domain",u.MaterialDomain.MD_UI)
mat.set_editor_property("blend_mode",u.BlendMode.BLEND_TRANSLUCENT)


def node(cls, x, y):
    return lib.create_material_expression(mat, cls, x, y)


def wire(source, pin, dest, field):
    assert lib.connect_material_expressions(source, pin, dest, field), (pin,field)


tex = node(u.MaterialExpressionTextureSampleParameter2D,-800,0)
tex.set_editor_property("texture", target)
tex.set_editor_property("parameter_name","Character")
tex.set_editor_property("sampler_type",u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
# The feet project near v=0.90. Soften the contact shadow at the edges.
uv = node(u.MaterialExpressionTextureCoordinate,-1700,500)
center = node(u.MaterialExpressionConstant2Vector,-1700,720)
center.set_editor_property("r",0.5)
center.set_editor_property("g",0.90)
offset = node(u.MaterialExpressionSubtract,-1450,500)
wire(uv,"",offset,"A")
wire(center,"",offset,"B")
scale = node(u.MaterialExpressionConstant2Vector,-1450,700)
scale.set_editor_property("r",3.2)
scale.set_editor_property("g",10.5)
ellipse = node(u.MaterialExpressionMultiply,-1250,500)
wire(offset,"",ellipse,"A")
wire(scale,"",ellipse,"B")
radius = node(u.MaterialExpressionDotProduct,-1050,500)
wire(ellipse,"",radius,"A")
wire(ellipse,"",radius,"B")
fade = node(u.MaterialExpressionOneMinus,-850,500)
wire(radius,"",fade,"")
clamp = node(u.MaterialExpressionSaturate,-650,500)
wire(fade,"",clamp,"")
shadow = node(u.MaterialExpressionMultiply,-450,500)
wire(clamp,"",shadow,"A")
wire(clamp,"",shadow,"B")
remaining = node(u.MaterialExpressionOneMinus,-250,500)
wire(shadow,"",remaining,"")
transparent = node(u.MaterialExpressionMultiply,-50,290)
wire(tex,"A",transparent,"A")
wire(remaining,"",transparent,"B")
alpha = node(u.MaterialExpressionOneMinus,150,290)
wire(transparent,"",alpha,"")
assert lib.connect_material_property(alpha,"",u.MaterialProperty.MP_OPACITY)
# Map capture highlights into the UI display range.
add = node(u.MaterialExpressionAdd,-450,0)
add.set_editor_property("const_b",1.0)
wire(tex,"RGB",add,"A")
div = node(u.MaterialExpressionDivide,-200,0)
wire(tex,"RGB",div,"A")
wire(add,"",div,"B")
assert lib.connect_material_property(div,"",u.MaterialProperty.MP_EMISSIVE_COLOR)
lib.recompile_material(mat)
assert assets.save_loaded_asset(mat, False)
u.log("MENU Built M_RosterCharacter")
