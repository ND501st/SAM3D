"""Blender 4.2 in background mode. Reimport the shipping GLBs for inspection."""
import bpy
from mathutils import Vector
import sys
import math
import json
from pathlib import Path

ART = Path(__file__).resolve().parents[3] / 'art/pannonia-props'
args = sys.argv[sys.argv.index('--') + 1:]
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.unit_settings.system = 'METRIC'
scene.render.engine = 'CYCLES'
scene.cycles.samples = 7 if 'draft' in args else 14
scene.cycles.use_denoising = True
scene.cycles.max_bounces = 3
scene.cycles.diffuse_bounces = 2
scene.cycles.use_adaptive_sampling = True
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = 'PNG'
scene.view_settings.view_transform = 'AgX'
scene.view_settings.look = 'AgX - Medium High Contrast'
world = bpy.data.worlds.new('Daylight')
scene.world = world
world.use_nodes = True
bg = world.node_tree.nodes['Background']
bg.inputs['Color'].default_value = (.73, .83, 1., 1.)
bg.inputs['Strength'].default_value = .66
bpy.ops.object.light_add(type='SUN', location=(0, 0, 60))
sun = bpy.context.object
sun.name = 'Afternoon'
sun.data.energy = 3.15
sun.data.color = (1., .87, .713)
sun.data.angle = .095
sun.rotation_euler = Vector((.61, .88, -1.12)).to_track_quat('-Z', 'Y').to_euler()
bpy.ops.object.camera_add()
camera = bpy.context.object
scene.camera = camera
camera.data.type = 'ORTHO'
camera.data.clip_end = 1600
bpy.ops.mesh.primitive_plane_add(size=1500)
floor = bpy.context.object
floor.name = 'Studio floor'
m = bpy.data.materials.new('Chalk floor')
m.use_nodes = True
m.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value = (.495, .48, .43, 1.)
floor.data.materials.append(m)
floor.hide_select = True
floor.location.z = -.007


def fit(objects, angle=32, elevation=21, pad=1.18):
    rot = Vector((-math.sin(math.radians(angle)), math.cos(math.radians(angle)),
                  -math.tan(math.radians(elevation)))).to_track_quat('-Z', 'Y')
    camera.rotation_euler = rot.to_euler()
    # Frame on actual projected vertices, not the corners of a bounding cube.
    ps = [rot.inverted() @ (o.matrix_world @ v.co) for o in objects for v in o.data.vertices]
    low = Vector(tuple(min(p[i] for p in ps) for i in range(3)))
    high = Vector(tuple(max(p[i] for p in ps) for i in range(3)))
    camera.location = rot @ ((low + high) * .5 + Vector((0, 0, 270)))
    d = high - low
    camera.data.ortho_scale = max(d.x, d.y * scene.render.resolution_x / scene.render.resolution_y) * pad


def show(name):
    out = ART.parents[1] / 'build/props/draft' if {'draft', 'back'}.intersection(args) else ART/'renders'
    out.mkdir(exist_ok=True)
    scene.render.filepath = str(out / (name + '.png'))
    bpy.ops.render.render(write_still=True)


def load(key):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=str(ART / 'models' / (key + '.glb')), merge_vertices=True)
    new = list(set(bpy.data.objects) - before)
    col = bpy.data.collections.new(key)
    scene.collection.children.link(col)
    for o in new:
        for c in list(o.users_collection):
            c.objects.unlink(o)
        col.objects.link(o)
    geo = [o for o in new if o.type == 'MESH']
    for o in geo:
        assert o.data.uv_layers and o.data.color_attributes and o.data.materials, o.name
        for slot in o.material_slots:
            name = slot.material.name.split('.')[0]
            slot.material = bpy.data.materials[name]
    return next(o for o in new if not o.parent), geo, col


catalogue = json.loads((ART / 'catalogue.json').read_text(encoding='utf-8'))['models']


