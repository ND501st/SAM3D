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


def material(group):
    name = 'M_Pannonia'+group
    path = DEST+'/'+name
    if LIB.does_asset_exist(path):
        LIB.delete_asset(path)
    arrays = {k:array(group,k) for k in 'ANO'}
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
    if group=='G':
        nodes['Tint'] = expr(u.MaterialExpressionVertexColor)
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
    if group=='G':
        code += 'return base.rgb * Tint;'
    else:
        code += """
AlphaOut = base.a;
float3 detail = A.Sample(ASampler, float3(UVIn * float2(5,3),max(0,Slice.y))).rgb;
float blend = Slice.y >= 0 ? 0.12 : 0;
return lerp(base.rgb,detail,blend) * (.94 + .12*orm.a);
"""
    custom = expr(u.MaterialExpressionCustom,code=code,output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
    inputs=[]
    for k in nodes:
        x=u.CustomInput()
        x.set_editor_property('input_name',k)
        inputs.append(x)
    custom.set_editor_property('inputs',inputs)
    props = dict(NormalOut='NORMAL',AoOut='AMBIENT_OCCLUSION',RoughOut='ROUGHNESS',MetalOut='METALLIC')
    if group=='R':
        props['AlphaOut']='OPACITY_MASK'
    outputs=[]
    for k in props:
        o=u.CustomOutput()
        o.set_editor_property('output_name',k)
        o.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT3 if k=='NormalOut'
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
    material(group)
