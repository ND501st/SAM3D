"""Market streets, civic fronts, railway buildings and town landmarks."""
from architecture import *
from expansion import register

town = register('town')


@town('Town hall','kesmark_hall',angle=24)
def town_hall():
    z=wing(29.46,12.3,'fffDfff/aaabaaa',butter,green,slate,h=[4.69,3.907],base=.35,
           side='fff/aaa',form='hip',rise=4.259,style='classic')
    colonnade(0,-6.16,4.187,10.38,2.312,4,False)
    cupola(0,0,z+3.042,4.14)
    for s in (-1,1):
        with local(s*8.289,0):
            dormers(6.1,12.3,z,4.259,2,slate,green)


@town('Railway station','kesmark_station',angle=28)
def station():
    z=wing(14.157,10.31,'fDDf/aaaa',ochre,teal,tile,h=[4.42,3.89],side='aa',back='fDDf/aaaa',
           form='hip',style='classic',stacks=2)
    for s in (-1,1):
        with local(s*13.11,0):
            wing(12.214,7.81,'fDf',brick,teal,slate,side='aa',back='faf',h=4.347,rise=2.17)
    canopy(0,-5.17,4.25,38.16,4.038,verdigris,12,.321)
    with local(angle=180):
        canopy(0,-5.16,4.21,13.02,2.6,steel,5)
    sign('KESMARK',0,-5.171,4.9,.739,indigo)
    dial(0,-5.179,6.826,.838)


@town('Butcher’s shop','tiszavar',angle=39)
def butcher():
    wing(9.24,8.21,'ppd/asa',rose,wine,umber_tile,h=[3.75,3.32],side='aa',stacks=1,style='classic')
    awnings([-3.08,0],-4.122,3.275,2.831)
    sign('HUS',3.03,-4.12,3.562,.584,wine)


@town('Bakers’ row','kisvar',angle=27)
def bakery():
    wing(14.89,8.241,'pdpG',lime,blue,tile,h=3.718,side='aa',stacks=2,rise=3.47)
    sign('PEKSEG',-1.86,-4.142,3.564,.513,blue)
    canopy(-1.85,-4.136,3.098,10.68,1.023,blue)
    for x in (-4.26,4.26):
        with local(x,0):
            dormers(6,8.241,4.038,3.47,1,tile,blue)


@town('Corner pharmacy','saldanj')
def pharmacy():
    wing(11.38,10.971,'pDp/aba/aaa',moss,bottle,slate,h=[4.174,3.421,3.418],
         side='ppd/aba/aaa',style='classic',form='hip',rise=3.53)
    for a,b,w in ((0,-5.492,0),(5.694,0,90)):
        with local(a,b,angle=w):
            sign('PATIKA',0,0,3.683,.529,bottle)
            box(4.86,-.402,3.737,.325,.273,1.408,bottle)
            box(4.86,-.423,3.737,1.242,.281,.314,bottle)
    cupola(3.493,-3.139,12.58,2.89,False,moss)


@town('Cinema','hradec',angle=36)
def cinema():
    wing(19.51,26.7,'-DDD-',butter,red,form='flat',side='-h-h-h-',h=8.47,style='plain')
    with local(y=-14.448):
        wing(16.97,3.139,'pDDDp',pearl,red,form='flat',side='p',h=3.291,back='-',style='modern')
    canopy(0,-15.998,3.482,18.158,2.308,red,0,.045)
    sign('MOZI',0,-13.368,6.724,1.614,wine)
    for s in (-1,1):
        for j in range(5):
            box((6.097+j*.512)*s,-13.49,6.436,.218,.506,4.53,ivory)


@town('Riverside hotel','mezovar')
def hotel():
    z=wing(21.12,10.02,'ppDpp/ababa/babab',sand,teal,slate,h=[4.04,3.243,3.243],
           side='pp/aa/aa',rise=3.816,form='hip',style='classic')
    dormers(17.6,10.02,z,3.816,4,slate,teal)
    canopy(0,-5.019,3.613,4.67,3.382,bottle,2)
    sign('HOTEL',0,-8.428,3.618,.544,bottle)
    awnings([-8.448,-4.224,4.224,8.448],-5.024,3.628,3.68)


@town('Arcaded merchant house','ralje',angle=28)
def merchant():
    wing(15.501,8.75,'pDpp/aaaa',ochre,green,tile,h=[4.647,3.62],style='classic',
         side='aa',stacks=2,form='hip')
    section('Street arcade')
    with local(y=-6.665):
        box(0,1.104,4.637,15.94,2.71,.338,cream)
        for j in range(5):
            x=(j-2)*3.791
            box(x,0,1.325,.412,.553,2.65,lime)
            box(x,0,.316,.596,.67,.632,rock)
            box(x,0,2.553,.664,.711,.217,chalk)
            if j<4:
                arch(x+1.8955,2.632,1.691,.205,cream,False)
        railing((-7.71,0),(7.71,0),4.806,mat=green)
        for s in (-1,1):
            railing((s*7.71,0),(s*7.71,2.22),4.806,mat=green,ends=False)


@town('Public library','zlatno',angle=25)
def library():
    wing(21.832,11.358,'ffDff',moss,wood,tile,side='fff',back='fffff',h=5.617,base=.36,
         style='classic',form='hip',rise=3.567)
    colonnade(0,-5.683,4.572,9.73,2.936,4)
    for s in (-1,1):
        stack(s*5.329,.534,8.322,10.171)


