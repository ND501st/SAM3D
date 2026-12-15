"""UE editor Python commandlet. Run atlas.py with local Python beforehand."""
from pathlib import Path
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())).resolve().parents[1]
dest = '/Game/SAM3D/Map'
asset = ue.EditorAssetLibrary
edit = ue.MaterialEditingLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()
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
connect(colour,ue.MaterialProperty.MP_BASE_COLOR)
connect(base,ue.MaterialProperty.MP_OPACITY_MASK,'A')
connect(node('Constant',-170,520,r=.89),ue.MaterialProperty.MP_ROUGHNESS)
connect(node('Constant',-170,660,r=.19),ue.MaterialProperty.MP_SPECULAR)
edit.recompile_material(mat)
assert asset.save_loaded_asset(mat,False)
ue.log('WOODLAND: saved M_PannoniaCrown and T_PannoniaSprays')