def verify(model, objs):
    tris = sum(len(o.data.polygons) for o in objs)
    assert len(objs) == model['parts'] and tris == model['triangles'], (model['id'], tris)
    b = [o.matrix_world @ Vector(p) for o in objs for p in o.bound_box]
    assert abs(min(v.z for v in b)) < .001
    for i, expected in enumerate(model['size_m']):
        assert abs(max(v[i] for v in b) - min(v[i] for v in b) - expected) < .002
    print('Checked', model['id'], tris, flush=True)


def gallery():
    """Place prop collections in twenty rows at true scale in the review scene."""
    import numpy as np
    from mathutils import Matrix

    groups = {k:f'{i:02}  {v}' for i,(k,v) in enumerate(json.loads((ART/'catalogue.json').read_text())['groups'].items(),1)}
    azimuth, slope = math.radians(28), math.radians(33)
    yaw = Matrix.Rotation(azimuth, 3, 'Z')
    rot = yaw @ Matrix.Rotation(math.pi / 2 - slope, 3, 'X')
    items = []
    for category, label in groups.items():
        parent = bpy.data.collections.new(label)
        scene.collection.children.link(parent)
        for model in catalogue:
            if model['category'] != category:
                continue
            key = model['id']
            root, objs, col = load(key)
            verify(model, objs)
            scene.collection.children.unlink(col)
            parent.children.link(col)
            root.name = model['title']
            root.empty_display_size = .12
            root['Theme'] = model['group']
            root['Triangle count'] = model['triangles']
            root['Catalogue number'] = model['number']
            col.name = f"{model['number']:03}  {model['title']}"
            col.asset_mark()
            col.asset_data.description = model['group'] + ' / ' + model['title']
            col.asset_data.author = 'SAM3D'
            col.asset_data.tags.new(category)
            col.asset_data.tags.new('Pannonia')
            for tag in model['materials']: col.asset_data.tags.new(tag)
            with bpy.context.temp_override(id=col):
                status = bpy.ops.ed.lib_id_load_custom_preview(filepath=str(ART/'renders'/(key+'.png')))
                assert 'FINISHED' in status, key
            mins, maxs = [], []
            for obj in objs:
                obj.name = key.capitalize() + '  ·  ' + obj.name.split('.')[0]
                coords = np.empty(len(obj.data.vertices)*3, dtype=np.float32)
                obj.data.vertices.foreach_get('co', coords)
                tf = rot.transposed().to_4x4() @ obj.matrix_world
                pts = coords.reshape((-1,3)) @ np.array(tf.to_3x3()).T + np.array(tf.translation)
                mins.append(pts[:,:2].min(axis=0))
                maxs.append(pts[:,:2].max(axis=0))
            lo, hi = np.min(mins,axis=0), np.max(maxs,axis=0)
            items.append((root, col, (lo+hi)*.5, hi-lo))
            if len(items)%10 == 0:
                bpy.ops.outliner.orphans_purge(do_recursive=True)
    assert len(items)==200
    rows = [items[j:j+10] for j in range(0,200,10)]
    width = max(sum(d[0] for _,_,_,d in row) for row in rows)+10
    row_heights = [max(d[1] for _,_,_,d in row)+1.1 for row in rows]
    height = sum(row_heights)
    top = height*.5
    for row,h in zip(rows,row_heights):
        gap = (width - sum(d[0] for _,_,_,d in row))/10
        left = -width*.5
        for root,col,ctr,d in row:
            px,py = left+(d[0]+gap)/2-ctr[0], top-h/2-ctr[1]
            root.location = yaw @ Vector((px, py/math.sin(slope), 0))
            col.instance_offset = root.location
            left += d[0]+gap
        top -= h
    scene.name = 'Pannonia  /  200 scenery objects'
    camera.rotation_euler = rot.to_euler()
    camera.location = rot @ Vector((0,0,181))
    camera.data.ortho_scale = max(width,height)*1.045
    scene.render.resolution_x = 2400
    scene.render.resolution_y = round(2400*height/width)
    bpy.context.view_layer.update()
    bpy.ops.object.select_all(action='DESELECT')
    bpy.context.view_layer.objects.active = None
    bpy.ops.outliner.orphans_purge(do_recursive=True)
    bpy.ops.file.pack_all()
    images = [im for im in bpy.data.images if im.type=='IMAGE']
    assert len(images)==36 and all(i.packed_file for i in images), [i.name for i in images]
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type=='VIEW_3D':
                space=area.spaces.active
                space.overlay.show_overlays=False
                space.clip_end=2300
                space.region_3d.view_distance=48
                space.region_3d.view_location=(0,0,5)
                space.region_3d.view_perspective='CAMERA'
                space.region_3d.view_camera_zoom=0
                space.shading.type='MATERIAL'
    scene.render.filepath='//renders/gallery.png'
    bpy.context.preferences.filepaths.save_version=0
    target = str(ART/'Pannonia-Props.blend')
    bpy.ops.wm.save_as_mainfile(filepath=target, compress=True)
    bpy.ops.wm.open_mainfile(filepath=target)
    loaded=bpy.context.scene
    assert len([i for i in bpy.data.images if i.type=='IMAGE' and i.packed_file])==36
    assets = [c for c in bpy.data.collections if c.asset_data]
    assert len(assets)==200
    for col in assets:
        root=next(o for o in col.objects if not o.parent)
        model=catalogue[root['Catalogue number']-1]
        assert (col.instance_offset-root.location).length<.001
        assert sum(len(o.data.polygons) for o in col.objects if o.type=='MESH')==model['triangles']
        assert col.preview and col.preview.image_size[0]>0, col.name
    print('Reopened 200 collections with previews and 36 packed maps', flush=True)
    if 'overview' in args:
        loaded.cycles.samples=6
        loaded.render.resolution_percentage=90
        loaded.render.filepath=str(ART/'renders/gallery.png')
        bpy.ops.render.render(write_still=True)