@town('Timber goods shed','dravec',angle=43)
def goods_shed():
    wing(25.011,8.64,'GvGvG',umber,blue,zinc,h=4.157,side='hG',back='GvGvG',
         base=.93,style='works',rise=2.37)
    box(0,-5.791,.467,25.47,3.034,.934,stone)
    box(0,-7.282,.876,25.511,.247,.187,chalk)
    for x in (-11,-6,-1,4,9):
        box(x,-7.421,.638,.249,.175,.641,iron)
    canopy(0,-4.328,4.89,25.776,3.21,steel,0,.264)


@town('Telegraph exchange','petrovo',angle=34)
def exchange():
    z=wing(16.71,11.824,'tDww/twww/twww',pearl,blue,form='flat',side='hhh',
           h=3.312,style='modern',plinth=grey)
    canopy(-2.09,-5.93,3.08,4.183,2.57,steel)
    attic(-3.83,1.48,z+.229,5.97,3.28)
    for j in (-1,0,1):
        u=3.61+1.94*j
        drum(u,0,z+.1,.067,5.1-j,tin)
        for i in range(3):
            box(u,0,z+4.941-j-i*.49,1.553,.059,.058,iron)


@town('Confectioner’s café','belozem')
def cafe():
    wing(11.62,8.291,'ppD',sky,ivory,form='flat',side='pp',h=3.646,style='modern')
    for a,b,t,w in sides(11.62,8.291)[:2]:
        with local(a,b,angle=t):
            awnings([w*(i/(3 if t==0 else 2)-.5)+w/(6 if t==0 else 4)
                      for i in range(2)],0,3.341,3.792)
    sign('PRESSZO',0,-4.161,4.197,.799,wine)
    for x in (-3.05,3.05):
        box(x,-4.104,4.379,.073,.079,.821,iron)


@town('District bank','hollos')
def bank():
    z=wing(17.64,12,'aaDaa/fffff',rock,iron,slate,h=[4.449,4.676],side='aaa/fff',
           style='classic',rise=3.769,form='hip')
    colonnade(0,-6.013,4.036,6.21,1.661,2,False)
    sign('BANK',0,-7.807,4.03,.64,iron,brass)
    for j in range(6):
        x=(j-2.5)*3.393
        box(x,-6.172,6.95,.41,.352,4.77,cream)
        box(x,-6.216,9.131,.638,.621,.239,cream)


@town('Market toll house','dravec')
def toll_house():
    wing(8.32,7.261,'dG/ba',butter,indigo,tile,side='aa',rise=3.284,form='hip',style='classic')
    with local(-5.31,0):
        wing(3.183,5.33,'p',cream,indigo,form='flat',side='p',h=2.775,style='modern')
    canopy(-4.832,-2.676,2.912,4.391,2.298,indigo,2)


@town('Inn with carriage gate','kesmark')
def carriage():
    z=wing(24.01,10.2,'ppd-G/sasasa',rose,wood,tile,side='aa/ss',back='aaaGa/aaaaa',
           h=[4.28,3.53],stacks=3,rise=4.03)
    dormers(24.01,10.2,z,4.03,4,tile,wood)
    awnings([-9.604,-4.802],-5.12,3.801,4.143)
    sign('FOGADO',0,-5.133,3.825,.531,wine)


@town('Cooperative department store','tiszavar',angle=37)
def store():
    wing(25.31,15.48,'ppDDpp/wwwwww',pearl,teal,form='flat',side='pppp/wwww',
         h=[4.05,3.62],style='modern')
    canopy(0,-7.757,3.807,26.17,2.487,teal,7,.023)
    box(0,-7.829,7.988,25.56,.257,1.14,teal)
    sign('ARUHAZ',0,-7.969,7.979,.786,teal)
    for j in range(6):
        box(2.32*j-5.8,0,8.649,1.463,9,.374,tin)


@town('Railway signal box','mezovar',angle=42)
def signal_box():
    z=wing(10.128,5.228,'hdh',brick,wood,form='flat',h=3.96,base=.146,side='h',style='works')
    with local(z=z+.18):
        wing(11.05,6.19,'ppp',cedar,ivory,slate,base=0,h=2.817,side='pp',back='ppp',
             style='plain',form='hip',rise=1.919)
    box(0,-3.51,z+.094,12.53,1.107,.221,iron)
    railing((-6.15,-4.023),(6.149,-4.023),z+.198)
    for i in range(18):
        height=(i+1)*(z+.2)/18
        y=1.34-.277*i
        box(5.751,y,height-.057,.98,.313,.113,wood)
    for x in (5.324,6.184):
        beam((x,1.651,.107),(x,-3.551,z+.017),.122,iron)
        beam((x,1.406,1.193),(x,-3.568,z+1.153),.065,iron)
        for i in (0,5,10,15):
            box(x,1.34-.277*i,(i+1)*(z+.2)/18+.418,.057,.059,1.263,iron)


@town('Workers’ club','hradec',angle=34)
def club():
    wing(26.98,14.3,'TT---TT',brick,ivory,form='flat',h=7.316,side='TTTT',style='works')
    with local(0,-8.6):
        wing(12.39,4.028,'pDDp',pearl,wine,form='flat',side='p',back='-',h=3.764,style='modern')
    sign('KLUB',0,-7.192,6.124,1.182,wine)
    canopy(0,-10.61,3.527,8.289,1.968,iron,2)


@town('Clockmaker’s house','kisvar',angle=35)
def clockmaker():
    z=wing(8.28,11.609,'dp/ba/aa',sky,teal,tile,side='aaa',h=3.162,style='classic',rise=4.51)
    with local(-2.163,-5.92,3.688):
        box(0,-.783,.336,.133,1.63,.135,iron)
        with local(0,-1.339,angle=90):
            dial(0,0,-.383,.687)
    dormers(8.28,11.609,z,4.51,2,tile,teal)
