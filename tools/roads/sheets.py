"""Offline catalogue and labelled review sheets. Reads only the delivered files."""
from core import *
from PIL import ImageFont,ImageOps
import os
DATA=json.loads((ART/'catalogue.json').read_text(encoding='utf8'))['materials']
BY_ID={m['id']:m for m in DATA}
ink,paper,red,grey='#20362f','#f6f3eb','#aa4426','#536059'
names=['Ground surfaces','Roads and paths','Bends and junctions','Road details']
@lru_cache(None)
def font(size,style='regular'):
    name={'serif':'Georgia.ttf','bold':'Arial Bold.ttf','regular':'Arial.ttf'}[style]
    mac=Path('/System/Library/Fonts/Supplemental')/name
    alt={'serif':'DejaVuSerif.ttf','bold':'DejaVuSans-Bold.ttf','regular':'DejaVuSans.ttf'}[style]
    return ImageFont.truetype(os.environ.get('PN_'+style.upper(),str(mac) if mac.exists() else alt),size)
class Sheet:
    def __init__(self,w,h,heading,subheading):
        self.img=Image.new('RGB',(w,h),paper)
        self.p=ImageDraw.Draw(self.img)
        self.p.rectangle((74,49,132,63),fill=red)
        self.text(154,57,'SAM3D     /     15 OCTOBER 1985',25,'bold',red)
        self.text(w-74,57,subheading.upper(),23,'bold',grey,'rm')
        self.text(70,177,'Pannonia',107,'serif',ink,'ls')
        self.text(w-74,174,heading,72,'serif',ink,'rs')
        self.p.line((74,218,w-74,218),fill=ink,width=3)
        self.p.line((74,h-69,w-74,h-69),fill=ink,width=2)
        self.text(74,h-35,'PANNONIA     /     ROAD MATERIALS',21,'bold',red)
        self.text(w-74,h-35,'Metre scale   /   Shaded texture previews',22,'regular',grey,'rm')
    def text(self,x,y,s,size=24,style='regular',color=ink,anchor='lm'):
        self.p.text((x,y),s,fill=color,font=font(size,style),anchor=anchor)
    def image(self,m,x,y,w,h,crop):
        with Image.open(ART/m['preview']) as im:
            if crop:
                self.img.paste(ImageOps.fit(im,(w,h),method=Image.Resampling.LANCZOS),(x,y))
            else:
                tile=ImageOps.contain(im,(w,h),Image.Resampling.LANCZOS)
                self.p.rectangle((x,y,x+w-1,y+h-1),fill='#e8e4d9')
                self.img.paste(tile,(x+(w-tile.width)//2,y+(h-tile.height)//2))
    def item(self,m,x,y,w,h,crop=True,short=False):
        self.image(m,x,y,w,h,crop)
        self.text(x,y+h+32,f"{m['number']:02d}",22,'bold',red)
        self.text(x+49,y+h+32,m['title'],27,'bold')
        if not short:
            dims=' × '.join(str(v) for v in m['metres'])+' m'
            res=' × '.join(str(v) for v in m['pixels'])+' px'
            self.text(x+49,y+h+66,dims+'    /    '+res,22,'regular',grey)
    def save(self,p):
        self.img.save(ART/p,quality=94,subsampling=0)
def sheets():
    (ART/'sheets').mkdir(exist_ok=True)
    for j,group in enumerate(GROUPS):
        rows=[m for m in DATA if m['group']==group]
        cols,w,h=[(4,609,609),(3,825,377),(5,498,498),(5,489,328)][j]
        whole=math.ceil(len(rows)/cols)
        page=Sheet(cols*(w+22)+126,262+(h+110)*whole+78,names[j],
                   ['12 seamless materials','14 longitudinal strips    /    10 m per repeat','12 roads and 8 paths','26 transparent overlays'][j])
        for i,m in enumerate(rows):
            x,y=74+(w+22)*(i%cols),258+(h+110)*(i//cols)
            page.item(m,x,y,w,h,group in ('surfaces','shapes'))
        if j==1:
            x=74+(w+22)*2+38
            page.text(x,y+71,'Urban markings',54,'serif')
            page.text(x,y+152,'Hungary, 1984 amendment · Section 10',27,'bold',red)
            page.text(x,y+220,'Yellow separates the cycle lane from motor traffic.',28)
            page.text(x,y+275,'White divides the foot and cycle path.',28)
            page.text(x,y+354,'See Period.md for sources and placement notes.',25,'regular',grey)
        if j==3:
            x=74+w+39
            page.text(x,y+73,'Reading the maps',52,'serif')
            page.text(x,y+152,'Base colour carries opacity. Heights use a 16-bit linear scale centred at 0.5.',30)
            page.text(x,y+217,'Normal maps use +Y. The ORM channels store occlusion, roughness and metallic.',30)
            page.text(x,y+282,'Open index.html to inspect a channel, repeat a texture or download its PNG.',30,'regular',grey)
        page.save('sheets/'+group+'.jpg')
    a=Sheet(2754,2328,'Roads and paths','72 materials     /     the Great Hungarian Plain')
    for j,key in enumerate(['main','tramline','square','rain']):
        a.item(BY_ID[key],74+(j%2)*1315,257+(j//2)*532,1291,449,True,True)
    for j,key in enumerate(['chipseal','concrete','setts','keramit','gravel','litter']):
        a.item(BY_ID[key],74+j*438,1323,416,356,True,True)
    for j,key in enumerate(['cross','level_crossing','fork','path_meander','manhole','busz']):
        a.item(BY_ID[key],74+j*438,1785,416,387,False,True)
    a.save('Roads.jpg')
def index():
    t=Path(__file__).with_name('catalogue.html').read_text(encoding='utf8')
    (ART/'index.html').write_text(t.replace('/*ITEMS*/',json.dumps(DATA,ensure_ascii=False)),encoding='utf8')
if __name__=='__main__':
    index()
    sheets()
