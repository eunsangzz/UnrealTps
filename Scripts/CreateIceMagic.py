"""Build the shield and snow field material shared by the RPG skill component."""
import unreal as ue

library = ue.MaterialEditingLibrary
folder = '/Game/RPG/Skills'
name = 'M_IceMagic'
path = folder + '/' + name
code = """
float3 p = DeltaPos.xyz / max(1.0, Shape.x);
float r = length(p.xy);
float angle = atan2(p.y,p.x);
float t = Clock;
float3 ice = float3(.025,.38,1.25);
float3 whiteIce = float3(.58,1.48,2.3);
if (Shape.y < .5) {
    // Faceted ward, lit along the silhouette and two moving latitudes.
    float3 n = normalize(p);
    float rim = pow(saturate(1-abs(dot(n,Parameters.CameraVector))), 4.5);
    float2 q = float2(angle*1.90986, p.z*5);
    float3 grid = abs(frac(float3(q.x,q.x*.5+q.y,q.x*.5-q.y))-.5);
    float seams = 1-smoothstep(.008,.032,min(grid.x,min(grid.y,grid.z)));
    float arc = abs(abs(p.z+.075*sin(angle*6+t*2))-.52);
    float glow = (1-smoothstep(.004,.027,arc))*(.58+.42*sin(angle*3-t*4));
    return float4(lerp(ice,whiteIce,saturate(rim+glow)),saturate(.014+rim*.48+seams*.037+glow*.17));
}
if (Shape.y < 1.5) {
    // Dashed range edge, a travelling front and curved wind streaks.
    float edge = (1-smoothstep(.003,.011,abs(r-.974))) * smoothstep(.1,.25,frac(angle*7.63944));
    float wave = frac(t*1.33333);
    float ring = (1-smoothstep(.002,.025,abs(r-wave)))*wave;
    float arcs = pow(abs(sin(6*angle - 13*r - t*4)),24) * pow(abs(cos(r*19 + t*3)),6);
    float band = saturate(edge+arcs*.8+ring*.6);
    return float4(lerp(ice,whiteIce,band), (.045 + band*.48)*smoothstep(.08,.4,r)*(1-smoothstep(.98,1,r)));
}
// Sparse flakes on concentric shells. The layer index offsets the angular speed.
float2 uv = float2(angle*6.3661977 - t*(6+Shape.y) + p.z*3, p.z*17 + t*4);
float2 cell = floor(uv);
float h = frac(sin(dot(cell,float2(31.17,73.04)))*12573.4);
float2 d = frac(uv)-(.24+.52*float2(h,frac(h*37)));
float flake = (1-smoothstep(.01,.082,length(d*float2(.88,1.35))))*smoothstep(.41,.89,h);
return float4(whiteIce,flake*.48*smoothstep(.0,.15,p.z)*(1-smoothstep(.55,.9,p.z)));
"""

if ue.EditorAssetLibrary.does_asset_exist(path):
    material = ue.load_asset(path)
    expressions = library.get_material_expressions(material)
    field, = [expr for expr in expressions if isinstance(expr, ue.MaterialExpressionCustom)]
    field.set_editor_property('code', code)
else:
    material = ue.AssetToolsHelpers.get_asset_tools().create_asset(
        name, folder, ue.Material, ue.MaterialFactoryNew())
    material.set_editor_property('blend_mode', ue.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property('shading_model', ue.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property('two_sided', True)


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
    inputs = {'DeltaPos': offset,
              'Shape': node(ue.MaterialExpressionVectorParameter, -1110, -120,
                            parameter_name='Shape', default_value=ue.LinearColor(100, 0, 0, 1)),
              'Clock': node(ue.MaterialExpressionTime, -1110, 140)}
    pins = []
    for key in inputs:
        pin = ue.CustomInput()
        pin.set_editor_property('input_name', key)
        pins.append(pin)
    field = node(ue.MaterialExpressionCustom, -690, -160, description='Ice field',
                   inputs=pins,
                   output_type=ue.CustomMaterialOutputType.CMOT_FLOAT4, code=code)
    for key, value in inputs.items():
        connect(value, field, key)
    for alpha, prop in [(False, ue.MaterialProperty.MP_EMISSIVE_COLOR), (True, ue.MaterialProperty.MP_OPACITY)]:
        mask = node(ue.MaterialExpressionComponentMask, -300, 170 if alpha else -160,
                    r=not alpha, g=not alpha, b=not alpha, a=alpha)
        connect(field, mask, '')
        if not library.connect_material_property(mask, '', prop):
            raise RuntimeError('Cannot wire material output')
library.recompile_material(material)
if not ue.EditorAssetLibrary.save_loaded_asset(material):
    raise RuntimeError('Unable to save ice field material')
