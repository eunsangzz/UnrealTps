"""UE 5.8 Python commandlet. Build project-owned surfaces from the installed Elderboom textures.
Re-running refreshes custom expressions in place, leaving imported art untouched.
"""
import unreal as u

ROOT = '/Game/RPG/World/Nature'
TEX = '/Game/ElderboomVillage/Textures/'
lib = u.MaterialEditingLibrary
assets = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
assets.make_directory(ROOT)


def load(path):
    obj = u.load_asset(path)
    if not obj:
        raise RuntimeError(path)
    return obj


def begin(name):
    global mat, position, expressions, creating
    path = ROOT + '/M_' + name
    creating = not assets.does_asset_exist(path)
    mat = (tools.create_asset('M_' + name, ROOT, u.Material, u.MaterialFactoryNew())
           if creating else load(path))
    expressions = {x.get_editor_property('description'): x for x in lib.get_material_expressions(mat)
                   if isinstance(x, u.MaterialExpressionCustom)}
    if creating:
        mat.set_editor_property('used_with_instanced_static_meshes', True)
        position = node(u.MaterialExpressionWorldPosition)


def node(cls, **kwargs):
    n = lib.create_material_expression(mat, cls)
    for prop, value in kwargs.items():
        n.set_editor_property(prop, value)
    return n


def wire(src, dst, pin, output=''):
    if not lib.connect_material_expressions(src, output, dst, pin):
        raise RuntimeError('Pin ' + pin)


def custom(label, code, inputs, size=3):
    if not creating:
        current = expressions[label]
        current.set_editor_property('code', code)
        return current
    pins = []
    for name in inputs:
        pin = u.CustomInput()
        pin.set_editor_property('input_name', name)
        pins.append(pin)
    current = node(u.MaterialExpressionCustom, description=label, inputs=pins, code=code,
                   output_type=getattr(u.CustomMaterialOutputType, 'CMOT_FLOAT' + str(size)))
    for name, src in inputs.items():
        wire(src, current, name)
    return current


def texture(name, uv, kind='COLOR'):
    n = node(u.MaterialExpressionTextureSample, texture=load(TEX + 'T_' + name),
             sampler_type=getattr(u.MaterialSamplerType, 'SAMPLERTYPE_' + kind))
    wire(uv, n, 'UVs')
    return n


def finish(color, normal, rough=.89, glow=None):
    if creating:
        channels = {'BASE_COLOR': color, 'NORMAL': normal, 'ROUGHNESS': node(u.MaterialExpressionConstant, r=rough)}
        if glow:
            channels['EMISSIVE_COLOR'] = glow
        for name, src in channels.items():
            if not lib.connect_material_property(src, '', getattr(u.MaterialProperty, 'MP_' + name)):
                raise RuntimeError(name)
        lib.layout_material_expressions(mat)
    lib.recompile_material(mat)
    if not assets.save_loaded_asset(mat, only_if_is_dirty=False):
        raise RuntimeError(mat.get_name())
    print('NATURE_SURFACE', mat.get_name())


def surface(name, layers, code, normal, rough=.89, glow=None):
    begin(name)
    inputs = {}
    if creating:
        inputs['WorldCm'] = position
        for key, asset, scale in layers:
            uv = custom(key + ' mapping', 'return WorldCm.xy / ' + str(float(scale)) + ';', {'WorldCm': position}, 2)
            inputs[key] = texture(asset + '_D', uv)
            inputs[key+'N'] = texture(asset + '_N', uv, 'NORMAL')
        for key, scale in [('Patch', 2800), ('Detail', 560)]:
            uv = custom(key, 'return WorldCm.xy / ' + str(float(scale)) + ';', {'WorldCm': position}, 2)
            inputs[key] = texture('Perlin_Noise_M', uv, 'MASKS')
    finish(custom('Surface', code, inputs), custom('Relief', normal, inputs), rough,
           custom('Inlay', glow, inputs) if glow else None)


moss = ('Moss', 'Mossy_Ground_xiboab2r_4K', 325)
loam = ('Loam', 'Mossy_Forest_Floor_wgsuea3_4K', 240)
slate = ('Slate', 'Mossy_Rock_tmkmdang_4K', 390)
stone = ('Stone', 'Castle_Wall_sctv3_2K', 295)

