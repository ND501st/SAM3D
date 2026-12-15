"""Build UE's water and exposed bank materials for the Pannonian rivers."""
import unreal as u

DEST = "/Game/PannoniaScenery"
LIB = u.EditorAssetLibrary
MEL = u.MaterialEditingLibrary
TOOLS = u.AssetToolsHelpers.get_asset_tools()

# Inputs are world-space metres in the plane, river tangent (north, east),
# distance from the wetted edge and a hydraulic/shore classification.
COMMON = """
struct ReachNoise
{
    float Hash(float2 p)
    {
        float3 q = frac(p.xyx * float3(.1031,.1030,.0973));
        q += dot(q,q.yzx + 33.33);
        return frac((q.x + q.y) * q.z);
    }
    float N(float2 p)
    {
        float2 i=floor(p), f=frac(p);
        f = f*f*(3.-2.*f);
        return lerp(lerp(Hash(i),Hash(i+float2(1,0)),f.x),
                    lerp(Hash(i+float2(0,1)),Hash(i+1.),f.x),f.y);
    }
} R;
float2 p=LocationCm.xy*.01;
float pixel=max(length(ddx(p)),length(ddy(p)));
float grain=1.-smoothstep(.18,1.45,pixel);
float2 flow=normalize(DirectionXY + float2(0.00001,0.00001));
float2 side=float2(-flow.y,flow.x);
float dist=max(0.,Profile.x);
float broad=R.N(p*.019);
float drift=R.N(p*.078 + 2.9*broad);
float fine=lerp(.5,R.N(p*1.74),grain);
"""

WATER = """
// A pair of staggered time windows advects ripples down the local reach.
// Blending between them avoids a moving seam across a bend or time reset.
float current=saturate(Profile.y);
float tick=ClockSeconds*.095;
float a=frac(tick), b=frac(tick+.5);
float2 velocity=flow*(.34+current*6.1)+float2(.9,-.36);
float2 u=p-velocity*(a-.5), v=p-velocity*(b-.5);
float mixAB=abs(a*2.-1.);
float small=1.-smoothstep(.045,.40,pixel);
float2 chop=float2(0.,0.);
float streak=0.;
[unroll] for(int j=0;j<2;j++)
{
    float2 q=j==0 ? u : v;
    float w=j==0 ? 1.-mixAB : mixAB;
    float2 warp=float2(R.N(q*.31),R.N(q*.47+12.3))-.5;
    q+=.46*warp;
    float2 waves=q+0.14*float2(-q.y,q.x);
    float2 slopes=float2(R.N(waves*float2(.82,1.58)),R.N(waves*float2(1.76,.71)+24.))-.5;
    float2 capillary=float2(R.N(q*float2(2.4,5.8)),R.N(q*float2(4.8,2.9)+7.1))-.5;
    chop+=w*(warp*.035+slopes*grain*.15+capillary*small*.16);
    streak+=w*R.N(q*.17+warp*.8);
}
float shoal=1.-smoothstep(.35,3.4+5.5*broad,dist);
float3 deep=lerp(float3(.021,.060,.057),float3(.052,.092,.084),saturate(.56*broad+.44*drift));
float3 silt=lerp(float3(.079,.091,.047),float3(.114,.117,.079),fine);
float3 tint=lerp(deep,silt,shoal*.81);
float froth=(1.-smoothstep(.06,.84,dist))*smoothstep(.57,.91,streak+.28*(fine-.5));
tint*=.82+.23*streak+.13*drift;
NormalOut=normalize(float3(chop*(.63+current*.65),1.));
RoughOut=.16+.105*drift+.14*shoal+.04*(1.-grain);
return lerp(tint,float3(.30,.32,.27),froth*.42);
"""

BANK = """
// Inner bars warm and dry further from the water. Steep outside banks
// expose darker gravel and fractured stone among the damp grass.
float damp=1.-smoothstep(.2,1.35+1.8*drift,dist);
float stone=saturate(Profile.y);
float rim=saturate(Profile.x*.17 + .67*(drift-.5) + .31*(fine-.5));
// Scatter gravel in broken seams along the high-water mark. Avoid
// regular cell centres that become a dotted grid from grazing angles.
float2 wash=p+float2(drift,broad)*1.8;
float chip=R.N(wash*float2(7.7,11.1)+2.4*fine);
float coarse=R.N(wash*3.2+6.8);
float bed=smoothstep(.29,.75,drift*.47+fine*.34+coarse*.28);
float pebble=grain*bed*smoothstep(.46,.82,.64*chip+.36*coarse);
rim=saturate(rim+.38*(coarse-.5)+.35*(drift-.5));
float3 mud=lerp(float3(.085,.069,.045),float3(.248,.201,.129),.18+.82*drift);
float3 shale=lerp(float3(.082,.080,.065),float3(.29,.27,.235),.7*fine+.30*broad);
float3 surface=lerp(mud,shale,saturate(.91*stone+.28*pebble));
float3 weeds=lerp(float3(.043,.056,.022),float3(.142,.141,.049),.5*broad+.5*fine);
surface=lerp(surface,weeds,smoothstep(.33,.85,rim+.15*broad)*(1.-stone*.58));
surface*=1.+.43*(fine-.5)+.27*(coarse-.5)*grain+.38*pebble;
NormalOut=normalize(float3((fine-.5)*.33,(pebble-.1)*.25,1.));
RoughOut=.89-.54*damp;
return surface*(1.-.58*damp);
"""


