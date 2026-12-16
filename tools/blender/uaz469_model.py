"""Original soft-top utility body. All dimensions here are in millimetres."""
from math import cos, sin, pi, tau, sqrt, radians
from uaz469_trace import FRONT, REAR, TRACK, HUB, ARCH, BOWS, WINDOWS, check
from mathutils import Vector

def build(g):
    check()
    lod=g.lod
    fine=not lod
    mid=lod<2
    paint,shade,tyre,steel,trim,gasket,cloth,pane=g.paint,g.shade,g.rubber,g.iron,g.edge,g.tread,g.fabric,g.glass
    leather=g.rgb('463e32')
    black=g.rgb('161c1a')
    light=g.rgb('c4c6b5')
    amber=g.rgb('bd5b19')
    sides=(-1,1)
    def mm(p): return tuple(x*.001 for x in p)
    def box(x,y,z,l,w,h,c=paint,b=0,rot=0):
        g.box(x*.001,y*.001,z*.001,l*.001,w*.001,h*.001,c,b*.001,rot=radians(rot))
    def bar(a,b,r,c=paint,n=10,r2=None):
        g.rod(mm(a),mm(b),r*.001,c,n,r2*.001 if r2 else None)
    def rail(path,r,c=paint,n=8,loop=False):
        for a,b in zip(path,path[1:]+path[:int(loop)]):
            bar(a,b,r,c,n)
    def sweep(paths,c=paint):
        # Orient both end caps relative to the direction of extrusion.
        v=[Vector(p) for p in paths[0]]
        normal=sum((a.cross(b) for a,b in zip(v,v[1:]+v[:1])),Vector())
        if normal.dot(Vector(paths[-1][0])-v[0])<0:
            paths=[p[::-1] for p in paths]
        g.loft([[mm(p) for p in row] for row in paths],c)
    def rounded(poly,rad,n=None):
        out=[]
        for i,xy in enumerate(poly):
            a=Vector(xy)
            b=Vector(poly[i-1])-a
            c=Vector(poly[(i+1)%len(poly)])-a
            r=min(rad,b.length*.46,c.length*.46)
            b=b.normalized()*r
            c=c.normalized()*r
            steps=n or [6,3,1][lod]
            for j in range(steps+1):
                t=j/steps
                out.append(tuple(a+b*(1-t)**2+c*t*t))
        return out
    def panel(points,dir,c):
        sweep([points,[tuple(Vector(p)+Vector(dir)) for p in points]],c)
    def ring(centre,u,v,r,t,c,n=32):
        a=Vector(u).normalized()
        b=Vector(v).normalized()
        d=a.cross(b)
        n=max(10,n//(1+lod))
        pts=[]
        for i in range(n):
            q=tau*i/n
            radial=a*cos(q)+b*sin(q)
            for j in range(6):
                angle=tau*j/6
                pts.append(mm(Vector(centre)+radial*(r+t*cos(angle))+d*(t*sin(angle))))
        g.solid(pts,[(i*6+j,(i*6+j+6)%len(pts),(i*6+(j+1)%6+6)%len(pts),i*6+(j+1)%6)
                     for i in range(n) for j in range(6)],c)
    # Box-section frame with a narrower footwell and open space behind the rims.
    for s in sides:
        box(20,368*s,431,3420,90,123,steel,16)
        box(43,658*s,501,1090,358,72,shade,18)
        for x in (REAR,FRONT):
            if mid:
                for i in range(3):
                    box(x,382*s,352+i*14,670+120*i,60,14,steel)
                bar((x+89,485*s,333),(x-32,430*s,698),21,shade)
    box(-51,0,548,2470,1162,70,shade,21)
    box(1220,0,805,1100,1030,484,steel,58)
    box(-1255,0,784,851,1092,426,shade,52)
    for i,x in enumerate((REAR,FRONT)):
        bar((x,-763,HUB),(x,763,HUB),44,steel,18)
        bar((x,-64,HUB),(x,146,HUB),127,steel,26,103)
        for s in sides:
            y=s*TRACK/2
            g.use('Wheel_%s_%02d'%('L' if s>0 else 'R',i),mm((x,y,HUB)),'Y')
            # Continuous rolled sidewall and stepped pressed steel centre.
            count=[64,32,16][lod]
            sections=[(-82,204),(-106,247),(-111,280),(-108,314),(-98,342),(-82,365),
                      (-68,376),(68,376),(82,365),(98,342),(108,314),(111,280),(106,247),(82,204)]
            if not fine: sections=[(-83,206),(-106,318),(-78,388),(78,388),(106,318),(83,206)]
            sweep([[(x+r*cos(tau*k/count),y+d,HUB+r*sin(tau*k/count)) for k in range(count)]
                   for d,r in sections],tyre)
            def hub(a,b,rad,c,rad2=None,n=48,ox=0,oz=0):
                bar((x+ox,y+s*a,HUB+oz),(x+ox,y+s*b,HUB+oz),rad,c,n,rad2)
            hub(72,93,209,shade)
            hub(91,97,182,black)
            hub(96,122,156,paint,116)
            hub(119,137,91,shade,77)
            hub(134,158,49,steel,43,16)
            if fine:
                for r,d,t,c in [(206,93,9,paint),(182,96,5,paint),(227,98,5,tyre),
                                (247,107,3,gasket),(310,109,3,tyre),(324,104,3,tyre)]:
                    ring((x,y+s*d,HUB),(1,0,0),(0,0,1),r,t,c,48)
                for j in range(5):
                    a=j*tau/5
                    hub(132,148,12,trim,n=6,ox=67*cos(a),oz=67*sin(a))
                    for d in (-.066,0,.066):
                        hub(100,112,14,black,n=12,ox=140*cos(a+d),oz=140*sin(a+d))
                for j in range(42):
                    for sign in sides:
                        t=(j+.24*sign)*tau/42
                        along=Vector((cos(t),0,-sin(t)))
                        radial=Vector((sin(t),0,cos(t)))
                        ctr=Vector((x,y,HUB))
                        path=[(-19,1),(17,1),(34,53),(29,90),(-8,90),(-4,54)]
                        sweep([[tuple(ctr+along*(u*sign)+Vector((0,sign*v,0))+radial*(r-max(0,v-56)*.46))
                                for u,v in path] for r in (365,388)],tyre)
            g.use()
    # One double-curved outer pressing per side, with separate inner returns.
    for s in sides:
        ribs=[]
        for x,b in ARCH:
            w=890-64*max(0,(x-1720)/120)**2-88*max(0,(-x-1530)/140)**2
            z=1077+max(0,x-630)*.005-65*max(0,(-x-1490)/180)**2-19*max(0,(x-1760)/80)**2
            ribs.append([(x,s*yy,zz) for yy,zz in [
                (566,b+4),(w-39,b),(w-28,b+5),(w-24,b+15),
                (w-22,b+31),(w-15,b+40),(w-10,b+58),
                (w-3,(b+z)*.5),(w,z-83),(w-6,z-52),(w-18,z-28),
                (w-43,z-8),(w-78,z),(566,z)]])
        sweep(ribs)
        if mid:
            rail([a[2] for a in ribs],6,shade)
            rail([a[4] for a in ribs],4,paint)
            rail([a[12] for a in ribs],4,shade)
            for x in (-1593,788):
                box(x,s*727,426,25,242,289,tyre,10,rot=-6)
        # Belt, slab above the shoulder and the tapered tub end.
        sweep([[(x,s*yy,z) for yy,z in [(553,1020),(w+7,1031),(w,1285),(w-12,1300),(553,1300)]]
               for x,w in [(-1700,698),(-1686,751),(-1633,789),(-1570,802),(-40,804),(654,795),(839,756)]])
    box(-1663,0,953,99,1400,657,paint,36)
    box(-1201,0,980,881,1440,213,shade,50)
    # Crown and folded edge of bonnet. Sections flatten at the projecting lip.
    hood=[]
    for x,z,w in [(613,1327,784),(704,1324,798),(890,1311,793),(1125,1297,786),
                  (1450,1270,776),(1660,1252,770),(1786,1241,762),(1844,1234,752),
                  (1869,1221,738),(1876,1210,727)]:
        outer=[(x,a*w,z-b) for a,b in [(0,0),(.28,2),(.55,8),(.74,18),(.85,31),
                 (.92,48),(.962,69),(.987,88),(1,106),(1,z-1093)]]
        # The rolled lip arcs over the upper grille, it is not a flat cap.
        f=max(0,min(1,(x-1680)/164))
        inner=[(x,w*a,1093+f*rise) for a,rise in [(.96,18),(.89,39),(.75,62),(.55,78),(.30,88),(0,91)]]
        hood.append(outer+inner+[(u,-v,h) for u,v,h in inner[-2::-1]]+[(u,-v,h) for u,v,h in outer[:0:-1]])
    sweep(hood)
    if mid:
        for j in range(-2,3):
            def crest(x):
                return 1314-.076*(x-833)-3*j*j
            rail([(x,159*j,crest(x)) for x in (827,880,1245,1578,1660)],8)
        box(700,0,1333,78,351,56,shade,12)
        box(739,0,1337,10,320,34,black,7)
        for s in sides:
            rail([(x,s*w,1089) for x,w in [(697,796),(1200,783),(1769,760),(1845,747)]],6,black)
            for j in range(6):
                x=950+j*32
                w=800-j*1.1
                bar((x,s*w,1114),(x+28,s*(w-33),1225),10,shade)
                bar((x+6,s*(w+2),1114),(x+34,s*(w-31),1225),7)
            bar((851,s*765,1183),(851,s*808,1183),35,steel,24)
            bar((851,s*808,1183),(851,s*822,1183),29,amber,24,22)
            rail([(937,s*552,1280),(932,s*552,1326),(1014,s*552,1321),(1023,s*552,1281)],6,shade)

    # Nose plate and recessed horizontal openings. Diamond screen sits behind
    # the flange and is clipped analytically at the rounded ends.
    nose=rounded([(-725,656),(725,656),(771,1065),(686,1198),(0,1225),(-686,1198),(-771,1065)],89)
    panel([(1756,y,z) for y,z in nose],(65,0,0),paint)
    def hole(y,z,w,h):
        path=rounded([(y-w,z-h),(y+w,z-h),(y+w,z+h),(y-w,z+h)],h*1.5)
        panel([(1822,u,v) for u,v in path],(4,0,0),black)
        if mid:
            rail([(1830,u,v) for u,v in path],7,shade,8,True)
            rail([(1833,u,v+6) for u,v in path],4,paint,6,True)
        if w>240 and fine:
            for k in sides:
                for d in range(-w-65,w+66,27):
                    def inside(v):
                        q=max(abs(d+k*v*1.45)-w+h,0)
                        return q*q+v*v<(h-5)**2
                    strip=[v for v in range(-h,h+1,3) if inside(v)]
                    if len(strip)>2:
                        a,b=strip[0],strip[-1]
                        bar((1828,y+d+k*a*1.45,z+a),(1828,y+d+k*b*1.45,z+b),1.6,steel,5)
    hole(0,1072,351,57)
    hole(0,891,385,53)
    for j in (-1,0,1):
        hole(j*220,768,93,21)
    if fine:
        rail([(1840,-91,1112),(1845,-28,1084),(1848,0,1077),(1845,28,1084),(1840,91,1112)],5,light)
        ring((1845,0,1080),(0,1,0),(0,0,1),27,3,light)
    box(1964,0,601,97,1755,97,steel,21)
    for s in sides:
        box(1840,s*366,596,251,75,80,shade)
        if mid:
            box(1710,s*720,651,253,250,19,shade,7)
            box(1890,s*398,656,149,55,31,steel,7)
            bar((1857,s*398,678),(1972,s*398,678),16,steel)
            bar((1972,s*398,678),(1988,s*398,704),14,steel)
            bar((2006,s*592,606),(2017,s*592,606),15,trim,6)
        if mid:
            # Blended cheek on the end of the wing. Its rolled outer edge
            # returns into the nose plate underneath the headlamp bezel.
            section2=rounded([(510,650),(756,650),(828,741),(831,962),
                              (775,1063),(677,1073),(511,1030)],69)
            sweep([[(x,s*(650+(y-650)*t),857+(z-857)*t) for y,z in section2]
                   for x,t in [(1715,.96),(1770,1.05),(1836,1.01),(1848,.94),(1851,.91)]])
        for y,z,r,c in [(579,972,106,light),(646,751,53,amber)]:
            bar((1804,s*y,z),(1854,s*y,z),r+13,shade,48,r+3)
            bar((1844,s*y,z),(1858,s*y,z),r+2,tyre,48)
            bar((1856,s*y,z),(1866,s*y,z),r-7,c,48,r-14)
            if fine:
                ring((1861,s*y,z),(0,1,0),(0,0,1),r-7,5,trim,48)
                if r>80:
                    for j in range(-8,9):
                        k=sqrt((r-15)**2-(j*10)**2)
                        bar((1866,s*y+10*j,z-k),(1866,s*y+10*j,z+k),1.8,trim,5)
    # Pressed door gaps follow the taper of the shoulder down to the sill.
    def skin(z):
        levels=[(437,858),(479,870),(570,879),(807,890),(989,890),(1020,884),
                (1046,874),(1069,849),(1078,810),(1300,804)]
        for (a,u),(b,v) in zip(levels,levels[1:]):
            if a<=z<=b:return u+(v-u)*(z-a)/(b-a)
        return 803
    def frame(origin,p1,p2,poly,rad,thick,depth,colour,glazed=False):
        # Rounded hollow channel, inset window seal and optional pane.
        a=Vector(p1); b=Vector(p2)
        norm=a.cross(b).normalized()
        o=Vector(origin)
        path=rounded(poly,rad)
        def xyz(p,d): return tuple(o+p[0]*a+p[1]*b+norm*d)
        outer=[]
        for i,p in enumerate(path):
            t=(Vector(path[(i+1)%len(path)])-Vector(path[i-1])).normalized()
            outer.append((p[0]+t.y*thick,p[1]-t.x*thick))
        # Polygon is CCW as seen along the outward normal.
        n=len(path)
        v=[mm(xyz(p,d)) for row,d in [(outer,0),(outer,depth),(path,depth),(path,0)] for p in row]
        faces=[]
        for k in range(4):
            for i in range(n):
                j=(i+1)%n
                faces.append((k*n+i,k*n+j,((k+1)%4)*n+j,((k+1)%4)*n+i))
        g.solid(v,faces,colour)
        if mid: rail([xyz(p,depth) for p in path],5,tyre,7,True)
        if glazed: panel([xyz(p,depth*.45) for p in path],tuple(norm*5),pane)
    for s in sides:
        for x in (642,-115):
            if mid:
                rail([(x,s*(skin(z)+3),z) for z in (470,490,600,890,981,1020,1046,1069,1078,1295)],5,black)
                rail([(x-399,s*872,475),(x,s*872,475)],5,black)
                rail([(x-399-(z-475)*.422,s*(skin(z)+4),z)
                      for z in (475,560,687,807,989,1020,1046,1069,1078,1275,1294)],5,black)
                for z in (591,1159):
                    y=skin(z)+12
                    box(x,s*y,z,76,16,31,shade,7)
                    bar((x,s*(y+4),z-23),(x,s*(y+4),z+23),10,paint,12)
                bar((x-634,s*804,1184),(x-634,s*843,1184),17,steel,12)
                bar((x-639,s*845,1184),(x-499,s*845,1184),10,steel,12,6)
                box(x-346,780*s,1299,755,70,21,paint,7)
        if fine:
            cx=-23
            path=rounded([(cx-61,718),(cx+58,718),(cx+50,840),(cx,871),(cx-61,841)],33)
            panel([(a,s*890,b) for a,b in path],(0,6*s,0),paint)
            rail([(a,898*s,b) for a,b in path],4,shade,7,True)
        # The sliding panes are open. Keep actual negative space for sightlines
        # across the cabin. Wind wings remain glazed.
        for j,poly in enumerate(WINDOWS):
            frame((0,s*792,0),(1,0,0),(0,-s*.06,1),poly,64,40,22,paint)
            x=-528 if j else 277
            bar((x,s*698,1350),(x,s*685,1810),10,steel)
            inner=[(x,1351),(524,1351),(325,1809),(x,1809)] if not j else [(-777,1351),(x,1351),(x,1809),(-563,1809)]
            panel([(a,s*(781-b*.06),b) for a,b in rounded(inner,49)],(0,s*6,0),g.rgb('34433e'))
    # Windscreen slopes back towards the canvas brow.
    def wind(y,z,d=0): return (675-.445*(z-1295)+d,y,z)
    frame(wind(0,1295),(0,1,0),(-.445,0,1),[(-668,57),(668,57),(666,523),(-666,523)],50,48,32,paint,True)
    bar(wind(0,1347,32),wind(0,1817,32),10,shade)
    if mid:
        for s in sides:
            bar(wind(s*706,1304),wind(s*706,1864),27)
            bar(wind(s*703,1330),(657,s*819,1139),18,shade)
            bar(wind(s*697,1395),(609,s*953,1481),10,steel)
            bar((609,s*953,1481),(613,s*956,1546),9,steel)
            bar((618,s*956,1548),(583,s*956,1548),67,steel,28,76)
            bar((583,s*956,1548),(575,s*956,1548),69,trim,28)
        for y in (-486,192):
            bar(wind(y,1828,57),wind(y+142,1550,58),7,steel)
            bar(wind(y+53,1691,60),wind(y+255,1390,60),9,tyre)
            bar(wind(y,1828,6),wind(y,1828,64),16,steel)
    # Low-backed seats, steering hoop and fascia visible through both sides.
    box(579,0,1158,187,1465,236,shade,46)
    box(-680,0,845,448,1339,124,leather,52)
    box(-893,0,1141,121,1363,563,leather,49,rot=-10)
    for s in sides:
        box(127,s*394,816,482,483,124,leather,51)
        box(-67,s*394,1114,129,491,587,leather,51,rot=-12)
    if mid:
        bar((491,389,1133),(261,389,1265),26,steel)
        ring((260,389,1266),(0,1,0),(.55,0,.835),189,12,tyre,40)
        for d in [(0,189,0),(0,-189,0),(-104,0,-158)]:
            bar((261,389,1266),tuple(Vector((260,389,1266))+Vector(d)),7,steel)
        for k in range(5):
            y=-216+k*111
            bar((496,y,1196),(471,y,1196),40,trim,20)
            bar((470,y,1196),(463,y,1196),35,black,20)
        bar((236,39,602),(154,39,991),9,steel)
        bar((154,39,982),(154,39,1017),23,tyre)

    # Unsupported cloth dips between bows. Leave the cabin hollow.
    roof=[]
    for (a,b),(u,v) in zip(BOWS,BOWS[1:]):
        for k in range([6,3,1][lod]):
            t=k/[6,3,1][lod]
            x=a+(u-a)*t
            z=b+(v-b)*t-min(16,(u-a)*.035)*sin(t*pi)
            roof.append((x,z))
    roof.append(BOWS[-1])
    def section(x,h):
        half=[(0,0),(275,6),(520,18),(614,27),(669,39),(703,65),(721,97),(727,125)]
        path=[(-y,z) for y,z in half[:0:-1]]+half
        return [(x,y,h-z) for y,z in path]+[(x,.983*y,h-z-12) for y,z in path[::-1]]
    sweep([section(x,h) for x,h in roof],cloth)
    # Front header wraps down over the screen and runs into the rain gutters.
    crown=section(441,1933)[:15]
    profile=[(x,y,z) for x,y,z in crown if abs(y)<711]
    panel(profile+[(441,700,1843),(441,-700,1843)],(-54,0,0),cloth)
    for s in sides:
        box(-94,s*689,1850,1034,61,63,shade,12)
        bar((-137,s*690,1291),(-137,s*682,1837),28,shade)
        bar((-820,s*703,1321),(-594,s*675,1835),23,paint)
        bar((595,s*710,1306),(364,s*675,1824),27,paint)
        # Closing fillet between rear quarter curtain and the window frame.
        panel([(-919,s*733,1290),(-846,s*733,1290),(-560,s*690,1852),
               (-634,s*690,1852)],(0,-s*43,0),paint)
        panel([(620,s*733,1290),(693,s*733,1290),(430,s*688,1852),
               (365,s*688,1852)],(0,-s*43,0),paint)
    box(-1687,0,1868,99,1350,102,cloth,26)
    for s in sides:
        curtain=[]
        for i in range([36,14,6][lod]+1):
            t=i/[36,14,6][lod]
            left=-1750+t*44
            right=-598-t*355
            w=721+64*t+7*sin(t*tau)
            row=[(left,694*s,1905-t*626)]
            for j in range([24,10,5][lod]+1):
                u=j/[24,10,5][lod]
                x=left+(right-left)*u
                ripple=sin(u*27+t*8)*5+sin(t*21-u*12)*4
                row.append((x,s*(w+ripple),1905-t*626))
            row.append((right,s*694,1905-t*626))
            curtain.append(row)
        sweep(curtain,cloth)
        if mid:
            rail([(x,s*727,h-123) for x,h in roof],9,cloth)
            for index in (1,-2):
                rail([a[index] for a in curtain],8,cloth)
            rail(curtain[-1],9,cloth)
            win=rounded([(-1550,1391),(-951,1391),(-725,1798),(-1550,1798)],58)
            points=[(x,s*(757+(1800-z)*.119),z) for x,z in win]
            panel(points,(0,s*5,0),pane)
            rail([(x,y+s*8,z) for x,y,z in points],13,cloth,9,True)
            for x in range(-1625,-945,136):
                bar((x,s*804,1248),(x,s*800,1301),7,leather)
                bar((x,s*805,1246),(x,s*820,1246),10,trim)
    if fine:
        for x,h in BOWS[1:-1]:
            rail(section(x,h)[:15],5,cloth)
    panel([(-1749,-712,1904),(-1749,712,1904),(-1700,781,1276),(-1700,-781,1276)],(22,0,0),cloth)
    if mid:
        window=[(-1719-(z-1280)*.08,y,z) for y,z in rounded([(-554,1433),(554,1433),(554,1801),(-554,1801)],52)]
        panel(window,(9,0,0),pane)
        rail(window,12,cloth,8,True)
    box(-1714,0,965,39,1118,584,shade,18)
    box(-1737,0,964,21,1092,560,paint,12)
    for s in sides:
        box(-1759,430*s,599,174,438,94,steel,20)
        box(-1695,667*s,885,68,111,184,steel,15)
        box(-1733,667*s,855,27,95,99,g.red,12)
        box(-1733,667*s,944,27,95,60,amber,12)
        bar((-1709,s*663,731),(-1731,s*663,731),33,g.red,20)
        if mid:
            for z in (777,1172):
                box(-1753,s*531,z,31,122,30,shade)
                bar((-1763,s*543,z-24),(-1763,s*543,z+24),12,steel)
    box(-1759,366,918,26,321,159,light,6)
    box(-1772,382,1077,102,133,78,shade,11)
    # Offset spare and carrier. Front and rear extremities define catalogue length.
    bar((-1700,-219,1052),(-1911,-219,1052),142,steel,24)
    count=[56,28,14][lod]
    sweep([[(x,-219+r*cos(tau*k/count),1052+r*sin(tau*k/count)) for k in range(count)]
           for x,r in [(-2012.5,225),(-2007,306),(-1983,354),(-1958,383),(-1840,383),(-1806,350),(-1782,281)]],tyre)
    if mid:
        # Vinyl spare cover with stitched bead and slight radial folds.
        sweep([[(x,-219+(r+2*sin(tau*k*7/count))*cos(tau*k/count),
                 1052+(r+2*sin(tau*k*7/count))*sin(tau*k/count)) for k in range(count)]
               for x,r in [(-2013,311),(-2005,344),(-1985,379),(-1963,392),(-1825,392),(-1805,378)]],gasket)
        ring((-2006,-219,1052),(0,1,0),(0,0,1),352,6,tyre,56)
        ring((-1830,-219,1052),(0,1,0),(0,0,1),391,6,tyre,56)
