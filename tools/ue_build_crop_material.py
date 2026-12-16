"""Makes M_SimMapCrop (roadmap L5, docs/scenery/TERRAIN_ROADMAP.md A.3.6-A.3.7): the standing crops' blocks
(simcore/scenery/standing_crops.hpp, ASimMapActor::BuildCrops) drawn as plants, and dithered away near the camera so the
crop's plants (the clutter ring's maize cards, data/scenery/clutter.json) stand in their place. Run in the editor's Python:

    UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript ^
        -script="<repo>/tools/ue_build_crop_material.py" -unattended -nullrhi

The block's UVs (StandingCrops::BlockMesh with uvs): on a wall, metres along it and the height as a share of the stand; on
the top, metres along the field's rows and across them. The walls are drawn as plants, each 23 cm slot of a face a plant
with its own tone, a stalk and a dark gap where the rows go in, darker at the foot; their top is cut ragged (each plant's
own height, 0.86-1.06 of the stand) over the top, which lies under the fringe; the top is drawn in the rows, 75 cm apart.
Masked: the opacity is that ragged cut times the dither of saturate((effective distance - FadeFromCm) / (FadeToCm -
FadeFromCm)), so the block is gone within FadeFromCm and whole beyond FadeToCm. The map actor sets both from clutter.json's
crop_fade_m on a dynamic instance. Without this material the blocks are drawn whole in the plain vertex colour material.
"""
import unreal

MATERIAL_DIR = '/Game/SAM3D/Map'
MATERIAL = 'M_SimMapCrop'

PLANT_SLOT = r'''
// Vary plant spacing and lean along the edge without a seam at 230 m.
float phase=UV.x/.23;
float bend=.32*sin(phase*.56548668)+.24*sin(phase*1.13097336);
phase+=bend+.15*sin(UV.y*4.5+phase*.62831853);
float slot=floor(phase);
'''

TONE = r'''
float wall = 1.0 - saturate(abs(N.z) * 2.0 - 0.5);
''' + PLANT_SLOT + r'''
float r1 = frac(sin(slot * 12.9898) * 43758.5453);
float r2 = frac(sin(slot * 78.233) * 43758.5453);
float x=frac(phase)-.5;
float h = UV.y;
float stalk = 1.0 - smoothstep(0.05, 0.10, abs(x - (r2 - 0.5) * 0.4));
float leafy = 0.5 + 0.5 * sin(h * 23.0 + r1 * 6.2832 + UV.x * 3.1);
float low = smoothstep(-0.05, 0.5, h);
float wallTone = lerp(.27, .92, low) * (.64 + .49*r1) * (.71+.44*leafy) * (.91+.34*stalk);
float gap = smoothstep(0.28, 0.48, abs(x)) * (0.3 + 0.45 * (1.0 - low));
// Leaves and stalks from the next row occupy the spaces in the first.
// Break up the silhouette without cutting full-height regular slits.
float back=UV.x*8.2+.36*sin(h*4.6+UV.x*.9)+.27*sin(UV.x*3.71);
float flank=abs(frac(back)-.5);
float rearLeaf=sin(21.*h+3.2*back+sin(13.*h-5.*back));
float second=lerp(.19,.66,low)*(.81+.26*rearLeaf+.31*(1.-smoothstep(.02,.16,flank)));
float fold=saturate(.54+2.*(abs(x)-.39)+.34*sin(h*27.+8.*x+r1*6.28));
wallTone=lerp(wallTone*(1.-.42*gap),second,fold);
// Afar a pixel spans many plants: their average, not a shimmer.
float wallDetail = saturate(1.0 - fwidth(UV.x) / 0.15);
wallTone = lerp(lerp(0.5, 0.95, low) * 0.85, wallTone, wallDetail);
// The top UV is in metres along and across the rows. Its origin wraps
// every 225 m. Periodic noise keeps the offsets continuous between cells.
struct FPlanting {
    float H(float2 i,float2 repeat) {
        i -= repeat*floor(i/repeat);
        float3 p=frac(float3(i.xyx)*float3(.1031,.1030,.0973));
        p+=dot(p,p.yzx+33.33);
        return frac((p.x+p.y)*p.z);
    }
    float Noise(float2 coord,float2 repeat) {
        float2 p=coord*repeat/225.;
        float2 i=floor(p),f=frac(p);
        f=f*f*(3.-2.*f);
        return lerp(lerp(H(i,repeat),H(i+float2(1,0),repeat),f.x),
                    lerp(H(i+float2(0,1),repeat),H(i+1.,repeat),f.x),f.y);
    }
};
FPlanting G;
float2 footprint=fwidth(UV);
float detail=1.-smoothstep(.55,2.5,max(footprint.x,footprint.y));
// A stand varies over a whole slope, not once per wrapped parcel UV.
// Put lodging and moisture in world space. The planted rows stay in UV.
float2 site=WorldCm.xy*.01;
float wet=G.Noise(site*.38,float2(5.,8.));
float growth=G.Noise(UV,float2(6.,9.))*.58 + .42*wet;
float fallen=smoothstep(.58,.86,.55*wet+.45*G.Noise(site*.63,float2(13.,19.)));
float stems=G.Noise(UV,float2(94.,137.));
float windrow=G.Noise(UV,float2(13.,66.));
float across=UV.y+.28*(growth-.5)+.067*(stems-.5);
float row=cos(across*6.283185/.75)*(1.-smoothstep(.17,.64,footprint.y));
// Paired tractor wheels across a selection of the longer passes.
float lane=abs(frac(across/18.75+.5)-.5)*18.75;
float blur=min(.60,footprint.y*.6);
float tracks=1.-smoothstep(.09,.28+blur,abs(lane-.81));
tracks*=saturate(.25+.95*growth)*(.19/(.19+blur))*(1.-smoothstep(.55,2.,footprint.y));
// Tassels break up the bright, flat strip on oblique approaches.
// Filter the fine scale out before a pixel spans several rows.
float tips=1.-smoothstep(.075,.39,max(footprint.y,.49*footprint.x));
float panicle=G.Noise(UV,float2(307.,721.))-.5;
float flecks=(G.Noise(UV,float2(949.,1327.))-.5)*tips;
float tufts=(.68+.32*row)*tips*panicle+.64*flecks;
float topTone=(.355+.24*(growth-.5)+.21*(windrow-.5)+detail*.33*(stems-.5)+.39*tufts);
topTone*=1.+.135*row-.48*tracks-.23*fallen+.18*(wet-.5);
// The height signal is already filtered for the current footprint.
// Resolve a world-space gradient on the top only. No extra geometry,
// moving shadows or displacement at neighbouring tile boundaries.
float z=.055*tufts+.23*growth+.085*windrow+detail*.12*stems+.027*row-.085*tracks-.18*fallen;
float2 dx=ddx(site), dy=ddy(site);
float area=dx.x*dy.y-dy.x*dx.y;
float2 slope=float2(ddy(site.y)*ddx(z)-ddx(site.y)*ddy(z),
                    ddx(site.x)*ddy(z)-ddy(site.x)*ddx(z))*sign(area)/max(.00001,abs(area));
// Tip the normals of the edge leaves up, so the gaps do not read as a
// dark vertical fence beneath the bright tops.
NormalOut=normalize(N+float3(0.,0.,.52*wall)-float3(clamp(slope,-.39,.39),0.)*(1.-wall));
float3 ripened=lerp(float3(.83,.86,.68),float3(1.1,1.,.79),saturate(growth+.32*stems));
return C*lerp(topTone*ripened,wallTone*.77,wall);

'''

