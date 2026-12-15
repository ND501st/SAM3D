"""Typeset review sheets from the Blender renders, with optional local font paths."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import json
import os

ART = Path(__file__).resolve().parents[3] / 'art/pannonia-props'
MODELS = json.loads((ART / 'catalogue.json').read_text(encoding='utf-8'))['models']
PAPER, INK, ACCENT, MUTED = '#f5f2ea', '#233330', '#ae4724', '#51615c'


def font(size, bold=False, serif=False):
    family = 'serif' if serif else 'bold' if bold else 'regular'
    default = {'serif': 'Georgia.ttf', 'bold': 'Arial Bold.ttf', 'regular': 'Arial.ttf'}
    local = Path('/System/Library/Fonts/Supplemental') / default[family]
    fallback = 'DejaVuSerif.ttf' if serif else ('DejaVuSans-Bold.ttf' if bold else 'DejaVuSans.ttf')
    return ImageFont.truetype(os.getenv('PN_' + family.upper(), str(local) if local.exists() else fallback), size)


import sys
from base64 import b64encode
from io import BytesIO
GROUPS=json.loads((ART/'catalogue.json').read_text(encoding='utf8'))['groups']
def heading(pen,w,name,line):
    pen.rectangle((64,44,115,56),fill=ACCENT)
    pen.text((132,50),'SAM3D     /     SCENERY     /     1985',font=font(23,True),fill=ACCENT,anchor='lm')
    pen.text((w-64,50),line,font=font(23,True),fill=MUTED,anchor='rm')
    pen.text((60,166),'Pannonia',font=font(97,serif=True),fill=INK,anchor='ls')
    pen.text((w-64,163),name,font=font(63,serif=True),fill=INK,anchor='rs')
    pen.line((64,202,w-64,202),fill=INK,width=3)
def thumb(m,w,h):
    with Image.open(ART/'renders'/(m['id']+'.png')) as im:
        return im.convert('RGB').resize((w,h),Image.Resampling.LANCZOS)
def tag(p,x,y,m,w,sz):
    p.text((x,y),f"{m['number']:03}",font=font(sz-2,True),fill=ACCENT,anchor='ls')
    f=font(sz,True)
    while f.getlength(m['title'])>w-2.44*sz:
        f=font(f.size-1,True)
    p.text((x+2.44*sz,y),m['title'],font=f,fill=INK,anchor='ls')
def sheet(key):
    w,h=2776,2330
    img=Image.new('RGB',(w,h),PAPER)
    p=ImageDraw.Draw(img)
    heading(p,w,GROUPS[key],'20 OBJECTS     /     OVERALL DIMENSIONS IN METRES')
    models=[m for m in MODELS if m['category']==key]
    assert len(models)==20
    for j,m in enumerate(models):
        x,y=64+j%5*534,235+j//5*504
        img.paste(thumb(m,512,410),(x,y))
        tag(p,x,y+447,m,512,27)
        dims=' × '.join(f'{d:.2f}' for d in m['size_m'])
        p.text((x+66,y+478),dims+' m     /     '+f"{m['triangles']:,} tris",font=font(21),fill=MUTED,anchor='ls')
    p.line((64,h-68,w-64,h-68),fill=INK,width=2)
    p.text((64,h-38),'PANNONIA    /    200 OBJECTS',font=font(21,True),fill=ACCENT,anchor='lm')
    p.text((w-64,h-38),'X × Y × height     /     Individual views scaled to fit',font=font(21),fill=MUTED,anchor='rm')
    img.save(ART/'sheets'/(key+'.jpg'),quality=94,subsampling=0)
def overview():
    w,h=5136,4578
    img=Image.new('RGB',(w,h),PAPER)
    p=ImageDraw.Draw(img)
    heading(p,w,'200 scenery objects','10 COLLECTIONS     /     20 OBJECTS EACH')
    for k,(key,name) in enumerate(GROUPS.items()):
        x,y=64+k%2*2528,238+k//2*860
        p.line((x,y+5,x+2478,y+5),fill=MUTED,width=2)
        p.text((x,y+55),name.upper(),font=font(33,True),fill=INK,anchor='ls')
        for j,m in enumerate(m for m in MODELS if m['category']==key):
            a,b=x+j%10*249,y+81+j//10*377
            img.paste(thumb(m,237,190),(a,b+51))
            p.text((a,b+280),f"{m['number']:03}",font=font(24,True),fill=ACCENT,anchor='ls')
            f=font(23,True)
            while f.getlength(m['title'])>236:f=font(f.size-1,True)
            p.text((a,b+320),m['title'],font=f,fill=INK,anchor='ls')
    img.save(ART/'Objects.jpg',quality=93,subsampling=0)
def index():
    entries=[]
    for m in MODELS:
        buf=BytesIO()
        thumb(m,500,400).save(buf,format='JPEG',quality=90)
        entries.append(dict(m,thumb=b64encode(buf.getvalue()).decode('ascii')))
    text=Path(__file__).with_name('catalogue.html').read_text(encoding='utf8')
    text=text.replace('/*MODELS*/',json.dumps(entries,ensure_ascii=False)).replace('/*GROUPS*/',json.dumps({'all':'All',**GROUPS}))
    (ART/'index.html').write_text(text,encoding='utf8')
if __name__=='__main__':
    (ART/'sheets').mkdir(exist_ok=True)
    for key in sys.argv[1:] or GROUPS: sheet(key)
    if len(sys.argv)==1:
        overview()
        index()
