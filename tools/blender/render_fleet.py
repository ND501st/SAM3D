"""Refresh the review stills for existing scenes after a deferred generation."""
import bpy
from pathlib import Path
import sys
folder=Path(__file__).resolve().parents[2]/'out/Fleet'
selected=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
for path in sorted(folder.glob('*.blend'),key=lambda p:p.stat().st_mtime):
    if selected and path.stem not in selected:
        continue
    bpy.ops.wm.open_mainfile(filepath=str(path),load_ui=False)
    scene=bpy.context.scene
    scene.frame_set(1)
    scene.render.filepath=str(path.with_suffix('.png'))
    bpy.ops.render.render(write_still=True)
    print('STILL',path.stem,flush=True)
