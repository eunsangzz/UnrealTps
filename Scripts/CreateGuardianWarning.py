"""Rebuild only the guardian's world-space warning material in the Unreal Python commandlet."""
import unreal as ue

library = ue.MaterialEditingLibrary
folder = '/Game/RPG/Boss'
name = 'M_GuardianWarning'
path = folder + '/' + name
# Dimensions = reach, half width, shape (disc, sector, rectangle, swept charge).
# Timing = fraction elapsed, aim locked, fraction of charge path already traversed.
code = """
float2 p = float2(dot(DeltaPos.xy, Facing.xy), dot(DeltaPos.xy, float2(-Facing.y, Facing.x)));
float reach = max(1.0, Dimensions.x), w = Dimensions.y;
float t = saturate(Timing.x), lockedAim = Timing.y;
float radial = length(p);
float inside = reach - radial;
float depth = radial / reach;
float arrow = 0;
if (Dimensions.z > 2.5) {
    float start = reach * Timing.z;
    inside = w - length(float2(p.x - clamp(p.x, start, reach), p.y));
    depth = (p.x + w) / (reach + 2*w);
} else if (Dimensions.z > 1.5) {
    inside = min(min(p.x, reach-p.x), w-abs(p.y));
    depth = p.x / reach;
} else if (Dimensions.z > .5) {
    inside = min(inside, .8660254*p.x - .5*abs(p.y));
}
if (Dimensions.z > 1.5 && reach > w) {
    float chevron = abs(frac((p.x+.65*abs(p.y))/155.0)-.5)*155.0;
    arrow = (1-smoothstep(3,7,chevron)) * (1-smoothstep(.28,.42,abs(p.y)/w));
}
float aa = clamp(fwidth(inside), 1.0, 5.0);
float rim = 1-smoothstep(5-aa, 5+aa, inside);
float front = (1-smoothstep(3, 8, abs(depth-t)*reach)) * smoothstep(0,.08,t);
float filled = 1-smoothstep(t-.008,t+.008,depth);
float urgency = smoothstep(.72,1,t);
float3 hot = lerp(float3(2.6,.64,.04), float3(3.6,.14,.035), lockedAim);
float3 glow = float3(5,2.1,.42) + urgency * float3(2,2,1.3);
float edgeLight = saturate(rim + front + arrow*.62);
float3 rgb = lerp(hot,glow,edgeLight);
float opacity = (.17 + .1*lockedAim + .19*filled + .09*urgency + edgeLight*.62);
return float4(rgb,saturate(opacity)*smoothstep(-aa,aa,inside));
"""

if ue.EditorAssetLibrary.does_asset_exist(path):
    material = ue.load_asset(path)
    expressions = library.get_material_expressions(material)
    warning, = [expr for expr in expressions if isinstance(expr, ue.MaterialExpressionCustom)]
    warning.set_editor_property('code', code)
else:
    material = ue.AssetToolsHelpers.get_asset_tools().create_asset(
        name, folder, ue.Material, ue.MaterialFactoryNew())
    material.set_editor_property('blend_mode', ue.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property('shading_model', ue.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property('used_with_instanced_static_meshes', True)


    def node(cls, x, y, **props):
        result = library.create_material_expression(material, cls, x, y)
        for key, value in props.items():
            result.set_editor_property(key, value)
        return result


    def connect(source, target, pin):
        if not library.connect_material_expressions(source, '', target, pin):
            raise RuntimeError('Cannot connect ' + pin)


    # Subtract before entering the custom expression to retain UE large-world precision.
    position = node(ue.MaterialExpressionWorldPosition, -1540, -520)
    origin = node(ue.MaterialExpressionVectorParameter, -1540, -300, parameter_name='Origin')
    offset = node(ue.MaterialExpressionSubtract, -1110, -440)
    connect(position, offset, 'A')
    connect(origin, offset, 'B')
    inputs = {'DeltaPos': offset}
    for index, (label, default) in enumerate([
            ('Facing', (1, 0, 0)), ('Dimensions', (300, 300, 0)), ('Timing', (.5, 1, 0))]):
        inputs[label] = node(ue.MaterialExpressionVectorParameter, -1110, index*240-180,
                             parameter_name=label, default_value=ue.LinearColor(*default, 1))
    pins = []
    for key in inputs:
        pin = ue.CustomInput()
        pin.set_editor_property('input_name', key)
        pins.append(pin)
    warning = node(ue.MaterialExpressionCustom, -690, -160, description='Guardian warning',
                   inputs=pins,
                   output_type=ue.CustomMaterialOutputType.CMOT_FLOAT4, code=code)
    for key, value in inputs.items():
        connect(value, warning, key)
    for alpha, prop in [(False, ue.MaterialProperty.MP_EMISSIVE_COLOR), (True, ue.MaterialProperty.MP_OPACITY)]:
        mask = node(ue.MaterialExpressionComponentMask, -300, 170 if alpha else -160,
                    r=not alpha, g=not alpha, b=not alpha, a=alpha)
        connect(warning, mask, '')
        if not library.connect_material_property(mask, '', prop):
            raise RuntimeError('Cannot wire material output')
library.recompile_material(material)
if not ue.EditorAssetLibrary.save_loaded_asset(material):
    raise RuntimeError('Unable to save guardian material')
