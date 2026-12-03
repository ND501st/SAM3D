"""Import the night sky's star map and build the night's materials (roadmap R8, docs/LIGHT.md section 8).

Imports art/sky/T_SkyStars.png (tools/sky_textures.py) into /Game/SAM3D/Sky/T_SkyStars and builds, in /Game/SAM3D/Sky:
  M_SkyNight   the sky dome's material (ASimSkyWeatherActor's SkyDome): an IsSky material, unlit, two-sided, whose
               emissive is the sky atmosphere's own luminance for the view (SkyAtmosphereViewLuminance: by day the sky,
               at night the sky the moon lights) plus the night's own light from one HLSL node: the stars and the Milky
               Way turned by the scenario's sidereal time, dimmed by the air mass; the airglow brighter towards the
               horizon (van Rhijn); the moon's disc lit by the sun at its phase, its maria, earthshine and a faint halo.
  M_TorchLens  a torch's lens as seen (USimCrewTorchComponent): unlit, emissive = Color x Intensity.

Headless, with the editor closed (from PowerShell):
    & 'D:\\UE_5.8\\Engine\\Binaries\\Win64\\UnrealEditor-Cmd.exe' C:\\dev\\SAM3D\\unreal\\SAM3D\\SAM3D.uproject `
        -run=pythonscript -script=C:\\dev\\SAM3D\\tools\\ue_make_sky_assets.py -unattended -nullrhi
It prints "SKY ASSETS OK" at the end (in unreal/SAM3D/Saved/Logs/SAM3D.log), or "SKY ASSETS FAILED: <reason>".

M_SkyNight's parameters (the C++ sets them each second, ASimSkyWeatherActor::UpdateNight):
  EqX, EqY, EqZ   the rows of the rotation from the world (X north, Y east, Z up) to J2000 equatorial coordinates
                  (simcore::HorizonToEquatorialAt at the scenario's latitude and local sidereal time)
  MoonDir         the direction to the moon, world;  SunDir  the direction to the sun, world
  MoonParams      x the moon's angular radius (rad), y its disc's luminance when full, z earthshine (share of full),
                  w its halo's luminance
  NightParams     x the stars' gain (1: a magnitude 1 star's peak texel), y the airglow's zenith luminance, z the
                  extinction per air mass (natural log, at 550 nm), w the Milky Way's gain
  StarTex         T_SkyStars: RGB the stars (sRGB), A the Milky Way (linear), u = RA / 360 deg, v = 0 at the pole
"""
import os

try:
    import unreal
    if not hasattr(unreal, 'EditorAssetLibrary'):
        unreal = None
except ImportError:
    unreal = None

ROOT = '/Game/SAM3D/Sky'

SKY_HLSL = r'''
float3 d = normalize(Dir);
// The stars: the view turned into equatorial coordinates, looked up on the equirectangular map.
float3 e = float3(dot(EqX, d), dot(EqY, d), dot(EqZ, d));
float u = frac(atan2(e.y, e.x) * 0.15915494 + 1.0);
float v = acos(clamp(e.z, -1.0, 1.0)) * 0.31830989;
float4 sky = StarTex.SampleLevel(StarTexSampler, float2(u, v), 0);
// The air mass (Kasten and Young 1989) and the extinction, bluer light losing more.
float sh = max(d.z, 0.0);
float hdeg = degrees(asin(clamp(d.z, -1.0, 1.0)));
float airmass = 1.0 / (sh + 0.50572 * pow(max(hdeg, 0.0) + 6.07995, -1.6364));
float3 ext = exp(-NightParams.z * airmass * float3(0.75, 1.0, 1.35));
float above = saturate(d.z * 40.0 + 0.25);
float3 col = (sky.rgb * NightParams.x + sky.a * NightParams.w * float3(0.95, 0.93, 0.88)) * ext * above;
// The airglow: a thin shell 90 km up, brighter towards the horizon by the path through it (van Rhijn), faint below.
float c2 = 1.0 - sh * sh;
float vr = rsqrt(max(1.0 - 0.972 * c2, 0.03));
col += NightParams.y * vr * float3(0.80, 0.88, 1.0) * lerp(0.3, 1.0, saturate(d.z * 20.0 + 1.0));
// The moon: a sphere lit by the sun, its north the sky's (libration and the position angle of its axis ignored).
float3 m = normalize(MoonDir);
float cosA = dot(d, m);
float r = MoonParams.x;
float3 me = float3(dot(EqX, m), dot(EqY, m), dot(EqZ, m));
float3 eastE = normalize(cross(float3(0.0, 0.0, 1.0), me) + float3(1e-6, 0.0, 0.0));
float3 northE = cross(me, eastE);
float3 eastW = EqX * eastE.x + EqY * eastE.y + EqZ * eastE.z;
float3 northW = EqX * northE.x + EqY * northE.y + EqZ * northE.z;
float3 off = d - m * cosA;
float2 p = float2(dot(off, eastW), dot(off, northW)) / sin(r);
float rr = dot(p, p);
float msh = max(m.z, 0.0);
float mdeg = degrees(asin(clamp(m.z, -1.0, 1.0)));
float mair = 1.0 / (msh + 0.50572 * pow(max(mdeg, 0.0) + 6.07995, -1.6364));
float3 mext = exp(-NightParams.z * mair * float3(0.75, 1.0, 1.35)) * saturate(m.z * 40.0 + 0.5);
if (cosA > 0.0 && rr < 1.1)
{
    float edge = saturate((1.0 - sqrt(rr)) * 80.0);
    float3 n = eastW * p.x + northW * p.y - m * sqrt(saturate(1.0 - rr));
    float lit = saturate(dot(n, normalize(SunDir)));
    // The maria as seen from the north, north up and the sky's east to the left (+x): centre x, y, radius, depth.
    float4 maria[10] = {
        float4(0.50, 0.05, 0.42, 0.85),   // Oceanus Procellarum
        float4(0.30, 0.48, 0.24, 1.00),   // Mare Imbrium
        float4(-0.12, 0.42, 0.15, 0.90),  // Mare Serenitatis
        float4(-0.30, 0.13, 0.19, 0.95),  // Mare Tranquillitatis
        float4(-0.72, 0.28, 0.12, 1.00),  // Mare Crisium
        float4(-0.62, -0.10, 0.14, 0.80), // Mare Fecunditatis
        float4(-0.40, -0.28, 0.10, 0.80), // Mare Nectaris
        float4(0.18, -0.35, 0.15, 0.70),  // Mare Nubium
        float4(0.55, -0.40, 0.09, 0.80),  // Mare Humorum
        float4(0.02, 0.62, 0.14, 0.55)    // Mare Frigoris
    };
    float dark = 0.0;
    for (int i = 0; i < 10; ++i)
    {
        float2 q = (p - maria[i].xy) / maria[i].z;
        dark += maria[i].w * exp(-dot(q, q) * 1.6);
    }
    float albedo = 1.0 - 0.42 * saturate(dark);
    float limb = 0.8 + 0.2 * sqrt(saturate(1.0 - rr));
    col += MoonParams.y * albedo * limb * (lit + MoonParams.z) * edge * mext;
}
float ang = acos(clamp(cosA, -1.0, 1.0));
col += MoonParams.w * exp(-ang / (r * 5.0)) * float3(0.9, 0.93, 1.0) * mext;
return col;
'''

