"""Render a clean high three-quarter clay study. Uses the same source blend as GLB."""
import bpy,json
from pathlib import Path
import numpy as np
from mathutils import Vector
base=Path(__file__).resolve().parents[2]/'out/Fleet'
folder=base/'Profile'
for key in dict.fromkeys(v['id'] for v in json.loads((folder/'cameras.json').read_text()).values()):
    bpy.ops.wm.open_mainfile(filepath=str(base/(key+'.blend')),load_ui=False)
    sc=bpy.context.scene
    sc.frame_set(1)
    sc.cycles.samples=3
    sc.cycles.max_bounces=1
    sc.render.resolution_x=1008
    sc.render.resolution_y=630
    sc.world.color=(.39,.41,.44)
    sc.render.film_transparent=True
    sc.render.image_settings.color_mode='RGBA'
    sc.objects['Studio floor'].hide_render=True
    white=bpy.data.materials.new('Chalk')
    white.diffuse_color=(.54,.527,.481,1)
    white.roughness=.84
    for o in sc.objects[key].children:
        for slot in o.material_slots:slot.material=white
    cam=sc.camera
    cam.data.type='ORTHO'
    cam.location=(29,37,22)
    cam.rotation_euler=(-cam.location).to_track_quat('-Z','Y').to_euler()
    rot=cam.rotation_euler.to_matrix().transposed()
    pts=np.array([tuple(rot@(o.matrix_world@Vector(p))) for o in sc.objects[key].children for p in o.bound_box])
    mid=(pts.max(0)+pts.min(0))*.5
    cam.location+=rot.transposed()@Vector((mid[0],mid[1],0))
    w,h,z=pts.max(0)-pts.min(0)
    cam.data.ortho_scale=max(w,h*1.6)*1.047
    sc.render.filepath=str(folder/('clay-'+key+'.png'))
    bpy.ops.render.render(write_still=True)
