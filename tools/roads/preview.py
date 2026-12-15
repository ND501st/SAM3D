"""Inspection images computed from the exported material channels."""
from core import *
from PIL import ImageFont
import sys
def get(key):
    return json.loads((OUT/(key+'.json')).read_text(encoding='utf8'))
def shade(key):
    item=get(key)
    def read(kind):
        with Image.open(ART/item['maps'][kind]) as im:return np.array(im)
    color=read('BaseColor')
    n=read('NormalGL').astype(F)/127.5-1
    orm=read('ORM').astype(F)/255
    ao,rough,metal=orm.transpose(2,0,1)
    light=sat(-.546*n[:,:,0]+.571*n[:,:,1]+.614*n[:,:,2])
    glint=sat(-.214*n[:,:,0]+.319*n[:,:,1]+.922*n[:,:,2])**(11+83*(1-rough))
    level=(.43+light*1.11)*ao
    c=tone(color[:,:,:3])*(level[...,None]**.55)
    c+=rgb([84,98,117],(1-rough)**3*(.74+.26*n[:,:,2]))+rgb([130,121,97],glint*(1-rough))
    if color.shape[2]==4:
        opacity=tone(color[:,:,3])/255
        yy,xx=np.indices(opacity.shape,dtype=F)
        if item['group']=='features' and key not in ('skid','patch','pothole','oil','tread','cracks','puddle'):
            bg=tone([66,67,65])
        else:bg=tone([147,142,121]) if item['group']!='features' else tone([136,129,115])
        c=mix(bg+rgb([1,1,1],np.random.default_rng(12).standard_normal(opacity.shape,dtype=F)*8),c,opacity)
    return Image.fromarray(np.rint(np.clip(c,0,255)).astype('uint8'))
def proof(keys,name,cols=4):
    w=364
    h=266
    page=Image.new('RGB',(cols*w,((len(keys)+cols-1)//cols)*h),'#ebe6d8')
    p=ImageDraw.Draw(page)
    f=ImageFont.truetype('/System/Library/Fonts/Supplemental/Arial Bold.ttf',18)
    for i,k in enumerate(keys):
        item=get(k)
        im=shade(k)
        im.thumbnail((w-9,h-39),Image.Resampling.LANCZOS)
        x,y=i%cols*w,i//cols*h
        page.paste(im,(x+(w-im.width)//2,y+(h-39-im.height)//2+3))
        p.text((x+8,y+h-29),item['title'],font=f,fill='#223432')
    page.save(OUT/(name+'.jpg'),quality=94)
if __name__=='__main__':
    for group in sys.argv[1:]:
        m=__import__(group)
        proof(list(getattr(m,group.upper())),group)
