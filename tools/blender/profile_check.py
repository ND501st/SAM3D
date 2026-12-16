"""Check illustrated body, roof and wheel origins in the two authoring files."""
import bpy
import numpy as np
from pathlib import Path
base=Path(__file__).resolve().parents[2]/'out/Fleet'

def load(home):
    bpy.ops.wm.open_mainfile(filepath=str(home/'osa_9a33.blend'),load_ui=False)
    scene=bpy.context.scene
    scene.frame_set(1)
    def points(name):
        ob=scene.objects[name]
        xyz=np.empty(3*len(ob.data.vertices),'f')
        ob.data.vertices.foreach_get('co',xyz)
        world=np.array(ob.matrix_world)
        return xyz.reshape(-1,3)@world[:3,:3].T+world[:3,3]
    body=points('Hull')
    wheels=np.array([scene.objects['Wheel_'+side+'_%02d'%j].matrix_world.translation
                    for side in ('L','R') for j in range(3)])
    roof=np.array([scene.objects[n].matrix_world.translation for n in ('Rack','Crown')])
    np.testing.assert_allclose(roof[0,:2],roof[1,:2],atol=1.e-5)
    x,y,z=body.T
    belt=body[(abs(x)<1)&(z>1.22)&(z<1.53)]
    width=np.ptp(belt[:,1])
    # The rearmost trim must clear the raised lip on the deck in the review pose.
    high=points('Rack')
    back=high[high[:,0]<-2.76]
    deck=body[x< -2.76]
    clearance=back[:,2].min()-deck[:,2].max()
    print('Carrier',round(np.ptp(x),4),'belt',round(width,4),'span',round(np.ptp(wheels[:,0]),4),
          'track',round(np.ptp(wheels[:,1]),4),'rear visual clearance',round(clearance,4))
    return wheels,roof,clearance

_,old,_=load(base/'Profile/Before')
wheels,roof,gap=load(base)
np.testing.assert_allclose(np.ptp(wheels,axis=0),[5.4,2.275,0],atol=.0001)
np.testing.assert_allclose(roof[:,0]-old[:,0],[-.106,-.106],atol=.0001)
assert gap>0
print('PASS paired display pivots, axle spacing and static rear deck gap')
