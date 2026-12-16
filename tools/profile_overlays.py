"""View-space annotations. No book, blueprint or marked photo is distributed."""
import cv2
import numpy as np
from PIL import Image

def svg(box,shapes):
    return f'<svg aria-hidden="true" viewBox="0 0 {box}">{shapes}</svg>'

def photo_guide(n):
    if n==14:
        # Upper photograph, printed page 9. Trace the fixed coachwork only.
        return svg('1030 600','''<g transform="translate(-260 64)">
<path d="M299 341L360 331L406 331L445 280L482 277L526 255L591 257L591 281L673 282L688 238L742 239L868 244L923 252L935 287L1239 309L1238 402L1191 443L1147 375L1059 372L1027 439L914 437L883 368L811 365L766 434L615 430L586 357L484 352L425 419L364 396L314 358Z M414 330L448 287L460 287L460 331Z M463 341L1237 371 M673 282L935 289"/>
<g class="hubs"><circle cx="530" cy="437" r="66"/><circle cx="841" cy="444" r="60"/><circle cx="1098" cy="447" r="55"/>
<path stroke-dasharray="8 6" d="M530 306V485M841 224V489M1098 305V489"/></g></g>''')
    if n==15:
        return svg('960 706','''<path d="M0 502L72 494L96 455L146 435L192 406L226 404L229 449L326 451L344 409L428 407L564 416L604 436L590 461L953 487L951 599L885 642L810 560L711 552L675 612L536 603L509 546L426 543L396 596L238 587L209 530L127 527L83 576L26 571L0 549 M94 517L954 560 M326 451L590 461"/>
<g class="hubs"><circle cx="166" cy="599" r="61"/><circle cx="466" cy="609" r="61"/><circle cx="762" cy="630" r="65"/><path stroke-dasharray="8 6" d="M166 439V653M466 377V658M762 461V684"/></g>''')
    if n==13:
        return svg('1144 752','<path d="M540 327L610 302L674 296L755 304L776 318L778 356L713 354L630 335Z M787 278L859 282L959 301L1016 312L1046 339L1058 380L1056 400L918 391L787 374Z"/>')
    return ''

def silhouette(path):
    # Only the previous *render* is traced. Preserve daylight between features.
    with Image.open(path) as im:
        alpha=np.asarray(im.getchannel('A'))
        w,h=im.size
    curves=cv2.findContours((alpha>127).astype('uint8'),cv2.RETR_LIST,cv2.CHAIN_APPROX_SIMPLE)[0]
    paths=[]
    for c in curves:
        if abs(cv2.contourArea(c))<96:continue
        pts=cv2.approxPolyDP(c,1.25,True).reshape(-1,2)
        paths.append('M'+'L'.join(str(x)+' '+str(y) for x,y in pts)+'Z')
    return svg(f'{w} {h}',f'<path d="{" ".join(paths)}"/>')