RAGGED = r'''
if (abs(N.z) > 0.5) return Fade;
''' + PLANT_SLOT + r'''
float r1 = frac(sin(slot * 12.9898) * 43758.5453);
float r3 = frac(sin(slot * 39.425) * 43758.5453);
float x=frac(phase)-.5;
float edge = 0.86 + 0.20 * r1 - 0.10 * abs(x) * (1.0 + r3) + 0.025 * sin(UV.x * 41.0 + r3 * 6.2832);
// A porous fringe where real stalks meet the far surface. The mask
// closes beyond the transition to preserve the distant silhouette.
float stem=abs(x-.14*sin(5.*UV.y+6.28*r3));
float frond=sin(31.*UV.y+3.*x+6.28*r1);
float fringe=1.-smoothstep(.10,.32,UV.y)+smoothstep(.67,.94,UV.y);
float opening=(1.-smoothstep(4100.,7600.,Dist))*(.08+.13*r3-.16*frond)*fringe;
return (UV.y < edge && stem <= .64-opening ? 1.0 : 0.0) * Fade;
'''


def custom(lib, mat, code, inputs, out_type, x, y):
    node = lib.create_material_expression(mat, unreal.MaterialExpressionCustom, x, y)
    node.set_editor_property('code', code)
    node.set_editor_property('output_type', out_type)
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', name)
        pins.append(pin)
    node.set_editor_property('inputs', pins)
    return node


