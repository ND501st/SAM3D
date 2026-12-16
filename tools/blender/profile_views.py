"""Render the same studio cameras with the revised scenery meshes."""
from pathlib import Path
import bpy,json,sys
from mathutils import Matrix
folder=Path(__file__).resolve().parents[2]/'out/Fleet'
study=folder/'Profile'
spec=json.loads((study/'cameras.json').read_text(encoding='utf8'))
old='--previous' in sys.argv
if '--' in sys.argv:
    spec={k:spec[k] for k in sys.argv[sys.argv.index('--')+1:] if k!='--previous'} or spec
for asset in sorted({v['id'] for v in spec.values()},key=lambda v:(v in ('2s1','saurer_4k4f'),v)):
    bpy.ops.wm.open_mainfile(filepath=str((study/'Before' if old else folder)/(asset+'.blend')),load_ui=False)
    sc=bpy.context.scene
    sc.frame_set(1)
    sc.cycles.samples=3 if asset=='osa_9a33' else 2
    sc.cycles.max_bounces=1
    from mathutils import Vector
    for lamp in list(sc.objects):
        if lamp.type=='LIGHT':
            lamp.hide_render=True
    for pos,power,width in [((6,6,8),430,6),((-6,4,6),360,5),((3,-5,7),460,6)]:
        bpy.ops.object.light_add(type='AREA',location=pos)
        light=bpy.context.object
        light.data.energy=power
        light.data.size=width
        light.rotation_euler=(Vector((0,0,1))-light.location).to_track_quat('-Z','Y').to_euler()
    bpy.ops.object.light_add(type="SUN")
    fill=bpy.context.object
    fill.data.energy=2.45
    fill.data.angle=.56
    sc.world.color=(.46,.49,.52)
    sc.view_settings.exposure=.55
    sc.render.film_transparent=True
    sc.render.image_settings.color_mode='RGBA'
    sc.objects['Studio floor'].hide_render=True
    cam=sc.camera
    cam.data.type='PERSP'
    cam.data.sensor_fit='HORIZONTAL'
    for key,row in spec.items():
        if row.get('id','uaz469')!=asset:continue
        w,h=row['size']
        sc.render.resolution_x=w*(2 if w==500 else 1)
        sc.render.resolution_y=h*(2 if w==500 else 1)
        cam.data.lens=row['focal']*cam.data.sensor_width/w
        cam.data.shift_y=row.get("shift_y",0)
        cam.matrix_world=Matrix(row['camera'])
        fill.rotation_euler=(Matrix(row['camera']).translation-Vector((0,0,1))).to_track_quat('Z','Y').to_euler()
        sc.render.filepath=str(study/(('old-' if old else 'new-')+key+'.png'))
        bpy.ops.render.render(write_still=True)
