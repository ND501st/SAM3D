"""Run in Unreal's Python commandlet to refresh the storm ribbon material."""
import unreal as u

assets = u.EditorAssetLibrary
edit = u.MaterialEditingLibrary
folder = '/Game/PannoniaGround'
name = 'M_SimStorm'
path = folder + '/' + name
if assets.does_asset_exist(path):
    mat = assets.load_asset(path)
    edit.delete_all_material_expressions(mat)
else:
    assets.make_directory(folder)
    mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, u.Material, u.MaterialFactoryNew())
mat.set_editor_property('blend_mode', u.BlendMode.BLEND_TRANSLUCENT)
mat.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property('two_sided', True)
color = edit.create_material_expression(mat, u.MaterialExpressionVertexColor, -380, 0)
if not edit.connect_material_property(color, '', u.MaterialProperty.MP_EMISSIVE_COLOR):
    raise RuntimeError('Storm ribbon colour')
if not edit.connect_material_property(color, 'A', u.MaterialProperty.MP_OPACITY):
    raise RuntimeError('Storm ribbon transparency')
edit.recompile_material(mat)
if not assets.save_loaded_asset(mat, False):
    raise RuntimeError(path)
u.log('STORM: saved ' + path)
