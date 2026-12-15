"""Typeset review sheets from the Blender renders, with optional local font paths."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import json
import os

ART = Path(__file__).resolve().parents[3] / 'art/pannonia'
MODELS = json.loads((ART / 'catalogue.json').read_text(encoding='utf-8'))['models']
PAPER, INK, ACCENT, MUTED = '#f5f2ea', '#233330', '#ae4724', '#51615c'


def font(size, bold=False, serif=False):
    family = 'serif' if serif else 'bold' if bold else 'regular'
    default = {'serif': 'Georgia.ttf', 'bold': 'Arial Bold.ttf', 'regular': 'Arial.ttf'}
    local = Path('/System/Library/Fonts/Supplemental') / default[family]
    fallback = 'DejaVuSerif.ttf' if serif else ('DejaVuSans-Bold.ttf' if bold else 'DejaVuSans.ttf')
    return ImageFont.truetype(os.getenv('PN_' + family.upper(), str(local) if local.exists() else fallback), size)


GROUPS = {'village': 'Villages', 'town': 'Towns', 'city': 'Cities', 'farm': 'Farms', 'industrial': 'Industry'}


PRINT_PLACES = {
    'kesmark_hall': 'Kesmark town hall', 'kesmark_station': 'Kesmark station',
    'nv_district_hall': 'Novo Varosd', 'rava_dam': 'Rava dam', 'chemical_works': 'Chemical works',
}


def fit_font(text, size, width, bold=False):
    face = font(size, bold)
    while size > 8 and face.getlength(text) > width:
        size -= 1
        face = font(size, bold)
    return face


def heading(pen, width, title, line):
    pen.rectangle((80,54,124,66),fill=ACCENT)
    pen.text((143,60),'SAM3D     /     SCENERY     /     1985',font=font(25,True),fill=ACCENT,anchor='lm')
    pen.text((width-80,60),line,font=font(26,True),fill=MUTED,anchor='rm')
    pen.text((76,201),'Pannonia',font=font(119,serif=True),fill=INK,anchor='ls')
    pen.text((width-80,197),title,font=font(67,serif=True),fill=INK,anchor='rs')
    pen.line((80,240,width-80,240),fill=INK,width=3)


def render_to(image, key, pos, size):
    with Image.open(ART/'renders'/(key+'.png')) as im:
        image.paste(im.convert('RGB').resize(size,Image.Resampling.LANCZOS),pos)


def overview():
    w,h = 3920,3954
    sheet = Image.new('RGB',(w,h),PAPER)
    pen = ImageDraw.Draw(sheet)
    heading(pen,w,'100 buildings','FIVE COLLECTIONS     /     TWENTY EXTERIORS EACH')
    for j,(kind,label) in enumerate(GROUPS.items()):
        y = 264+j*722
        pen.text((80,y+36),label.upper(),font=font(33,True),anchor='ls',fill=INK)
        for k,m in enumerate(m for m in MODELS if m['category']==kind):
            u,v = 80+k%10*377,y+61+k//10*331
            render_to(sheet,m['id'],(u,v),(366,285))
            pen.text((u,v+314),f"{m['number']:03}",fill=ACCENT,font=font(20,True),anchor='ls')
            pen.text((u+54,v+314),m['title'],fill=INK,font=fit_font(m['title'],22,312,True),anchor='ls')
    pen.line((80,h-75,w-80,h-75),fill=MUTED,width=2)
    pen.text((80,h-38),'100 GLBs     /     12 MATERIALS     /     36 MAPS',font=font(25,True),fill=ACCENT,anchor='lm')
    pen.text((w-80,h-38),'Views scaled to fit',fill=MUTED,font=font(25),anchor='rm')
    sheet.save(ART/'Pannonia.jpg',quality=94,subsampling=0)


def collection(kind,label):
    w,h=2952,2498
    sheet=Image.new('RGB',(w,h),PAPER)
    pen=ImageDraw.Draw(sheet)
    heading(pen,w,label,'20 BUILDINGS     /     OVERALL DIMENSIONS IN METRES')
    for j,m in enumerate(m for m in MODELS if m['category']==kind):
        x,y=80+j%5*562,278+j//5*539
        render_to(sheet,m['id'],(x,y),(544,424))
        pen.text((x,y+465),f"{m['number']:03}",fill=ACCENT,font=font(22,True),anchor='ls')
        pen.text((x+58,y+465),m['title'],fill=INK,font=fit_font(m['title'],29,486,True),anchor='ls')
        dims=' × '.join(f'{v:.1f}' for v in m['size_m'])
        place = PRINT_PLACES.get(m['reference_id'],m['place'])
        caption = place+'    /    '+dims+' m'
        pen.text((x+58,y+501),caption,font=fit_font(caption,21,486),fill=MUTED,anchor='ls')
    pen.line((80,h-66,w-80,h-66),fill=MUTED,width=2)
    pen.text((80,h-32),'PANNONIA     /     100',fill=ACCENT,font=font(22,True),anchor='lm')
    pen.text((w-80,h-32),'Length × width × height     /     Views scaled to fit',fill=MUTED,font=font(23),anchor='rm')
    sheet.save(ART/'sheets'/(kind+'.jpg'),quality=94,subsampling=0)


def details():
    notes = {'longhouse':'Fired clay, limewash and louvred shutters',
             'market':'Raised enamel lettering, striped awnings and timber joinery',
             'silos':'Galvanised grain cells, access cage and catwalk',
             'works':'Brick bond, concrete lintels and steel sashes'}
    page=Image.new('RGB',(2392,2130),PAPER)
    pen=ImageDraw.Draw(page)
    heading(pen,2392,'Material details','CLOSE VIEWS     /     ORIGINAL MESHES')
    for j,m in enumerate(m for m in MODELS if m['id'] in notes):
        x,y=80+(j%2)*1128,281+(j//2)*919
        render_to(page,m['id']+'_detail',(x,y),(1104,782))
        pen.text((x,y+826),f"{m['number']:03}",fill=ACCENT,font=font(26,True),anchor='ls')
        pen.text((x+71,y+826),m['title'],fill=INK,font=font(34,True),anchor='ls')
        pen.text((x+71,y+870),notes[m['id']],fill=MUTED,font=font(26),anchor='ls')
    page.save(ART/'Details.jpg',quality=94,subsampling=0)


def index():
    from base64 import b64encode
    from io import BytesIO
    # Embed review thumbnails so the catalogue can be browsed as a single offline file.
    entries=[]
    for m in MODELS:
        buf=BytesIO()
        with Image.open(ART/'renders'/(m['id']+'.png')) as im:
            im.convert('RGB').resize((640,499), Image.Resampling.LANCZOS).save(buf,format='JPEG',quality=89)
        entries.append(dict(m,thumb=b64encode(buf.getvalue()).decode('ascii')))
    text=Path(__file__).with_name('catalogue.html').read_text(encoding='utf-8')
    text=text.replace('/*MODELS*/',json.dumps(entries,ensure_ascii=False).replace('</','<\\/'))
    (ART/'index.html').write_text(text,encoding='utf-8')


if __name__=='__main__':
    (ART/'sheets').mkdir(exist_ok=True)
    overview()
    details()
    for kind,label in GROUPS.items():
        collection(kind,label)
    index()