# One coordinate system for all field slabs, the garden walks and the road surfaces.
# The visual edge wanders across the edges of the old collision strips.
trail = """
float2 p = WorldCm.xy;
float x = p.x, y = p.y;
float big = Patch.r - .5;
float grain = Detail.r - .5;
float bend = smoothstep(2000,4500,x)*(1-smoothstep(6800,8500,x))*500;
bend += (sin(x*.0025)*46 + 21*sin(x*.0056)) * smoothstep(1700,3300,x)*(1-smoothstep(7400,8450,x));
bend += 58*sin((x-9900)*.0022)*smoothstep(9900,10600,x)*(1-smoothstep(11500,12500,x));
float along = y-bend;
float border = 175 + 30*sin(x*.0028) + big*133 + grain*88;
float dist = max(abs(along)-border, max(-1550-x, x-16160));
float gardens = max(min(abs(x+1250),abs(x-850))-79,abs(y)-1310);
float graves = max(abs(x-12400)-80,max(-y,y-3590));
dist = min(dist, min(gardens,graves) - grain*56);
float verge = smoothstep(-85,85,dist + (Loam.r-.11)*90);
float forest = smoothstep(7950,11800,x + big*1600);
float leaf = saturate(.22 + forest*.42 - big*1.28 + grain*.73);
"""
surface('HearthvaleGround', [moss, loam, slate], trail + """
float3 greens = Moss * float3(.41,.74,.46);
float3 fern = Loam * float3(.63,.96,.65);
float3 turf = lerp(greens,fern,leaf) * (1+big*.67+grain*.36);
turf *= lerp(float3(1,1,1),float3(.7,.81,.78),forest);
float tracks = 1-smoothstep(10,34,abs(abs(along)-77));
float3 gravel = lerp(Loam,Slate,.24);
float lightness = dot(gravel,float3(.28,.57,.15));
float3 dirt = lerp(gravel,lightness*float3(1.36,1.06,.74),.78)*(1.13 + .28*big + .18*grain - .115*tracks);
float grassStrip = (1-smoothstep(4,41,abs(along))) * smoothstep(-.18,.14,big+grain*.72) * smoothstep(2100,3000,x);
float3 land = lerp(dirt,turf,max(verge,grassStrip*.81));
float bank = 1-smoothstep(0,355,abs(abs(x-9200)-700)+grain*220);
return lerp(land,Slate*.62,bank*.74);
""", trail + """
return normalize(lerp(lerp(LoamN,SlateN,.24),lerp(MossN,LoamN,leaf),verge)*float3(.78,.78,1));
""")

# Individually worn stones over the well court, chapel terrace and guardian's arena.
def paving(name, center, radius, boss=False):
    base = """
float2 p = WorldCm.xy - float2(%s,%s);
float r = length(p);
float2 tile = p + (Detail.rg-.5)*5.5 + (Slate.rg-.1)*5;
float row = floor(tile.y/58.);
tile.x += 51*fmod(abs(row),2.) + 14*sin(row*5.3);
float2 q = tile / float2(103,58);
float2 inner = (.5-abs(frac(q)-.5))*float2(103,58);
float gap = min(inner.x,inner.y);
float randomTile = frac(sin(dot(floor(q),float2(15.32,57.67)))*1564.25);
float wear = smoothstep(.52,2.2,gap+(Stone.r-.2)*2);
float edgeDist = %s;
float growth = smoothstep(-150,100,edgeDist + (Patch.r-.5)*230 + (Detail.r-.5)*165);
float3 slab = lerp(dot(Stone,float3(.28,.57,.15)).xxx,Slate,.52)*(.78+.33*randomTile + .12*Detail.r);
float3 baseStone = slab * (.38+.62*wear) * float3(%s);
""" % (*center, radius, '.39,.52,.55' if boss else '.89,.82,.68')
    if boss:
        base += """
float angle = atan2(p.y,p.x);
float rings = min(min(abs(r-345),abs(r-374)), min(abs(r-1290),abs(r-1320)));
float outer = min(abs(r-1690),abs(r-1740));
float cuts = min(abs(sin(12*angle))*r/12,abs(sin(12*angle+1.57))*r/12);
float spoke = max(cuts-1, min(abs(r-360)-17,abs(r-1305)-17));
float petals = abs(r-(174+83*cos(8*angle)));
float design = min(min(rings,outer),min(spoke,petals));
float rim = (1-smoothstep(1.3,3.2,design))*(.55+.45*wear);
baseStone = lerp(baseStone,float3(.186,.108,.048),rim*.74);
baseStone *= 1-.22*(1-smoothstep(3,8,abs(r-1715)));
"""
    else:
        base += """
float strip = min(abs(r-686),abs(r-718));
float arc = (1-smoothstep(2,5,strip))*step(length(float2(%s,%s)),.1);
baseStone = lerp(baseStone,baseStone*float3(.49,.56,.59),arc);
""" % center
    surface(name, [stone, slate, moss], base + """
return lerp(baseStone, Moss*float3(.49,.76,.54),growth*.8);
""", base + """
float2 bevel = sign(frac(q)-.5)*(1-smoothstep(.0,3.2,inner))*.44;
return normalize(lerp(float3(SlateN.xy*.5+bevel,1),MossN,growth*.7));
""", .79)


