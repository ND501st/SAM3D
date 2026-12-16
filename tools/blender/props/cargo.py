from kit import *
titles=['Open fruit crate','Diagonal shipping crate','Apple lug','Bottle crate','Stacking steel cage','Tea chest','Twine parcel','Open carton','Archive box','Tin toolbox','Travelling trunk','Wine barrel','Pickling tub','Oil drum','Lidded paint tin','Wicker hamper','Export pallet','Strapped cartons','Machinery packing case','Glass transport rack']
views={1:(35,33),3:(31,35),4:(38,35),6:(45,29),8:(38,35),13:(32,38),16:(42,36)}
paper=('sacking','D5AB78')
def bands(w,d,h,m):
    for s in S:
        x=.351*w*s
        for v in S: box(x,v*d/2,h/2,.041,.012,h,m)
        box(x,0,h,.041,d+.01,.011,m)
def carton(w,d,h):
    box(0,0,h/2,w,d,h,paper)
    box(0,0,h,.06,d,.006,shade(paper,.69))
    box(w*.173,-d/2-.002,.57*h,w*.273,.006,.267*h,white)
    for z in steps(4,.12*h): box(.161*w,-d/2-.007,z+.57*h,.197*w,.005,.006,black)
def cask(r,h):
    lathe(0,0,0,[(r*.859,0),(r*.98,h*.321),(r,h*.5),(r*.98,h*.68),(r*.859,h),(r*.792,h),(r*.792,h*.951)],wood)
    for j in range(20):
        with local(angle=j*18):
            path([(0,-rr*r,h*f) for rr,f in [(.86,0),(.982,.321),(1,.5),(.982,.68),(.86,1)]],.004,dark,5)
    for z,rr in [(.072,.896),(.264,.972),(.735,.972),(.924,.896)]:
        tube((0,0,z*h-.021),(0,0,z*h+.021),rr*r+.013,.018,iron,24)
    drum(.113,0,.951*h,.038,.009,dark)
def drumcan(m):
    roll(0,0,0,.295,.884,m,32)
    for z in (.024,.303,.584,.86): hoop((0,0,z),.295,.015,iron,n=32)
    drum(.164,0,.88,.053,.022,iron,10)
    drum(-.181,0,.88,.029,.017,steel,10)
def draw(i):
    if i==1: slatbox(.627,.411,.345,pine,3)
    elif i in (2,6,19):
        w,d,h={2:(1.16,.88,.955),6:(.58,.581,.682),19:(2.44,1.21,1.17)}[i]
        slatbox(w,d,h,wood,6 if i!=19 else 9)
        box(0,0,h/2,w-.072,d-.072,h-.018,pine)
        boards(0,0,h+.019,w,d,.038,7,pine,'y')
        section('Bracing and fittings')
        if i==6:
            bands(w,d,h+.041,iron)
            word('TEA',0,-d/2-.01,.33,.094,white)
        else:
            for s in S:
                for x in steps(3 if i==19 else 2,w-.111):
                    box(x,s*(d/2+.018),h/2,.099,.038,h,pine)
                    for z in (.088,h-.088): bolt(x,s*(d/2+.043),z)
                beam((.431*w*s,s*(d/2+.035),.056),(-.431*w*s,s*(d/2+.035),h-.056),.047,pine,.117)
                if i==19: box(.793*s,0,.044,.181,d+.165,.088,dark)
            if i==19: bands(w,d+.137,h+.043,iron)
    elif i in (3,4):
        slatbox(.632,.408,.231,pine if i==3 else teal,2)
        section('Apples' if i==3 else 'Returnable bottles')
        for x in steps(5,.453):
            for y in steps(3,.231):
                if i==3:
                    for z in (.091,.174,.252):
                        blob(x+R(-.009,.009),y+R(-.008,.008),z,.058,.057,.055,rng.choice([red,ochre,green]),9,5,.07)
                    drum(x,y,.295,.004,.023,dark,5)
                else:
                    lathe(x,y,.039,[(.046,0),(.046,.177),(.023,.213),(.021,.288)],('china','38523B'),12)
                    drum(x,y,.326,.024,.018,ochre,10)
                    drum(x,y,.109,.047,.083,white,12)
    elif i==5:
        pallet()
        legs(1.15,.75,.895,.05,iron,.145)
        section('Welded mesh')
        for s in S:
            rodgrid(0,.375*s,.156,1.15,.881,14,9,.008,iron)
            box(0,.375*s,1.031,1.171,.045,.041,iron)
            with local(.575*s,0,0,90): rodgrid(0,0,.156,.746,.881,9,9,.008,iron)
    elif i==7:
        carton(.46,.32,.207)
        bands(.46,.32,.21,rope)
        box(0,0,.213,.463,.015,.009,rope)
        hoop((0,0,.224),.037,.007,rope)
    elif i==8:
        shell(0,0,0,.54,.392,.393,.009,paper)
        for s in S:
            beam((0,.194*s,.39),(0,.362*s,.498),.534,paper,.009)
            beam((.27*s,0,.39),(.352*s,0,.611),.39,shade(paper,.78),.009)
    elif i in (9,10,11):
        w,d,h,m={9:(.44,.318,.332,canvas),10:(.484,.235,.221,red),11:(.983,.533,.521,green)}[i]
        box(0,0,.396*h,w,d,.792*h,m)
        box(0,0,.905*h,w+.015,d+.015,.19*h,m)
        section('Fasteners')
        if i==9:
            box(0,-d/2,.156,.182,.011,.091,white)
            word('85',0,-d/2-.012,.156,.051,black)
        else:
            for s in S: box(w*.307*s,-d/2-.012,.746*h,.054,.031,.073,brass)
            bow(0,0,h,.224,.062,.014,tyre)
            if i==11: bands(w,d+.018,h,iron)
    elif i==12:cask(.337,.922)
    elif i in (13,15):
        r,h,m=(.314,.389,wood) if i==13 else (.139,.265,blue)
        lathe(0,0,0,[(r*.84,0),(r,h),(r-.017,h),(r*.84-.017,.029)],m,22)
        for z in (.071,.88): hoop((0,0,z*h),r*(.84+.16*z),.011,iron)
        if i==15:
            drum(0,0,h,.147,.017,steel,24)
            bow(0,0,h*.742,.297,.231,.006,iron)
            box(0,-.131,.146,.147,.012,.088,white)
    elif i==14: drumcan(red)
    elif i==16:
        drum(0,0,0,.214,.039,wood)
        for j in range(17): hoop((0,0,.038+j*.018),.219+j*.005,.011,vary(rope),n=28)
        section('Wicker stays and handle')
        for j in range(20):
            with local(angle=18*j):pipe((.209,0,0),(.312,0,.338),.011,wood,6)
        bow(0,0,.295,.597,.362,.022,dark)
    elif i==17:pallet()
    elif i==18:
        pallet()
        section('Cartons')
        for z in range(3):
            for x in S:
                for y in S:
                    with local(.293*x,.194*y,.146+z*.327):carton(.575,.379,.319)
        bands(1.16,.777,1.127,black)
    else:
        pallet(1.982,1.02)
        section('Padded A frame')
        for s in S:
            for t in S:
                beam((.763*s,t*.363,.131),(.763*s,0,1.661),.093,wood)
                box(.763*s,t*.486,.241,.076,.054,.226,dark)
            for j in range(5):
                beam((0,(.375+.019*j)*s,.179),(0,(.081+.019*j)*s,1.439),1.84,('china','83ADAE'),.014)
        box(0,0,1.644,1.86,.102,.091,wood)
