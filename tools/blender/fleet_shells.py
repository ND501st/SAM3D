"""Check separate closed shells even when other shells in the same mesh wind correctly."""
from pathlib import Path
import bpy
import numpy as np
folder=Path(__file__).resolve().parents[2]/'out/Fleet'
total=0
failures=0
for path in sorted(folder.glob('*.blend')):
    bpy.ops.wm.open_mainfile(filepath=str(path),load_ui=False)
    for ob in bpy.context.scene.objects[path.stem].children:
        mesh=ob.data
        points=np.empty((len(mesh.vertices),3),'f')
        mesh.vertices.foreach_get('co',points.ravel())
        mesh.calc_loop_triangles()
        tri=np.empty((len(mesh.loop_triangles),3),'i')
        mesh.loop_triangles.foreach_get('vertices',tri.ravel())
        # Each original shell has its own run of faces and vertices. No welding across panels.
        right=np.minimum.accumulate(tri.min(axis=1)[::-1])[::-1]
        left=np.maximum.accumulate(tri.max(axis=1))
        starts=np.r_[0,np.flatnonzero(left[:-1]<right[1:])+1]
        a,b,c=points.astype('d')[tri].transpose(1,0,2)
        signed=np.add.reduceat(np.sum(np.cross(b-a,c-a)*a,axis=1),starts)/6
        total+=len(starts)
        if np.any(signed<=0):
            failures+=1
            print('REVERSED',path.stem,ob.name,int(np.sum(signed<=0)),float(np.min(signed)),flush=True)
print('Examined',total,'shells')
assert total>0 and not failures,failures