if __name__=='__main__':
    if 'scenes' in args:
        sys.path.insert(0,str(Path(__file__).resolve().parent))
        from scenes import SCENES
        scene.render.resolution_x, scene.render.resolution_y = (1050,560) if 'draft' in args else (2220,1184)
        scene.cycles.samples=5 if 'draft' in args else 13
        floor.location.z=-.0015
        sun.data.angle=.073
        sun.rotation_euler=Vector((.59,.57,-1.02)).to_track_quat('-Z','Y').to_euler()
        floor.active_material.node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value=(.62,.553,.431,1.)
        for name,arrangement in SCENES.items():
            if name not in args and 'all' not in args:
                continue
            objects,collections=[],[]
            for number,x,y,angle,*lift in arrangement:
                root,parts,col=load(catalogue[number-1]['id'])
                root.rotation_euler.z=math.radians(angle)
                root.location=(x,y,lift[0] if lift else 0)
                objects.extend(parts)
                collections.append(col)
            bpy.context.view_layer.update()
            fit(objects,{'Farmyard':24,'Market':23,'Stockyard':29}[name],24,1.113)
            show(name)
            for c in collections: c.hide_render=True
    elif 'save' in args:
        gallery()
    else:
        for model in catalogue:
            key = model['id']
            if not {'all',str(model['number']),model['category'],key}.intersection(args):
                continue
            root, objs, col = load(key)
            verify(model, objs)
            angle, el = model['view']
            scene.render.resolution_x, scene.render.resolution_y = 720, 576
            scene.cycles.samples = 7
            if 'hero' in args:
                scene.render.resolution_x, scene.render.resolution_y = 1440,1152
                scene.cycles.samples=14
            fit(objs,angle,el,1.16)
            show(key)
            col.hide_render = True
            if model['number'] % 10 == 0:
                bpy.ops.outliner.orphans_purge(do_recursive=True)
