"""Generate the 1985 texture bundle and the optional legacy ribbon."""
from core import *
from preview import shade,get
import sys, argparse
import surfaces, ribbons, features, shapes
sys.path.insert(0,str(ROOT/'tools'))
import map_textures

SETS=(surfaces.SURFACES,ribbons.RIBBONS,shapes.SHAPES,features.FEATURES)
NAMES=['Ground surfaces','Roads and paths','Bends and junctions','Road details']
KEYS=[key for group in SETS for key in group]
assert len(set(KEYS))==72

def legacy():
    path=ART/'compatibility'/'T_MapRibbon.png'
    path.parent.mkdir(exist_ok=True)
    old=quant(map_textures.ribbon())
    # Match the simulator's linear variation convention. Exclude white paint so it
    # doesn't get baked into all road classes. Channels B and A remain unmodified.
    for channel,key in enumerate(('lane','tramline')):
        with Image.open(ART/get(key)['maps']['BaseColor']) as im:
            luma=np.asarray(im.convert('L').resize((1024,128),Image.Resampling.BOX),dtype=F)
        with Image.open(ART/get(key)['maps']['Height']) as im:
            h=np.asarray(im.resize((1024,128),Image.Resampling.BOX),dtype=F)/262.14-125
        value=luma+1.29*h
        old[:,:,channel]=quant(.5+.147*(value-value.mean())/value.std())
    Image.fromarray(old).save(path)

def material_list():
    items=[]
    for i,key in enumerate(KEYS,1):
        row=get(key)
        row['number']=i
        row['preview']=f'previews/{key}.jpg'
        row['period']='1985-10-15'
        row['confidence']='visual estimate'
        items.append(row)
    root=dict(project='SAM3D',setting='Great Hungarian Plain, October 1985',licence='Own',
              width_defaults_m={'main':9,'secondary':6.5,'track':4},
              normals='Tangent +Y. Invert green for DirectX.',height_mm='250 * sample - 125',
              orm=['ambient occlusion','roughness','metallic'],
              masks={'ribbons':['surface','paint','wetness'],'shapes':['surface','paint','wear']},
              legacy='compatibility/T_MapRibbon.png',materials=items)
    (ART/'catalogue.json').write_text(json.dumps(root,ensure_ascii=False,indent=2)+'\n',encoding='utf8')
    return items

def bake_previews(items):
    (ART/'previews').mkdir(exist_ok=True)
    for item in items:
        w,h=item['metres']
        img=shade(item['id'])
        scale=min(1100/max(w,h),img.width/w,img.height/h)
        # Keep real aspect ratios when a stored image has non-square pixels.
        img=img.resize((round(w*scale),round(h*scale)),Image.Resampling.LANCZOS)
        img.save(ART/item['preview'],quality=93,subsampling=0)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--collect',action='store_true',help='use generated maps and working metadata')
    args=parser.parse_args()
    if not args.collect:
        for key in surfaces.SURFACES:surfaces.surface(key)
        for group,mod in zip(SETS[1:],(ribbons,shapes,features)):
            for key in group:mod.build(key)
    legacy()
    bake_previews(material_list())
    print('Collected',len(KEYS),'materials.')
