"""UE editor Python commandlet. Run atlas.py with local Python beforehand."""
from pathlib import Path
import os
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())).resolve().parents[1]
dest = '/Game/SAM3D/Map'
asset = ue.EditorAssetLibrary
edit = ue.MaterialEditingLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()
sward_only = os.getenv('SAM3D_SWARD_ONLY') == '1'
if not sward_only:
    task = ue.AssetImportTask()
    for k, v in dict(filename=str(root/'build/foliage/T_PannoniaSprays.png'), destination_path=dest,
                     automated=True, replace_existing=True, save=False).items():
        task.set_editor_property(k,v)
    tools.import_asset_tasks([task])
    tex = asset.load_asset(dest+'/T_PannoniaSprays')
    tex.set_editor_property('srgb',True)
    tex.set_editor_property('do_scale_mips_for_alpha_coverage',True)
    tex.set_editor_property('alpha_coverage_thresholds',ue.Vector4(0.,0.,0.,.36))
    assert ue.SimEditorScripting.finalize_foliage_atlas(tex)
    assert asset.save_loaded_asset(tex,False)
    path=dest+'/M_PannoniaCrown'
    if asset.does_asset_exist(path):
        mat=asset.load_asset(path)
        edit.delete_all_material_expressions(mat)
    else:
        mat=tools.create_asset('M_PannoniaCrown',dest,ue.Material,ue.MaterialFactoryNew())
    mat.set_editor_property('two_sided',True)
    mat.set_editor_property('used_with_instanced_static_meshes',True)
    mat.set_editor_property('blend_mode',ue.BlendMode.BLEND_MASKED)
    mat.set_editor_property('opacity_mask_clip_value',.36)


def node(kind,x,y,**kwargs):
    n=edit.create_material_expression(mat,getattr(ue,'MaterialExpression'+kind),x,y)
    for k,v in kwargs.items():
        n.set_editor_property(k,v)
    return n


def product(a,b,x,y):
    n=node('Multiply',x,y)
    assert edit.connect_material_expressions(a,'',n,'A')
    assert edit.connect_material_expressions(b,'',n,'B')
    return n


def connect(n,prop,which=''):
    assert edit.connect_material_property(n,which,prop)


