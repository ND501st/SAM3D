"""Generate shared Pannonia road and object materials in an isolated content folder."""
from pathlib import Path
import os
import unreal as u

LIB = u.EditorAssetLibrary
MEL = u.MaterialEditingLibrary
TOOLS = u.AssetToolsHelpers.get_asset_tools()
DEST = '/Game/PannoniaScenery'
ROOT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve().parents[1]
SLICES = ROOT/'build/placement/runtime/slices'


def texture(path, kind):
    name = 'T_' + path.stem
    dst = DEST + '/Slices'
    asset = dst + '/' + name
    if not LIB.does_asset_exist(asset) or os.getenv('PANNONIA_REIMPORT'):
        task = u.AssetImportTask()
        for k,v in dict(filename=str(path), destination_path=dst,destination_name=name,
                        automated=True,replace_existing=True,save=False).items():
            task.set_editor_property(k,v)
        TOOLS.import_asset_tasks([task])
    t = LIB.load_asset(asset)
    if not t:
        raise RuntimeError(asset)
    t.set_editor_property('srgb',kind=='A')
    t.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_DEFAULT if kind=='A'
                          else u.TextureCompressionSettings.TC_MASKS)
    t.set_editor_property('flip_green_channel',False)
    LIB.save_loaded_asset(t)
    return t


def array(group, kind):
    path = DEST+'/TA_'+group+'_'+kind
    if LIB.does_asset_exist(path):
        if not os.getenv('PANNONIA_REIMPORT'):
            return LIB.load_asset(path)
        LIB.delete_asset(path)
    sources = sorted(SLICES.glob(group+'???_'+kind+'.png'))
    if not sources or (group=='R' and len(sources)!=72):
        raise RuntimeError(f'Incomplete material slices in {SLICES}')
    textures = [texture(source,kind) for source in sources]
    arr = u.SimEditorScripting.make_texture_array(path,textures)
    if not arr or not LIB.save_asset(path):
        raise RuntimeError(path)
    u.log(f'PANNONIA: {path} {len(sources)} layers')
    return arr


