"""Blender 4.2 asset library. One true-size XY sample plane per material."""
import bpy, json
from pathlib import Path

ART=Path(__file__).resolve().parents[2]/'art/pannonia-roads'
catalogue=json.loads((ART/'catalogue.json').read_text(encoding='utf8'))['materials']
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.name='Pannonia • 15 October 1985'
scene.unit_settings.system='METRIC'
scene.render.engine='CYCLES'
scene.view_settings.view_transform='Standard'

def material(m):
    key=m['id']
    label=f"{m['number']:02d}  {m['title']}"
    mat=bpy.data.materials.new(label)
    mat.use_nodes=True
    nodes=mat.node_tree.nodes
    link=mat.node_tree.links.new
    nodes.clear()
    def node(t,x,y,name=''):
        n=nodes.new('ShaderNode'+t)
        n.location=(x,y)
        n.label=name
        return n
    out=node('OutputMaterial',850,220)
    bs=node('BsdfPrincipled',480,220)
    link(bs.outputs[0],out.inputs['Surface'])
    uv=node('TexCoord',-1030,120)
    slots={}
    for j,kind in enumerate(('BaseColor','ORM','NormalGL','Height','Masks')):
        if kind not in m['maps']: continue
        tex=node('TexImage',-737,586-j*349,kind)
        tex.image=bpy.data.images.load(str(ART/m['maps'][kind]),check_existing=True)
        tex.image.colorspace_settings.name='sRGB' if kind=='BaseColor' else 'Non-Color'
        tex.extension='REPEAT' if m['repeat']!='none' else 'EXTEND'
        link(uv.outputs['UV'],tex.inputs['Vector'])
        slots[kind]=tex
    rgb=node('SeparateColor',-315,168,'Occlusion / Roughness / Metallic')
    link(slots['ORM'].outputs['Color'],rgb.inputs[0])
    cavity=node('MixRGB',38,494,'Subtle cavity tint')
    cavity.blend_type='MULTIPLY'
    cavity.inputs[0].default_value=.47
    link(slots['BaseColor'].outputs['Color'],cavity.inputs[1])
    link(rgb.outputs[0],cavity.inputs[2])
    link(cavity.outputs[0],bs.inputs['Base Color'])
    link(rgb.outputs[1],bs.inputs['Roughness'])
    link(rgb.outputs[2],bs.inputs['Metallic'])
    if m['group'] in ('features','shapes'):
        link(slots['BaseColor'].outputs['Alpha'],bs.inputs['Alpha'])
    nm=node('NormalMap',-147,-168,'OpenGL +Y')
    link(slots['NormalGL'].outputs[0],nm.inputs['Color'])
    link(nm.outputs[0],bs.inputs['Normal'])
    slots['Height'].label='Optional relief  •  midpoint 0.5  •  scale 0.25 m'
    if 'Masks' in slots:
        slots['Masks'].label='Surface / paint / '+('wetness' if m['group']=='ribbons' else 'wear')
    nodes.active=slots['BaseColor']
    mat['Width and depth (m)']=m['metres']
    mat['Repeat']=m['repeat']
    mat['ID']=key
    mat.asset_mark()
    mat.asset_data.author='SAM3D'
    mat.asset_data.description=m['description']
    for tag in ('Pannonia','1985',m['group'],key):
        mat.asset_data.tags.new(tag)
    with bpy.context.temp_override(id=mat):
        assert 'FINISHED' in bpy.ops.ed.lib_id_load_custom_preview(filepath=str(ART/m['preview']))
    return mat

def samples():
    # Four separate scenes keep centimetre-scale repair details easy to inspect.
    for i,(key,cols) in enumerate([('ribbons',3),('surfaces',4),('shapes',4),('features',5)]):
        stage=bpy.data.scenes.new(key.title()) if i else scene
        stage.name=f'{i+1:02}  {key.title()}'
        stage.unit_settings.system='METRIC'
        stage.render.engine='CYCLES'
        stage.render.resolution_percentage=100
        stage.world=bpy.data.worlds.new(key+' sky')
        stage.world.color=(.365,.395,.453)
        models=[m for m in catalogue if m['group']==key]
        maxw=max(m['metres'][0] for m in models)*1.07
        rows=[models[j:j+cols] for j in range(0,len(models),cols)]
        width=cols*maxw
        heights=[max(m['metres'][1] for m in row)+maxw*.102 for row in rows]
        height=sum(heights)
        y=height/2
        for row,rh in zip(rows,heights):
            y-=rh/2
            for j,m in enumerate(row):
                mat=material(m)
                x=(j-(cols-1)*.5)*maxw
                w,h=m['metres']
                mesh=bpy.data.meshes.new(m['id'])
                mesh.from_pydata([(-w/2,-h/2,0),(w/2,-h/2,0),(w/2,h/2,0),(-w/2,h/2,0)],[],[(0,1,2,3)])
                mesh.update()
                uv=mesh.uv_layers.new()
                for slot,point in zip(uv.data,[(0,0),(1,0),(1,1),(0,1)]):slot.uv=point
                ob=bpy.data.objects.new(mat.name,mesh)
                stage.collection.objects.link(ob)
                ob.location=(x,y,0)
                ob.data.materials.append(mat)
                print('Loaded',m['id'],flush=True)
            y-=rh/2
        data=bpy.data.cameras.new(key+' review')
        cam=bpy.data.objects.new(key+' camera',data)
        stage.collection.objects.link(cam)
        cam.location=(0,0,max(width,height))
        data.type='ORTHO'
        data.ortho_scale=max(width,height)*1.054
        stage.camera=cam
        stage.render.resolution_x=2400
        stage.render.resolution_y=round(2400*height/width)
        light=bpy.data.lights.new(key+' daylight','SUN')
        light.energy=2.66
        sun=bpy.data.objects.new(light.name,light)
        stage.collection.objects.link(sun)
        sun.rotation_euler=(.56,-.76,0)
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type=='VIEW_3D':
                v=area.spaces.active
                v.overlay.show_overlays=False
                v.shading.type='SOLID'
                v.shading.light='FLAT'
                v.shading.color_type='TEXTURE'
                v.region_3d.view_perspective='CAMERA'
                v.region_3d.view_camera_zoom=0
    bpy.ops.file.pack_all()
    bpy.context.preferences.filepaths.save_version=0
    dest=str(ART/'Pannonia-Roads.blend')
    bpy.ops.wm.save_as_mainfile(filepath=dest,compress=True)
    bpy.ops.wm.open_mainfile(filepath=dest)
    materials=[m for m in bpy.data.materials if m.asset_data]
    assert len(materials)==len(catalogue) and len(bpy.data.scenes)==4
    assert all(m.preview and m.preview.image_size[0] for m in materials)
    bykey={m['id']:m for m in catalogue}
    for m in materials:
        item=bykey[m['ID']]
        images=[t.image for t in m.node_tree.nodes if t.type=='TEX_IMAGE']
        assert len(images)==len(item['maps'])
        assert all(im.packed_file and tuple(im.size)==tuple(item['pixels']) for im in images)
    print('Reopened',len(materials),'materials and',sum(len(m['maps']) for m in catalogue),'packed textures',flush=True)

if __name__=='__main__':samples()