FAILURES = []


def fail(why):
    FAILURES.append(why)
    unreal.log_error('SKY ERROR: ' + why)


def setp(obj, name, value):
    try:
        obj.set_editor_property(name, value)
        return True
    except Exception as e:  # noqa: BLE001 - the editor raises its own types
        fail('%s.%s: %s' % (obj.get_name(), name, e))
        return False


def repo_root():
    return os.path.normpath(os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), '..', '..'))


def import_stars(repo):
    lib = unreal.EditorAssetLibrary
    f = os.path.join(repo, 'art', 'sky', 'T_SkyStars.png')
    if not os.path.exists(f):
        fail('no %s (run tools/sky_textures.py)' % f)
        return None
    t = unreal.AssetImportTask()
    t.set_editor_property('filename', f)
    t.set_editor_property('destination_path', ROOT)
    t.set_editor_property('destination_name', 'T_SkyStars')
    t.set_editor_property('replace_existing', True)
    t.set_editor_property('automated', True)
    t.set_editor_property('save', True)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    path = ROOT + '/T_SkyStars'
    tex = unreal.load_asset(path)
    if tex is None:
        fail('the import of T_SkyStars.png made no texture')
        return None
    setp(tex, 'srgb', True)
    setp(tex, 'compression_settings', unreal.TextureCompressionSettings.TC_BC7)
    setp(tex, 'lod_group', unreal.TextureGroup.TEXTUREGROUP_SKYBOX)
    setp(tex, 'never_stream', True)
    setp(tex, 'mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    setp(tex, 'address_x', unreal.TextureAddress.TA_WRAP)
    setp(tex, 'address_y', unreal.TextureAddress.TA_CLAMP)
    if not lib.save_asset(path, only_if_is_dirty=False):
        fail('could not save ' + path)
    print('made ' + path)
    return tex


def new_material(name):
    lib, mel = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
    path = ROOT + '/' + name
    if lib.does_asset_exist(path):
        m = unreal.load_asset(path)
        mel.delete_all_material_expressions(m)
    else:
        m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, ROOT, unreal.Material, unreal.MaterialFactoryNew())
    if m is None:
        fail('could not make ' + path)
    return m


def finish(m):
    lib, mel = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
    for e in mel.recompile_material(m) or []:
        fail('%s: compile: %s' % (m.get_name(), e))
    if not lib.save_asset(m.get_path_name(), only_if_is_dirty=False):
        fail('could not save ' + m.get_path_name())
    print('made ' + m.get_path_name())


