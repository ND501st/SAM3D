"""Check static wheel clearances with mesh triangles in Blender world coordinates."""
import bpy,sys
from pathlib import Path
from mathutils.bvhtree import BVHTree
folder=Path(__file__).resolve().parents[2]/'out/Fleet'
def surface(ob):
    vertices=[ob.matrix_world@v.co for v in ob.data.vertices]
    triangles=[t.vertices[:] for t in ob.data.loop_triangles]
    return BVHTree.FromPolygons(vertices,triangles,all_triangles=True),vertices,triangles

keys='osa_9a33 dummy_osa kub_launcher kub_radar strela10 p40 t55 bmp1 btr60 zsu_23_4 strela1_9p31 m1 m60a3 leopard1 leopard2 m2 m3 marder m113 m109 m110 mlrs t72 t64 bmp2 bmp1_warsaw_pact btr70 2s1 2s3 sk105 saurer_4k4f t55_rebels btr60_rebels'.split()
failures=[]
if '--' in sys.argv:keys=sys.argv[sys.argv.index('--')+1:]
for key in keys:
    bpy.ops.wm.open_mainfile(filepath=str(folder/(key+'.blend')),load_ui=False)
    sc=bpy.context.scene
    sc.frame_set(1)
    hull,points,faces=surface(sc.objects['Hull'])
    count=0
    hit_wheels=0
    for ob in sc.objects[key].children:
        if not ob.name.startswith('Wheel_'):continue
        hit_wheels+=1
        tree,v,f=surface(ob)
        # Examine only the tyre envelope. Inboard hubs overlap the axle on purpose.
        centre=ob.matrix_world.translation
        radius=max((q.x-centre.x)**2+(q.z-centre.z)**2 for q in v)**.5
        contacts=[]
        for a,b in hull.overlap(tree):
            # A triangulated end cap spans the axle despite all its vertices being on the rim.
            if max(v[j].y for j in f[b])-min(v[j].y for j in f[b])<1e-6:continue
            if min((v[j].x-centre.x)**2+(v[j].z-centre.z)**2 for j in f[b])>(.88*radius)**2:
                contacts.extend(points[j] for j in faces[a])
        if contacts:
            print(key,ob.name,'outer contacts',len(contacts)//3,tuple(round(k,3) for k in contacts[0]))
            count+=1
    print('Tyre contact',key,count,flush=True)
    if not hit_wheels or count:failures.append(key)
assert not failures,failures
