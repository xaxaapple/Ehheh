# Run: blender --background --python tools/convert_assets.py -- <assets_src> <out_dir>
# Converts the user's source models into compact GLBs (decimated, textures capped) for the game.
import bpy, sys, os, math
src, out = sys.argv[sys.argv.index("--")+1:][:2]
os.makedirs(out, exist_ok=True)

def reset(): bpy.ops.wm.read_factory_settings(use_empty=True)

def decimate_to(obj, target_tris):
    tris = sum(len(p.vertices)-2 for p in obj.data.polygons)
    if tris <= target_tris: return
    m = obj.modifiers.new("dec", 'DECIMATE'); m.ratio = max(0.001, target_tris/tris)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.modifier_apply(modifier=m.name)

def cap_textures(maxpx):
    for im in bpy.data.images:
        if im.size[0] > maxpx or im.size[1] > maxpx:
            im.scale(min(im.size[0], maxpx), min(im.size[1], maxpx))

def export(name, tris, maxpx):
    for o in [o for o in bpy.context.scene.objects if o.type not in ('MESH',)]:
        bpy.data.objects.remove(o, do_unlink=True)
    for o in bpy.context.scene.objects: decimate_to(o, tris)
    cap_textures(maxpx)
    bpy.ops.export_scene.gltf(filepath=os.path.join(out, name + ".glb"), export_format='GLB',
                              export_image_format='JPEG', export_apply=True)

jobs = [  # (name, loader, triangle budget, texture cap)
 ("knife",  lambda: bpy.ops.wm.obj_import(filepath=f"{src}/hunting_knife.obj"), 60000, 2048),
 ("table",  lambda: bpy.ops.wm.obj_import(filepath=f"{src}/format2.obj"),       80000, 4096),
 ("grenade",lambda: bpy.ops.wm.open_mainfile(filepath=f"{src}/RGD5_grenade.blend"), 40000, 2048),
 ("melon_cherry", lambda: bpy.ops.wm.open_mainfile(filepath=f"{src}/Watermelon and Cherries.blend"), 120000, 2048),
 ("fruits", lambda: bpy.ops.wm.open_mainfile(filepath=f"{src}/Fruits.blend"), 120000, 2048),
 ("lime",   lambda: bpy.ops.wm.open_mainfile(filepath=f"{src}/LIME.blend"),    60000, 2048),
]
for name, load, tris, px in jobs:
    try:
        reset(); load(); export(name, tris, px); print("OK", name)
    except Exception as e:
        print("FAIL", name, e)