def breeze(flex, canopy):
    # Use the same travelling wave in both materials. Tree bark and
    # plant roots have zero weight. Coordinates and amplitudes are cm.
    world=node('WorldPosition',-1390,1540,
               world_position_shader_offset=ue.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    camera=node('CameraPositionWS',-1390,1740)
    clock=node('Time',-1390,1860)
    wind=node('VectorParameter',-1390,2070,parameter_name='AirVelocity',
              default_value=ue.LinearColor(0.,0.,0.,0.))
    code="""
float fade = 1.0 - smoothstep(ENDM * .64, ENDM, distance(Rest,Eye));
// Parameters are wind towards north/east in m/s. Saturate response
// in strong winds and let a calm preset bring all motion to rest.
float speed = length(Air.xy);
float2 flow = Air.xy / max(.001,speed);
float2 side = float2(-flow.y,flow.x);
float2 p = Rest.xy*.01;
float phase = dot(p,flow)*.68 - ClockSec*(.78+.34*min(speed,9.));
float gust = .52 + .31*sin(phase*.57 + Rest.z*.0015) + .17*sin(phase*1.48);
float curl = sin(dot(p,side)*2.39 - 3.74*ClockSec + Rest.z*.018);
float amount = Flex.x * fade * AMP * saturate(speed / SCALE) * (.26+.74*gust);
float bend = .61+.24*sin(phase)+.11*curl;
return amount*float3(flow*bend + side*(.19*curl), -.11*bend*bend);
""".replace('ENDM','6500.' if canopy else '3200.').replace('AMP','4.8' if canopy else '7.8').replace(
        'SCALE','6.' if canopy else '3.4')
    inputs=[]
    sources={'Rest':world,'Eye':camera,'ClockSec':clock,'Flex':flex,'Air':wind}
    if not canopy:
        # The offset in UV0 marks standing crops. As the filtered top fills
        # in, sink only the upper stems. Keep their bases and the turf still.
        sources['PlantUV']=node('TextureCoordinate',-1390,2290,coordinate_index=0)
        sources['Band']=node('VectorParameter',-1390,2480,parameter_name='CropBandCm',
                             default_value=ue.LinearColor(3100.,4900.,0.,0.))
        code=code.replace('return amount*', '''float sink=0.;
if (PlantUV.x>2. && Band.y>Band.x) {
    float travel=max(length(Rest.xy-Eye.xy),.74*distance(Rest,Eye));
    float patch=sin(p.x*.83+p.y*.48)*sin(p.y*1.32-p.x*.23);
    float blend=smoothstep(lerp(Band.x,Band.y,.64),Band.y+460.,travel+125.*patch);
    sink=blend*saturate(Flex.x)*44.;
}
return float3(0.,0.,-sink)+amount*''')
    for name in sources:
        ci=ue.CustomInput()
        ci.set_editor_property('input_name',name)
        inputs.append(ci)
    wave=node('Custom',-480,1550,inputs=inputs,code=code,
              output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3,description='Local breeze')
    for name,src in sources.items():
        assert edit.connect_material_expressions(src,'',wave,name)
    connect(wave,ue.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    mat.set_editor_property('max_world_position_offset_displacement',5. if canopy else 56.)


if not sward_only:
    # Branches keep bark colour. UV1.x is zero on wood and one on foliage.
    base=node('TextureSample',-930,-80, texture=tex)
    vc=node('VertexColor',-930,140)
    tint=node('PerInstanceCustomData3Vector',-930,390,data_index=0,
              const_default_value=ue.LinearColor(1.,1.,1.,1.))
    uv=node('TextureCoordinate',-930,590,coordinate_index=1)
    mask=node('ComponentMask',-690,590,r=True,g=False,b=False,a=False)
    assert edit.connect_material_expressions(uv,'',mask,'')
    lerp=node('LinearInterpolate',-440,370,const_a=1.)
    assert edit.connect_material_expressions(tint,'',lerp,'B')
    assert edit.connect_material_expressions(mask,'',lerp,'Alpha')
    colour=product(product(base,vc,-590,0),lerp,-180,50)
    # The spray normals describe the crown volume. Prevent the underside of
    # each leaf from flipping to the inward normal of the whole canopy.
    side=node('TwoSidedSign',-650,870)
    up=node('Constant3Vector',-650,1010,constant=ue.LinearColor(0.,0.,1.,1.))
    connect(product(side,up,-180,880),ue.MaterialProperty.MP_NORMAL)
    mat.set_editor_property('shading_model',ue.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    # Filtered light reaches leaf backs. Dark, solid wood has no transmission.
    transmission=product(mask,node('Constant',-830,1200,r=.175),-580,1190)
    connect(product(colour,transmission,-220,1190),ue.MaterialProperty.MP_SUBSURFACE_COLOR)
    diffuse=product(colour,node('Constant',-620,-300,r=.78),-110,-190)
    connect(diffuse,ue.MaterialProperty.MP_BASE_COLOR)
    breeze(uv,True)
    connect(base,ue.MaterialProperty.MP_OPACITY_MASK,'A')
    connect(node('Constant',-170,520,r=.89),ue.MaterialProperty.MP_ROUGHNESS)
    connect(node('Constant',-170,660,r=.12),ue.MaterialProperty.MP_SPECULAR)
    edit.recompile_material(mat)
    assert asset.save_loaded_asset(mat,False)
path=dest+'/M_PannoniaSward'
if asset.does_asset_exist(path):
    mat=asset.load_asset(path)
    edit.delete_all_material_expressions(mat)
else:
    mat=tools.create_asset('M_PannoniaSward',dest,ue.Material,ue.MaterialFactoryNew())
mat.set_editor_property('used_with_instanced_static_meshes',True)
vc=node('VertexColor',-930,-40)
tint=node('PerInstanceCustomData3Vector',-930,240,data_index=0,
          const_default_value=ue.LinearColor(1.,1.,1.,1.))
# Reduce the brightest dry stems without crushing the shaded leaves.
pigment=product(vc,tint,-480,40)
channel=ue.CustomInput()
channel.set_editor_property('input_name','Pigment')
shoulder=node('Custom',-190,40,inputs=[channel],description='Plant reflectance',
              output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3,
              code='return Pigment/(1.+1.1*max(Pigment.r,max(Pigment.g,Pigment.b)));')
assert edit.connect_material_expressions(pigment,'',shoulder,'Pigment')
connect(shoulder,ue.MaterialProperty.MP_BASE_COLOR)
connect(node('Constant',-170,410,r=.91),ue.MaterialProperty.MP_ROUGHNESS)
connect(node('Constant',-170,550,r=.13),ue.MaterialProperty.MP_SPECULAR)
weight=node('TextureCoordinate',-930,1210,coordinate_index=1)
breeze(weight,False)
# Keep a contact gradient through every LOD without per-blade shadows.
red=node('ComponentMask',-660,1030,r=True,g=False,b=False,a=False)
assert edit.connect_material_expressions(weight,'',red,'')
ao=node('LinearInterpolate',-220,900,const_a=.43,const_b=1.)
assert edit.connect_material_expressions(red,'',ao,'Alpha')
connect(ao,ue.MaterialProperty.MP_AMBIENT_OCCLUSION)
edit.recompile_material(mat)
assert asset.save_loaded_asset(mat,False)
ue.log('WOODLAND: saved M_PannoniaSward' + ('' if sward_only else ', M_PannoniaCrown and T_PannoniaSprays'))
