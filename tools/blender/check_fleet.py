"""Reopen each Blender rig, check its moving nodes and produce portable animated GLB files."""
from pathlib import Path
import bpy
import numpy as np
import json
import struct
import sys

ROOT=Path(__file__).resolve().parents[2]
folder=ROOT/'out/Fleet'
selected=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
for path in sorted(folder.glob('*.blend')):
    key=path.stem
    if selected and key not in selected:
        continue
    bpy.ops.wm.open_mainfile(filepath=str(path),load_ui=False)
    scene=bpy.context.scene
    root=scene.objects[key]
    children=list(root.children)
    moving=[ob for ob in children if ob.animation_data and ob.animation_data.action]
    assert moving,key
    def pose(frame):
        scene.frame_set(frame)
        return np.asarray([np.asarray(obj.matrix_world) for obj in moving])
    start,mid,end=map(pose,(1,31,121))
    assert np.allclose(start,end,atol=1e-5),key
    assert (np.max(abs(start-mid),axis=(1,2))>.01).all(),key
    scene.frame_set(1)
    scene.frame_end=121
    bpy.ops.object.select_all(action='DESELECT')
    for ob in [root]+children:
        ob.select_set(True)
    bpy.context.view_layer.objects.active=root
    # Preserve the vertex coat, UVs and shared weathering maps in the self-contained GLB.
    glb=path.with_suffix('.glb')
    bpy.ops.export_scene.gltf(filepath=str(glb),export_format='GLB',use_selection=True,
        export_materials='EXPORT',export_vertex_color='ACTIVE',export_normals=True,
        export_animations=True,export_animation_mode='SCENE',export_force_sampling=True,
        export_anim_scene_split_object=False,export_apply=False,export_frame_range=True)
    with glb.open('rb') as f:
        magic,version,length,n,kind=struct.unpack('<4sIII4s',f.read(20))
        doc=json.loads(f.read(n))
    assert magic==b'glTF' and version==2 and length==glb.stat().st_size
    assert len(doc['animations'])==1 and len(doc['meshes'])==len(children)
    assert len(doc['images'])>=3 and 'normalTexture' in doc['materials'][0]
    assert 'metallicRoughnessTexture' in doc['materials'][0]['pbrMetallicRoughness']
    names={doc['nodes'][ch['target']['node']]['name'] for ch in doc['animations'][0]['channels']
           if ch['target']['path'] in ('rotation','translation')}
    assert all(ob.name in names for ob in moving)
    assert all('COLOR_0' in m['primitives'][0]['attributes'] for m in doc['meshes'])
    print('PASS',key,len(moving),flush=True)