def material(group, powered=False):
    name = 'M_PannoniaPowered' if powered else 'M_Pannonia'+group
    path = DEST+'/'+name
    arrays = {k:array(group,k) for k in 'ANO'}
    if LIB.does_asset_exist(path):
        mat = LIB.load_asset(path)
        MEL.delete_all_material_expressions(mat)
    else:
        mat = TOOLS.create_asset(name, DEST, u.Material, u.MaterialFactoryNew())
    if group=='R':
        mat.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED)
        mat.set_editor_property('two_sided',True)
    else:
        mat.set_editor_property('used_with_instanced_static_meshes',True)
    def expr(cls, **settings):
        obj = MEL.create_material_expression(mat,cls,-900,0)
        for k,v in settings.items():
            obj.set_editor_property(k,v)
        return obj
    nodes = {k:expr(u.MaterialExpressionTextureObjectParameter,parameter_name='Layer'+k,texture=a)
             for k,a in arrays.items()}
    nodes['UVIn'] = expr(u.MaterialExpressionTextureCoordinate,coordinate_index=0)
    nodes['Slice'] = expr(u.MaterialExpressionTextureCoordinate,coordinate_index=1)
    if group=='R':
        nodes['LocationCm'] = expr(u.MaterialExpressionWorldPosition)
        nodes['WeatherEN'] = expr(u.MaterialExpressionVectorParameter,parameter_name='WeatherEN',default_value=u.LinearColor(0.,0.,0.,0.))
        nodes['WeatherAtlas'] = expr(u.MaterialExpressionTextureObjectParameter,parameter_name='WeatherAtlas',
                                    texture=LIB.load_asset('/Engine/EngineResources/WhiteSquareTexture'))
        nodes['RoadFilm'] = expr(u.MaterialExpressionScalarParameter,parameter_name='RoadFilm',default_value=0.)
    if group=='G':
        nodes['Tint'] = expr(u.MaterialExpressionVertexColor)
    if powered:
        service = expr(u.MaterialExpressionPerInstanceCustomData,data_index=0,const_default_value=0.)
        nodes['Service'] = expr(u.MaterialExpressionVertexInterpolator)
        if not MEL.connect_material_expressions(service,'',nodes['Service'],''):
            raise RuntimeError('Service vertex interpolation')
        nodes['Evening'] = expr(u.MaterialExpressionScalarParameter,parameter_name='Evening',default_value=0.)
        nodes['PositionCm'] = expr(u.MaterialExpressionWorldPosition)
    code = """
float3 uvw = float3(UVIn, round(Slice.x));
float4 base = A.Sample(ASampler,uvw);
float4 orm = O.Sample(OSampler,uvw);
float3 n = N.Sample(NSampler,uvw).rgb * 2 - 1;
n.y = -n.y;
NormalOut = normalize(float3(n.xy, max(0.2,n.z)));
AoOut = orm.r;
RoughOut = max(.12, orm.g);
MetalOut = orm.b;
"""
    if powered:
        code += """
// The shared catalogue packer checks these two slice IDs. Positive
// service is glazing, negative is a lamp. Furniture never emits light.
float glass=1.-step(.4,abs(round(Slice.x)-16.));
float bulb=1.-step(.4,abs(round(Slice.x)-8.));
float3 room=floor(PositionCm/float3(460.,460.,315.));
float3 cell=frac(room*float3(.1031,.1030,.0973));
cell+=dot(cell,cell.yzx+33.33);
float shade=frac((cell.x+cell.y)*cell.z);
float lit=smoothstep(.49,.56,shade)*(.46+.54*frac(shade*23.31));
float3 glow=lerp(float3(1.,.47,.16),float3(.83,.86,.72),smoothstep(.81,1.,shade));
Emission=Evening*(glass*max(Service,0.)*glow*lit*1.48
                +bulb*max(-Service,0.)*float3(6.5,3.65,1.5));
"""
    if group=='G':
        code += 'return base.rgb * Tint;'
    else:
        code += """
AlphaOut = base.a;
float3 detail = A.Sample(ASampler, float3(UVIn * float2(5,3),max(0,Slice.y))).rgb;
// Metric staining crosses slab boundaries. Retain road markings, stamps
// and the existing opacity mask. Avoid dark outlines around tiled yards.
struct PavingNoise
{
    float H(float2 p) {
        float3 a=frac(p.xyx*float3(.0973,.1031,.1099));
        a+=dot(a,a.yzx+33.33);
        return frac((a.x+a.y)*a.z);
    }
    float N(float2 p) {
        float2 i=floor(p), f=frac(p);
        f=f*f*(3.-2.*f);
        return lerp(lerp(H(i),H(i+float2(1,0)),f.x),lerp(H(i+float2(0,1)),H(i+1.),f.x),f.y);
    }
} W;
float kind=round(Slice.x);
float3 surface=lerp(base.rgb,detail,Slice.y>=0 ? .19 : 0.)*(.94+.12*orm.a);
float2 metres=LocationCm.xy*.01;
float pixel=max(length(ddx(metres)),length(ddy(metres)));
if(kind<=22.)
{
    float nearby=1.-smoothstep(.12,1.75,pixel);
    float neighbourhood=W.N(metres/83.);
    float dirt=W.N(metres/8.+neighbourhood*2.);
    float repair=W.N(metres/2.8+2.3*dirt);
    float grit=lerp(.5,W.N(metres*3.9),nearby);
    float tint=(neighbourhood-.5)*.32+(dirt-.5)*.39+(repair-.5)*.24+nearby*(grit-.5)*.18;
    surface*=float3(1.+tint,1.+tint*.89,1.+tint*.73);
    float track=kind>=12. && kind<=17. ? 1.-smoothstep(.035,.114,abs(abs(UVIn.y-.5)-.246)) : 0.;
    float stain=smoothstep(.58,.91,.52*dirt+.35*repair+.13*grit);
    float worn=(.13+.15*grit)*stain+.087*track;
    surface*=1.-worn;
    RoughOut=clamp(RoughOut-.38*worn+.11*(grit-.5),.28,.94);
    if(kind==2. || kind==6. || kind==15.) {
        float2 slab=UVIn*float2(1.,kind==15. ? 2. : 1.);
        float2 st=abs(frac(slab+.5)-.5);
        float seam=nearby*(1.-smoothstep(.001,.018,min(st.x,st.y)));
        surface*=.89+.22*W.H(floor(slab))-.29*seam;
    }
}
// A single per-world water input on all paving, including the markings.
// Accumulate in depressions. Keep drainage grain without changing opacity.
float localFilm = RoadFilm;
if (WeatherEN.z > 0.) {
    float2 wx = (metres.yx - WeatherEN.xy) * WeatherEN.z;
    float weight = 1.-smoothstep(.41,.486,max(abs(wx.x),abs(wx.y)));
    localFilm = lerp(localFilm, WeatherAtlas.SampleLevel(WeatherAtlasSampler, saturate(.5+wx), 0).g, weight);
}
if (localFilm>.0001)
{
    float basin=.62*W.N(metres*.24)+.38*W.N(metres*1.37);
    float damp=saturate(localFilm*(.54+basin));
    float pools=smoothstep(.56,.88,basin)*smoothstep(.63,1.,localFilm);
    surface*=1.-float3(.37,.34,.3)*damp;
    RoughOut=lerp(RoughOut, min(RoughOut,.30),damp);
    RoughOut=lerp(RoughOut,.115,pools);
    NormalOut=normalize(lerp(NormalOut,float3(0,0,1),.81*pools));
}
return surface;
"""
    custom = expr(u.MaterialExpressionCustom,code=code,output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
    inputs=[]
    for k in nodes:
        x=u.CustomInput()
        x.set_editor_property('input_name',k)
        inputs.append(x)
    custom.set_editor_property('inputs',inputs)
    props = dict(NormalOut='NORMAL',AoOut='AMBIENT_OCCLUSION',RoughOut='ROUGHNESS',MetalOut='METALLIC')
    if powered:
        props['Emission']='EMISSIVE_COLOR'
    if group=='R':
        props['AlphaOut']='OPACITY_MASK'
    outputs=[]
    for k in props:
        o=u.CustomOutput()
        o.set_editor_property('output_name',k)
        o.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT3 if k in ('NormalOut','Emission')
                              else u.CustomMaterialOutputType.CMOT_FLOAT1)
        outputs.append(o)
    custom.set_editor_property('additional_outputs',outputs)
    for k,node in nodes.items():
        if not MEL.connect_material_expressions(node,'',custom,k):
            raise RuntimeError(k)
    for k,prop in {'':'BASE_COLOR',**props}.items():
        if not MEL.connect_material_property(custom,k,getattr(u.MaterialProperty,'MP_'+prop)):
            raise RuntimeError(prop)
    MEL.layout_material_expressions(mat)
    MEL.recompile_material(mat)
    if not LIB.save_loaded_asset(mat,False):
        raise RuntimeError(path)
    u.log('PANNONIA: saved '+path)


LIB.make_directory(DEST)
for group in os.getenv('PANNONIA_GROUPS','RG'):
    if group!='L':
        material(group)
    if group in ('L','G'):
        material('G',True)
