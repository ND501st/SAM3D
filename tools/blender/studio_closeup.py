"""Use the same display group as the game for a close-up turntable of one piece of exterior art."""
from pathlib import Path
import bpy,bmesh,struct,math
from mathutils import Vector
root=Path(__file__).resolve().parents[2]
folder=root/'out/Fleet'
study=folder/'Studio'
st=(root/'build/placement/runtime/fleet_kub_transloader.stage').read_bytes()
_,_,x,y,z,_=struct.unpack_from('<ii3fi',st,16)
pivot=Vector((x,-y,z))
start,count=struct.unpack_from('<II',st,56)
bpy.ops.wm.open_mainfile(filepath=str(folder/'kub_transloader.blend'),load_ui=False)
sc=bpy.context.scene
sc.frame_set(1)
rack=sc.objects['Rack']
for ob in sc.objects:
    if ob.type=='MESH':ob.hide_render=ob!=rack
mesh=rack.data
bm=bmesh.new()
bm.from_mesh(mesh)
f=0
cut=[]
for poly in bm.faces:
    if not start<=f<start+count:cut.append(poly)
    f+=len(poly.verts)-2
bmesh.ops.delete(bm,geom=cut,context='FACES')
assert sum(len(p.verts)-2 for p in bm.faces)==count
bm.to_mesh(mesh)
bm.free()
sc.render.film_transparent=True
sc.render.image_settings.color_mode='RGBA'
sc.cycles.samples=5
sc.cycles.max_bounces=2
sc.world.color=(.36,.39,.42)
sc.view_settings.exposure=.84
cam=sc.camera
cam.data.type='ORTHO'
for name,offset,span in [('side',(0,-1,0),6.15),('top',(0,0,1),6.15),('turn',(.79,-.48,.31),4.05),
                         ('front',(1,0,0),1.41),('rear',(-1,0,0),1.41)]:
    cam.location=pivot+Vector(offset)*11
    cam.rotation_euler=(-Vector(offset)).to_track_quat('-Z','Y').to_euler()
    if name=='top':cam.rotation_euler=(0,0,0)
    cam.data.ortho_scale=span
    sc.render.resolution_percentage=100
    sc.render.resolution_x=1560 if span>2 else 660
    sc.render.resolution_y=410 if name in ('side','top') else 710 if span>2 else 660
    sc.render.filepath=str(study/('art-'+name+'.png'))
    bpy.ops.render.render(write_still=True)