def compile_material(name, shader, animated):
    path=DEST+"/"+name
    if LIB.does_asset_exist(path):
        mat=LIB.load_asset(path)
        MEL.delete_all_material_expressions(mat)
    else:
        mat=TOOLS.create_asset(name,DEST,u.Material,u.MaterialFactoryNew())
    mat.set_editor_property("two_sided",True)
    mat.set_editor_property("tangent_space_normal",False)
    def node(cls, **settings):
        obj=MEL.create_material_expression(mat,cls,-620,0)
        for k,value in settings.items():
            obj.set_editor_property(k,value)
        return obj
    sources={"LocationCm":node(u.MaterialExpressionWorldPosition),
             "DirectionXY":node(u.MaterialExpressionTextureCoordinate,coordinate_index=0),
             "Profile":node(u.MaterialExpressionTextureCoordinate,coordinate_index=1)}
    if animated:
        sources["ClockSeconds"]=node(u.MaterialExpressionTime)
        # Use UE's volume integration on the existing river mesh. These are
        # art-directed inverse-centimetre coefficients for suspended silt.
        model=next(getattr(u.MaterialShadingModel,k) for k in dir(u.MaterialShadingModel)
                   if k.replace("_","").upper()=="MSMSINGLELAYERWATER")
        mat.set_editor_property("shading_model",model)
        water=node(u.MaterialExpressionSingleLayerWaterMaterialOutput)
        values=[("ScatteringCoefficients",(.00135,.00255,.0018)),
                ("AbsorptionCoefficients",(.0104,.0064,.0082)),
                ("PhaseG",.18),("ColorScaleBehindWater",(.90,.94,.86))]
        for pin,val in values:
            value=node(u.MaterialExpressionConstant3Vector,constant=u.LinearColor(*val,1.)) if isinstance(val,tuple) else node(u.MaterialExpressionConstant,r=val)
            if not MEL.connect_material_expressions(value,"",water,pin):
                raise RuntimeError("Single Layer Water input "+pin)
        if not MEL.connect_material_property(node(u.MaterialExpressionConstant,r=.17),"",u.MaterialProperty.MP_OPACITY):
            raise RuntimeError("Single Layer Water opacity")
        u.log("REACH: "+str(model))
    custom=node(u.MaterialExpressionCustom,code=COMMON+shader,output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
    ins=[]
    for key in sources:
        inp=u.CustomInput()
        inp.set_editor_property("input_name",key)
        ins.append(inp)
    custom.set_editor_property("inputs",ins)
    outs=[]
    for key,output in (("NormalOut",u.CustomMaterialOutputType.CMOT_FLOAT3),
                       ("RoughOut",u.CustomMaterialOutputType.CMOT_FLOAT1)):
        o=u.CustomOutput()
        o.set_editor_property("output_name",key)
        o.set_editor_property("output_type",output)
        outs.append(o)
    custom.set_editor_property("additional_outputs",outs)
    for key,src in sources.items():
        if not MEL.connect_material_expressions(src,"",custom,key):
            raise RuntimeError(key)
    for name_,property_ in (("",u.MaterialProperty.MP_BASE_COLOR),("NormalOut",u.MaterialProperty.MP_NORMAL),
                            ("RoughOut",u.MaterialProperty.MP_ROUGHNESS)):
        if not MEL.connect_material_property(custom,name_,property_):
            raise RuntimeError(name_)
    MEL.layout_material_expressions(mat)
    MEL.recompile_material(mat)
    if not LIB.save_loaded_asset(mat,False):
        raise RuntimeError(path)
    u.log("REACH: saved "+path)


LIB.make_directory(DEST)
compile_material("M_RiverReach",WATER,True)
compile_material("M_RiverBank",BANK,False)
