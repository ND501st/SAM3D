"""Fixed frame proof of the PU-12M mast travel and the roof attachment."""
import bpy
from pathlib import Path
from mathutils import Vector
folder=Path(__file__).resolve().parents[2]/'out/Fleet'
bpy.ops.wm.open_mainfile(filepath=str(folder/'pu12m.blend'),load_ui=False)
sc=bpy.context.scene
sc.render.film_transparent=True
sc.render.image_settings.color_mode='RGBA'
sc.objects['Studio floor'].hide_render=True
sc.cycles.samples=4
sc.cycles.max_bounces=1
sc.world.color=(.34,.36,.38)
sc.view_settings.exposure=.7
cam=sc.camera
cam.data.type='ORTHO'
pole=sc.objects['Lift_08']
tips=[]
for i,frame in enumerate([1,33.5,61,88.5,121]):
    sc.frame_set(int(frame),subframe=frame-int(frame))
    bpy.context.view_layer.update()
    tips.append(tuple(pole.matrix_world.translation))
    for kind,aim,offset,w,h,span in [
        ('pole',Vector((0,0,7.97)),(4,-24,1.25),600,1080,17.6),
        ('collar',Vector((tips[0][0],tips[0][1],2.54)),(1.3,-3,1),815,560,2.35)]:
        cam.location=aim+Vector(offset)
        cam.rotation_euler=(-Vector(offset)).to_track_quat('-Z','Y').to_euler()
        cam.data.ortho_scale=span
        sc.render.resolution_percentage=100
        sc.render.resolution_x=w
        sc.render.resolution_y=h
        sc.render.filepath=str(folder/'Studio'/('%s-%d.png'%(kind,i)))
        bpy.ops.render.render(write_still=True)
print(tips)
assert all((Vector(a)-Vector(b)).length<1e-4 for a,b in zip(tips,tips[::-1]))
assert abs(2*tips[1][2]-tips[0][2]-tips[2][2])<.01
