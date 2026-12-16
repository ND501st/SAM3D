"""Render the same fitted cameras with both the old and revised utility mesh."""
from pathlib import Path
import bpy,json,sys
from mathutils import Matrix
folder=Path(__file__).resolve().parents[2]/'out/Fleet'
study=folder/'Study'
spec=json.loads((study/'cameras.json').read_text(encoding='utf8'))
for asset in ('uaz469','motorcycle','ural_truck','atz_38'):
    if '--tanker' in sys.argv and asset!='atz_38':continue
    if '--other' in sys.argv and asset=='uaz469':continue
    for tag,src in [('old',folder/'Old'),('new',folder)]:
        if '--new-only' in sys.argv and tag=='old':continue
        bpy.ops.wm.open_mainfile(filepath=str(src/(asset+'.blend')),load_ui=False)
        sc=bpy.context.scene
        sc.frame_set(1)
        sc.cycles.samples=5
        from mathutils import Vector
        for lamp in list(sc.objects):
            if lamp.type=='LIGHT':
                lamp.hide_render=True
        for pos,power,width in [((4,4,5),1050,5),((-4,3,3),660,4),((1,-4,6),720,4)]:
            bpy.ops.object.light_add(type='AREA',location=pos)
            light=bpy.context.object
            light.data.energy=power
            light.data.size=width
            light.rotation_euler=(Vector((0,0,1))-light.location).to_track_quat('-Z','Y').to_euler()
        sc.view_settings.exposure=.65
        sc.render.film_transparent=True
        sc.render.image_settings.color_mode='RGBA'
        sc.objects['Studio floor'].hide_render=True
        cam=sc.camera
        cam.data.type='PERSP'
        cam.data.sensor_fit='HORIZONTAL'
        for key,row in spec.items():
            if row.get('id','uaz469')!=asset:continue
            w,h=row['size']
            sc.render.resolution_x=w*2
            sc.render.resolution_y=h*2
            cam.data.lens=row['focal']*cam.data.sensor_width/w
            cam.matrix_world=Matrix(row['camera'])
            sc.render.filepath=str(study/(tag+'-'+key+'.png'))
            bpy.ops.render.render(write_still=True)