def make_sky(tex):
    mel = unreal.MaterialEditingLibrary
    m = new_material('M_SkyNight')
    if m is None:
        return
    setp(m, 'material_domain', unreal.MaterialDomain.MD_SURFACE)
    setp(m, 'blend_mode', unreal.BlendMode.BLEND_OPAQUE)
    setp(m, 'shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    setp(m, 'two_sided', True)
    setp(m, 'is_sky', True)
    y = [0]

    def node(cls, x=-700):
        y[0] += 110
        n = mel.create_material_expression(m, cls, x, y[0])
        if n is None:
            fail('could not create ' + cls.__name__)
        return n

    def vector(name, value):
        n = node(unreal.MaterialExpressionVectorParameter)
        n.set_editor_property('parameter_name', name)
        n.set_editor_property('default_value', unreal.LinearColor(*value))
        return n

    def connect(src, out, dst, name):
        if not mel.connect_material_expressions(src, out, dst, name):
            fail('could not connect %s to %s' % (out or src.get_name(), name))

    custom = mel.create_material_expression(m, unreal.MaterialExpressionCustom, -300, 0)
    custom.set_editor_property('code', SKY_HLSL)
    custom.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    custom.set_editor_property('description', 'SimNightSky')
    cam = node(unreal.MaterialExpressionCameraVectorWS)
    neg = node(unreal.MaterialExpressionMultiply, -500)
    neg.set_editor_property('const_b', -1.0)
    connect(cam, '', neg, 'A')
    stars = node(unreal.MaterialExpressionTextureObjectParameter)
    stars.set_editor_property('parameter_name', 'StarTex')
    if tex is not None:
        stars.set_editor_property('texture', tex)
    sources = [
        ('Dir', neg),
        ('StarTex', stars),
        ('EqX', vector('EqX', (-0.73, 0.0, 0.68, 0.0))),
        ('EqY', vector('EqY', (0.0, 1.0, 0.0, 0.0))),
        ('EqZ', vector('EqZ', (0.68, 0.0, 0.73, 0.0))),
        ('MoonDir', vector('MoonDir', (0.0, 0.0, -1.0, 0.0))),
        ('SunDir', vector('SunDir', (0.0, 0.0, -1.0, 0.0))),
        ('MoonParams', vector('MoonParams', (0.00454, 0.3, 0.002, 0.0))),
        ('NightParams', vector('NightParams', (0.25, 0.0005, 0.2, 0.0015))),
    ]
    inputs = []
    for name, _ in sources:
        ci = unreal.CustomInput()
        ci.set_editor_property('input_name', name)
        inputs.append(ci)
    custom.set_editor_property('inputs', inputs)
    for name, src in sources:
        if isinstance(src, unreal.MaterialExpressionVectorParameter) and name in ('MoonParams', 'NightParams'):
            # All four: the RGBA output where the engine has one, else the RGB with the A appended.
            if not mel.connect_material_expressions(src, 'RGBA', custom, name):
                both = node(unreal.MaterialExpressionAppendVector, -500)
                connect(src, '', both, 'A')
                connect(src, 'A', both, 'B')
                connect(both, '', custom, name)
        else:
            connect(src, '', custom, name)
    atmo = mel.create_material_expression(m, unreal.MaterialExpressionSkyAtmosphereViewLuminance, -300, -200)
    add = mel.create_material_expression(m, unreal.MaterialExpressionAdd, -100, 0)
    connect(atmo, '', add, 'A')
    connect(custom, '', add, 'B')
    if not mel.connect_material_property(add, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        fail('M_SkyNight: could not connect the emissive colour')
    finish(m)


def make_lens():
    mel = unreal.MaterialEditingLibrary
    m = new_material('M_TorchLens')
    if m is None:
        return
    setp(m, 'blend_mode', unreal.BlendMode.BLEND_OPAQUE)
    setp(m, 'shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    colour = mel.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -500, 0)
    colour.set_editor_property('parameter_name', 'Color')
    colour.set_editor_property('default_value', unreal.LinearColor(0.25, 0.45, 1.0, 1.0))
    gain = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -500, 200)
    gain.set_editor_property('parameter_name', 'Intensity')
    gain.set_editor_property('default_value', 1.0)
    mul = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -250, 0)
    if not (mel.connect_material_expressions(colour, '', mul, 'A') and mel.connect_material_expressions(gain, '', mul, 'B')):
        fail('M_TorchLens: could not connect its nodes')
    if not mel.connect_material_property(mul, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        fail('M_TorchLens: could not connect the emissive colour')
    finish(m)


def main():
    repo = repo_root()
    print('Sky assets from ' + repo)
    tex = None
    try:
        tex = import_stars(repo)
    except Exception as e:  # noqa: BLE001
        fail('import_stars: %s' % e)
    for make, args in ((make_sky, (tex,)), (make_lens, ())):
        try:
            make(*args)
        except Exception as e:  # noqa: BLE001
            fail('%s: %s' % (make.__name__, e))
    for path in (ROOT + '/T_SkyStars', ROOT + '/M_SkyNight', ROOT + '/M_TorchLens'):
        if not unreal.EditorAssetLibrary.does_asset_exist(path):
            fail('missing afterwards: ' + path)
    if FAILURES:
        unreal.log_error('SKY ASSETS FAILED: %d problem(s); first: %s' % (len(FAILURES), FAILURES[0]))
    else:
        print('SKY ASSETS OK')


if unreal is not None:
    main()