def build():
    path = MATERIAL_DIR + '/' + MATERIAL
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        mat = unreal.EditorAssetLibrary.load_asset(path)
        unreal.MaterialEditingLibrary.delete_all_material_expressions(mat)
    else:
        tools = unreal.AssetToolsHelpers.get_asset_tools()
        mat = tools.create_asset(MATERIAL, MATERIAL_DIR, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property('opacity_mask_clip_value', 0.5)
    lib = unreal.MaterialEditingLibrary
    vc = lib.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -900, -300)
    uv = lib.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -900, -150)
    nrm = lib.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -900, -50)
    cam = lib.create_material_expression(mat, unreal.MaterialExpressionCameraPositionWS, -1200, 100)
    world = lib.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1200, 250)
    dist = lib.create_material_expression(mat, unreal.MaterialExpressionDistance, -1000, 150)
    lib.connect_material_expressions(cam, '', dist, 'A')
    lib.connect_material_expressions(world, '', dist, 'B')
    # Individual plants are scattered in a horizontal disk. Carry that
    # footprint into oblique views, reverting to blocks at altitude.
    metric = custom(lib, mat, 'return max(length(Eye.xy-Rest.xy), .74*RangeCm);',
                    ['Eye','Rest','RangeCm'], unreal.CustomMaterialOutputType.CMOT_FLOAT1, -870, -40)
    for src, pin in ((cam,'Eye'),(world,'Rest'),(dist,'RangeCm')):
        assert lib.connect_material_expressions(src, '', metric, pin)
    fade_from = lib.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -1000, 350)
    fade_from.set_editor_property('parameter_name', 'FadeFromCm')
    fade_from.set_editor_property('default_value', 3100.0)
    fade_to = lib.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -1000, 500)
    fade_to.set_editor_property('parameter_name', 'FadeToCm')
    fade_to.set_editor_property('default_value', 4900.0)
    over = lib.create_material_expression(mat, unreal.MaterialExpressionSubtract, -800, 200)
    lib.connect_material_expressions(metric, '', over, 'A')
    lib.connect_material_expressions(fade_from, '', over, 'B')
    span = lib.create_material_expression(mat, unreal.MaterialExpressionSubtract, -800, 450)
    lib.connect_material_expressions(fade_to, '', span, 'A')
    lib.connect_material_expressions(fade_from, '', span, 'B')
    share = lib.create_material_expression(mat, unreal.MaterialExpressionDivide, -600, 300)
    lib.connect_material_expressions(over, '', share, 'A')
    lib.connect_material_expressions(span, '', share, 'B')
    sat = lib.create_material_expression(mat, unreal.MaterialExpressionSaturate, -450, 300)
    lib.connect_material_expressions(share, '', sat, '')
    # Break the circular transition into patches anchored to world space.
    # Both ends stay exact, including the all-surface fallback with no ring.
    feather=custom(lib,mat,'''
float2 m=PositionCm.xy*.01;
float t=saturate(Share);
// Keep the top and outer row on exactly the same fade. Delaying the
// face exposes the shadow under the top on low aerial approaches.
float variation=sin(.83*m.x+.48*m.y)*sin(1.32*m.y-.23*m.x);
return smoothstep(0.,1.,t+.33*t*(1.-t)*variation);
''', ['PositionCm','Share'],unreal.CustomMaterialOutputType.CMOT_FLOAT1,-430,580)
    assert lib.connect_material_expressions(world,'',feather,'PositionCm')
    assert lib.connect_material_expressions(sat,'',feather,'Share')
    dither = lib.create_material_expression(mat, unreal.MaterialExpressionMaterialFunctionCall, -300, 300)
    func = unreal.load_asset('/Engine/Functions/Engine_MaterialFunctions02/Utility/DitherTemporalAA.DitherTemporalAA')
    if func is None:
        raise RuntimeError('no DitherTemporalAA material function')
    dither.set_editor_property('material_function', func)
    if not lib.connect_material_expressions(feather, '', dither, 'Alpha Threshold'):
        raise RuntimeError('the fade did not connect to DitherTemporalAA')
    tone = custom(lib, mat, TONE, ['UV', 'N', 'C', 'WorldCm'], unreal.CustomMaterialOutputType.CMOT_FLOAT3, -300, -200)
    mat.set_editor_property('tangent_space_normal', False)
    normal=unreal.CustomOutput()
    normal.set_editor_property('output_name','NormalOut')
    normal.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    tone.set_editor_property('additional_outputs',[normal])
    for src, pin in ((uv, 'UV'), (nrm, 'N'), (vc, 'C'), (world, 'WorldCm')):
        if not lib.connect_material_expressions(src, '', tone, pin):
            raise RuntimeError('the tone did not take ' + pin)
    ragged = custom(lib, mat, RAGGED, ['UV', 'N', 'Fade', 'Dist'], unreal.CustomMaterialOutputType.CMOT_FLOAT1, -100, 300)
    for src, pin in ((uv, 'UV'), (nrm, 'N'), (dither, 'Fade'), (dist, 'Dist')):
        if not lib.connect_material_expressions(src, '', ragged, pin):
            raise RuntimeError('the ragged top did not take ' + pin)
    rough = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 0)
    rough.set_editor_property('r', 0.95)
    assert lib.connect_material_property(tone, '', unreal.MaterialProperty.MP_BASE_COLOR)
    assert lib.connect_material_property(tone, 'NormalOut', unreal.MaterialProperty.MP_NORMAL)
    lib.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
    spec = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -310, 90)
    spec.set_editor_property('r', .11)
    lib.connect_material_property(spec, '', unreal.MaterialProperty.MP_SPECULAR)
    lib.connect_material_property(ragged, '', unreal.MaterialProperty.MP_OPACITY_MASK)
    lib.recompile_material(mat)
    if lib.get_material_property_input_node(mat, unreal.MaterialProperty.MP_OPACITY_MASK) is None:
        raise RuntimeError('the fade did not connect to the opacity mask')
    assert unreal.EditorAssetLibrary.save_loaded_asset(mat, False)
    unreal.log('CROP MATERIAL: %s' % path)


build()
