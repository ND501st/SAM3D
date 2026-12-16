"""Blender 4.2 in background mode. Reimport the shipping GLBs for inspection."""
import bpy
from mathutils import Vector
import sys
import math
import json
from pathlib import Path

ART = Path(__file__).resolve().parents[3] / 'art/pannonia'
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
    out = ART / ('draft' if {'draft', 'back'}.intersection(args) else 'renders')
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
    """Place building collections in ten rows at true scale in the review scene."""
    import numpy as np
    from mathutils import Matrix

    groups = {'village': '01  Villages', 'town': '02  Towns', 'city': '03  Cities',
              'farm': '04  Farms', 'industrial': '05  Industry'}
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
            root.empty_display_size = .75
            root['Place study'] = model['place']
            root['Triangle count'] = model['triangles']
            root['Catalogue number'] = model['number']
            col.name = f"{model['number']:03}  {model['title']}"
            col.asset_mark()
            col.asset_data.description = model['place'] + ' / ' + model['title']
            col.asset_data.author = 'SAM3D'
            col.asset_data.tags.new(category)
            col.asset_data.tags.new('Pannonia')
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
    assert len(items)==100
    rows = [items[j:j+10] for j in range(0,100,10)]
    width = max(sum(d[0] for _,_,_,d in row) for row in rows)+48
    row_heights = [max(d[1] for _,_,_,d in row)+7.5 for row in rows]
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
    scene.name = 'Pannonia  /  100 exteriors'
    camera.rotation_euler = rot.to_euler()
    camera.location = rot @ Vector((0,0,795))
    camera.data.ortho_scale = width*1.032
    scene.render.resolution_x = 3200
    scene.render.resolution_y = round(3200*height/width)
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
                space.region_3d.view_distance=305
                space.region_3d.view_location=(0,0,5)
                space.region_3d.view_perspective='CAMERA'
                space.region_3d.view_camera_zoom=0
                space.shading.type='MATERIAL'
    scene.render.filepath='//renders/gallery.png'
    bpy.context.preferences.filepaths.save_version=0
    target = str(ART/'Pannonia.blend')
    bpy.ops.wm.save_as_mainfile(filepath=target, compress=True)
    bpy.ops.wm.open_mainfile(filepath=target)
    loaded=bpy.context.scene
    assert len([i for i in bpy.data.images if i.type=='IMAGE' and i.packed_file])==36
    assets = [c for c in bpy.data.collections if c.asset_data]
    assert len(assets)==100
    for col in assets:
        root=next(o for o in col.objects if not o.parent)
        model=catalogue[root['Catalogue number']-1]
        assert (col.instance_offset-root.location).length<.001
        assert sum(len(o.data.polygons) for o in col.objects if o.type=='MESH')==model['triangles']
        assert col.preview and col.preview.image_size[0]>0, col.name
    print('Reopened 100 collections with previews and 36 packed maps', flush=True)
    if 'overview' in args:
        loaded.cycles.samples=6
        loaded.render.resolution_percentage=90
        loaded.render.filepath=str(ART/'renders/gallery.png')
        bpy.ops.render.render(write_still=True)


# Detail views of the shipped geometry. Distances in metres.
details = {
    'longhouse': ((7.6, -.34, 2.5), 61, 13, 10.02),
    'market': ((-1.18, -5.54, 3.472), 23, 9, 10.5),
    'works': ((-9.54, -9.62, 4.259), -32, 14, 12.2),
    'silos': ((1.09, -1.241, 15.787), 38, 22, 13.664),
}


def close_up(key):
    centre, angle, el, width = details[key]
    camera.data.type = 'PERSP'
    camera.data.lens = 62
    direction = Vector((math.sin(math.radians(angle)), -math.cos(math.radians(angle)),
                        math.tan(math.radians(el)))).normalized()
    camera.location = Vector(centre) + direction * width * camera.data.lens / camera.data.sensor_width
    camera.rotation_euler = (-direction).to_track_quat('-Z', 'Y').to_euler()
    scene.render.resolution_x, scene.render.resolution_y = 1440, 1020
    show(key + '_detail')


if __name__ == '__main__':
    if 'save' in args:
        gallery()
    else:
        for model in catalogue:
            key = model['id']
            if 'batch' in args and model['number'] <= 9:
                continue
            if key not in args and 'all' not in args and model['category'] not in args:
                continue
            root, objs, col = load(key)
            verify(model, objs)
            if 'both' in args and key in details:
                close_up(key)
                camera.data.type = 'ORTHO'
            if 'detail' in args:
                if key in details:
                    close_up(key)
                col.hide_render = True
                continue
            back = 'back' in args
            angle, el = model['view']
            scene.render.resolution_x = 650 if back else (850 if 'draft' in args else 1600)
            if 'batch' in args:
                scene.cycles.samples = 5
                scene.render.resolution_x = 816
            scene.render.resolution_y = int(scene.render.resolution_x * .78)
            if back:
                scene.cycles.samples = 4
                angle += 180
                sun.rotation_euler = Vector((-.61, -.88, -1.12)).to_track_quat('-Z', 'Y').to_euler()
            fit(objs, angle, el, 1.145)
            show(key + ('_back' if back else ''))
            col.hide_render = True
