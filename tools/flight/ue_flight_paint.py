"""Build the aircraft paint material in the Unreal Python editor commandlet."""
import pathlib
import unreal as ue

lib = ue.MaterialEditingLibrary
assets = ue.EditorAssetLibrary
folder = '/Game/SAM3D/Vehicles'
name = 'M_FlightPaint'
dest = folder + '/' + name
if assets.does_asset_exist(dest):
    material = assets.load_asset(dest)
    lib.delete_all_material_expressions(material)
else:
    material = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, ue.Material, ue.MaterialFactoryNew())
material.set_editor_property('two_sided', True)


def node(cls, x, y, **kwargs):
    expr = lib.create_material_expression(material, cls, x, y)
    for k, value in kwargs.items():
        expr.set_editor_property(k, value)
    return expr


def wire(src, dst, pin):
    if not lib.connect_material_expressions(src, '', dst, pin):
        raise RuntimeError('Connection failed ' + pin)


def enum(cls, suffix):
    return getattr(cls, min((k for k in dir(cls) if k.upper().split('_')[-1] == suffix), key=len))


space = ue.MaterialPositionTransformSource
world = node(ue.MaterialExpressionWorldPosition, -1250, -800)
local = node(ue.MaterialExpressionTransformPosition, -850, -800,
             transform_source_type=enum(space, 'WORLD'), transform_type=enum(space, 'LOCAL'))
wire(world, local, '')
nodes = {'LocalPos': local,
         'Original': node(ue.MaterialExpressionTextureObjectParameter, -850, -530,
                          parameter_name='Original', texture=assets.load_asset('/Engine/EngineResources/WhiteSquareTexture')),
         'UV': node(ue.MaterialExpressionTextureCoordinate, -850, -250)}
for i, (key, tint) in enumerate({
        'LightTint': (.19,.22,.15), 'DarkTint': (.08,.10,.065),
        'Accent': (.24,.17,.11), 'Belly': (.33,.43,.48),
        'Profile': (1,1,8), 'Badge': (-3.0,0,.43), 'Wing': (-2,3,.5), 'Detail': (0,.91,0)}.items()):
    nodes[key] = node(ue.MaterialExpressionVectorParameter, -850, 230*i,
                      parameter_name=key, default_value=ue.LinearColor(*tint,1.0))
pins = []
for key in nodes:
    inp = ue.CustomInput()
    inp.set_editor_property('input_name', key)
    pins.append(inp)
code = pathlib.Path(__file__).with_name('FlightPaint.ush').read_text(encoding='utf8')
shader = node(ue.MaterialExpressionCustom, -370, -320, inputs=pins, code=code,
              output_type=enum(ue.CustomMaterialOutputType, 'FLOAT3'), description='Airframe paint and unit markings')
for key, value in nodes.items():
    wire(value, shader, key)
assert lib.connect_material_property(shader, '', ue.MaterialProperty.MP_BASE_COLOR)
roughness = node(ue.MaterialExpressionConstant, -270, 315, r=.67)
assert lib.connect_material_property(roughness, '', ue.MaterialProperty.MP_ROUGHNESS)
lib.recompile_material(material)
assert assets.save_loaded_asset(material, only_if_is_dirty=False)
ue.log('FLIGHT MATERIAL SAVED ' + dest)
