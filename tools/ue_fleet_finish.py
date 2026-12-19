"""Build an isolated Pannonia ground fleet material from the generated finish maps."""
from pathlib import Path
import unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve().parents[1]
dest='/Game/Fleet'
lib=u.EditorAssetLibrary
mel=u.MaterialEditingLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
lib.make_directory(dest)
def texture(name):
    task=u.AssetImportTask()
    for k,v in dict(filename=str(root/'build/placement/finish'/('T_Fleet'+name+'.png')),
                    destination_path=dest,automated=True,replace_existing=True,save=False).items():
        task.set_editor_property(k,v)
    tools.import_asset_tasks([task])
    t=lib.load_asset(dest+'/T_Fleet'+name)
    t.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_MASKS)
    t.set_editor_property('srgb',False)
    lib.save_loaded_asset(t,False)
    return t

path=dest+'/M_FieldFinish'
mat=lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset('M_FieldFinish',dest,u.Material,u.MaterialFactoryNew())
mel.delete_all_material_expressions(mat)
def expr(cls,**props):
    ob=mel.create_material_expression(mat,cls,-600,0)
    for k,v in props.items():
        ob.set_editor_property(k,v)
    return ob
nodes={k:expr(u.MaterialExpressionTextureObjectParameter,parameter_name='Fleet'+k,
              texture=texture(k),sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS) for k in ('Masks','Coat','Grain')}
nodes['Tint']=expr(u.MaterialExpressionVertexColor)
nodes['Coords']=expr(u.MaterialExpressionTextureCoordinate,coordinate_index=0)
nodes['Info']=expr(u.MaterialExpressionTextureCoordinate,coordinate_index=1)
# The second UV holds metres above ground plus a constant per surface class.
code="""
float3 m=Masks.Sample(MasksSampler,Coords).rgb;
float3 c=Coat.Sample(CoatSampler,Coords).rgb;
float3 g=Grain.Sample(GrainSampler,Coords).xyz*2-1;
float cl=floor((Info.x+1)/32);
float z=Info.x-cl*32;
float rim=cl==4?1:0;
float glass=cl==2?1:0;
float rubber=cl==1?1:0;
float cloth=cl==3?1:0;
float wear=cl==5?1:0;
float3 b=Tint.rgb;
float mud=saturate(1.1-z*.99+(m.x-.5)*.56);
float wet=saturate(1.0-z*2.5);
float s=saturate(mud*(.29+.58*m.x)+wear*.06);
float3 grit=lerp(float3(.155,.115,.073),float3(.053,.04,.028),wet);
float3 paint=b*lerp(.48+c*.71,1,glass*.76);
float3 varnish=Coat.Sample(CoatSampler,Coords*.32+.17).rgb;
paint*=.66+.42*varnish;
paint=lerp(paint,float3(.24,.192,.13),saturate((m.b-.25)*.79+wear*.22)*(1-rubber)*(1-cloth)*(1-glass));
NormalOut=normalize(float3(g.xy*(.68+mud*.69)*(1-.91*glass),max(.35,g.z)));
RoughOut=lerp(clamp(m.g+.145*cloth+.105*rubber-.22*rim-.08*wear,.27,.97),.16,glass);
MetalOut=saturate((m.b+.52*rim+.23*wear)*(1-glass)*(1-cloth)*(1-rubber)*(1-s));
AoOut=saturate(.8+.19*c.g-.14*wet);
return lerp(paint,grit,s*(1-.84*glass));
"""
node=expr(u.MaterialExpressionCustom,code=code,output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
inputs=[]
for k in nodes:
    item=u.CustomInput()
    item.set_editor_property('input_name',k)
    inputs.append(item)
node.set_editor_property('inputs',inputs)
props=dict(NormalOut='NORMAL',RoughOut='ROUGHNESS',MetalOut='METALLIC',AoOut='AMBIENT_OCCLUSION')
outputs=[]
for k in props:
    item=u.CustomOutput()
    item.set_editor_property('output_name',k)
    item.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT3 if k=='NormalOut' else u.CustomMaterialOutputType.CMOT_FLOAT1)
    outputs.append(item)
node.set_editor_property('additional_outputs',outputs)
for k,x in nodes.items():
    if not mel.connect_material_expressions(x,'',node,k):
        raise ValueError(k)
for k,v in {'':'BASE_COLOR',**props}.items():
    if not mel.connect_material_property(node,k,getattr(u.MaterialProperty,'MP_'+v)):
        raise ValueError(v)
mel.layout_material_expressions(mat)
mel.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,True)
mel.recompile_material(mat)
if not lib.save_loaded_asset(mat,False):
    raise RuntimeError(path)
u.log('FLEET SAVED '+path)
