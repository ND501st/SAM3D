"""UAZ soft top. Body coordinates in mm, +X forward, +Y left, +Z up.

Published dimensions set the stance. Body stations read from the UAZ
historical side elevation are estimates, rounded and checked on photographs.
H86018 is open at the back. Its roof and front guard do not apply.
"""
LENGTH, WIDTH, HEIGHT = 4025, 1785, 2015
TRACK, BASE, OVERHANG = 1445, 2380, 680
FRONT = LENGTH/2 - OVERHANG
REAR = FRONT - BASE
HUB = 388
# Lower painted edge, from back to front. The front and rear openings have
# different shoulders. Repeated stations soften the radiused pressings.
ARCH = [(-1670,552),(-1560,554),(-1515,565),(-1482,600),(-1390,740),
        (-1360,778),(-1330,804),(-1280,823),(-1220,830),(-878,837),
        (-835,830),(-790,810),(-753,775),(-581,496),(-554,465),
        (-517,451),(-455,447),(682,447),(732,456),(766,487),
        (969,823),(995,856),(1034,880),(1083,890),(1517,895),
        (1566,888),(1601,870),(1632,838),(1722,684),(1748,663),
        (1786,657),(1840,657)]
BOWS=[(-1753,1925),(-1700,1978),(-1570,2008),(-990,2015),
      (-212,2002),(150,1978),(441,1933)]
# Corners of the glazed area in profile, before the corner fillets.
WINDOWS=[[(543,1351),(333,1810),(-58,1810),(-58,1351)],
         [(-177,1351),(-177,1810),(-569,1810),(-793,1351)]]
def arch(x):
    for (u,h),(v,k) in zip(ARCH,ARCH[1:]):
        if u<=x<=v:
            return h+(k-h)*(x-u)/(v-u)
    raise ValueError(x)

def check():
    assert FRONT-REAR==2380 and FRONT+OVERHANG==2012.5
    assert all(b[0]>a[0] for a,b in zip(ARCH,ARCH[1:]))
    for x in (REAR,FRONT):
        for dx in range(-388,389):
            assert arch(x+dx)>HUB+(388**2-dx*dx)**.5+20
    assert max(z for x,z in BOWS)==HEIGHT
    assert max(x for x,z in WINDOWS[1])<min(x for x,z in WINDOWS[0])
    assert TRACK+220 < WIDTH

if __name__=='__main__':
    check()
