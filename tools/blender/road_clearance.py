"""Check static wheel clearances with mesh triangles in Blender world coordinates."""
import bpy
from pathlib import Path
from mathutils.bvhtree import BVHTree
folder=Path(__file__).resolve().parents[2]/'out/Fleet'
def surface(ob):
    vertices=[ob.matrix_world@v.co for v in ob.data.vertices]
    triangles=[t.vertices[:] for t in ob.data.loop_triangles]
    return BVHTree.FromPolygons(vertices,triangles,all_triangles=True),vertices,triangles

for key in 'technical p15 p18 p19 tzm_9t217 s75_transloader s125_transloader kub_transloader'.split():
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
            if min((v[j].x-centre.x)**2+(v[j].z-centre.z)**2 for j in f[b])>(.88*radius)**2:
                contacts.extend(points[j] for j in faces[a])
        if contacts:
            print(key,ob.name,'outer contacts',len(contacts)//3,tuple(round(k,3) for k in contacts[0]))
            count+=1
    print('Tyre contact',key,count,flush=True)
    assert hit_wheels>0 and count==0,key