paving('WellCourt', (0,0), 'r-816.')
paving('AbbeyPaving', (13950,400), 'max(abs(p.x)-1450,abs(p.y)-859)')
paving('GuardianPaving', (0,0), 'r-1880.', True)


def rock_surface(name, texture_name, size, tint, glow=None):
    begin(name)
    inputs = {}
    if creating:
        mat.set_editor_property('tangent_space_normal',False)
        scale = node(u.MaterialExpressionConstant3Vector,constant=u.LinearColor(size,size,size,1))
        for key, suffix in [('Albedo','D'),('ReliefMap','N')]:
            source = node(u.MaterialExpressionTextureObject,texture=load(TEX+'T_'+texture_name+'_'+suffix))
            fn = node(u.MaterialExpressionMaterialFunctionCall)
            kind = 'WorldAlignedNormal' if suffix=='N' else 'WorldAlignedTexture'
            assert fn.set_material_function(load('/Engine/Functions/Engine_MaterialFunctions01/Texturing/'+kind))
            if suffix=='N':
                source.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
                wire(node(u.MaterialExpressionStaticBool,value=True),fn,'WorldSpace')
            wire(source,fn,'TextureObject')
            wire(scale,fn,'TextureSize')
            rgb=node(u.MaterialExpressionComponentMask,r=True,g=True,b=True,a=False)
            wire(fn,rgb,'','XYZ Texture')
            inputs[key]=rgb
        inputs['WorldCm']=position
    finish(custom('Pigment','return Albedo*float3('+tint+')*(.87+.13*sin(WorldCm.z*.009+WorldCm.x*.005));',inputs),
           custom('Surface normal','return normalize(ReliefMap);',inputs),
           glow=custom('Glow',glow,inputs) if glow else None)


rock_surface('LichenBoulder',slate[1],420,'.72,.86,.75')
rock_surface('RuinedMasonry','Mossy_Stone_Wall_ui2jdcklw_4K',390,'.63,.72,.68')
rock_surface('OakCrossing','Worn_Wooden_Beam_tgmsdc0fa_2K',275,'.45,.31,.215')

# Reuse the gate's original collision and visibility logic with a much dimmer stone seal.
rock_surface('SealStone','Mossy_Stone_Wall_ui2jdcklw_4K',330,'.33,.45,.5',"""
float2 q = WorldCm.yz - float2(0,225);
float a = atan2(q.y,q.x);
float r = length(q);
float ring = min(abs(r-143),abs(r-155));
float emblem = abs(r-(76+33*cos(8*a)));
float glyph = 1-smoothstep(1,3,min(ring,emblem));
return float3(.04,.84,.68)*glyph;
""")
rock_surface('CopperOre',slate[1],123,'.67,.59,.46',"""
float vein = abs(sin(WorldCm.x*.14+WorldCm.y*.04+WorldCm.z*.12+Albedo.r*4));
return float3(.55,.21,.045)*(1-smoothstep(.025,.115,vein));
""")

# Derive a greener, less translucent verge from the original grass instance.
dest = ROOT+'/MI_Verge'
if not assets.does_asset_exist(dest):
    assets.duplicate_asset('/Game/ElderboomVillage/Materials/MI_Grass_Clumps_rbojr_2K',dest)
verge = load(dest)
lib.set_material_instance_vector_parameter_value(verge,'Color Overlay',u.LinearColor(.25,.34,.24,1))
lib.set_material_instance_scalar_parameter_value(verge,'Translucency Strength',.38)
lib.set_material_instance_scalar_parameter_value(verge,'Color Variation',.008)
lib.update_material_instance(verge)
assert assets.save_loaded_asset(verge,only_if_is_dirty=False)

begin('Brook')
inputs={}
if creating:
    args={'WorldCm':position,'Seconds':node(u.MaterialExpressionTime)}
    for key,code in [('Current','return WorldCm.xy/360.+Seconds*float2(.016,.101);'),
                     ('Ripples','return WorldCm.yx/159.+Seconds*float2(.15,-.047);')]:
        inputs[key]=texture('Water_N',custom(key,code,args,2),'NORMAL')
    inputs['WorldCm']=position
finish(custom('Depth',"""
float delta = abs(WorldCm.x-9200);
float shallow = smoothstep(270,715,delta+(Current.x+Ripples.y)*96);
float3 waterTint = lerp(float3(.009,.039,.048),float3(.044,.109,.089),shallow);
float ripple = Current.y+Ripples.x*.65;
float glint = smoothstep(.16,.41,ripple);
return waterTint*(1+clamp(ripple,-.35,.35)) + glint*float3(.07,.11,.12);
""",inputs),custom('Wind', 'return normalize(float3(Current.xy*.73+Ripples.yx*.37,1));',inputs),.24)
