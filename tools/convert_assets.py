# Run: blender --background --python tools/convert_assets.py -- <assets_src> <out_dir>
# Converts the user's source models into compact GLBs (decimated, textures capped) for the game.
import bpy, sys, os, math
src, out = sys.argv[sys.argv.index("--")+1:][:2]
os.makedirs(out, exist_ok=True)

def reset(): bpy.ops.wm.read_factory_settings(use_empty=True)

def decimate_to(obj, target_tris):
    if obj.data.users > 1: obj.data = obj.data.copy()
    tris = sum(len(p.vertices)-2 for p in obj.data.polygons)
    if tris <= target_tris: return
    m = obj.modifiers.new("dec", 'DECIMATE'); m.ratio = max(0.001, target_tris/tris)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.modifier_apply(modifier=m.name)

def cap_textures(maxpx):
    for im in bpy.data.images:
        if im.size[0] > maxpx or im.size[1] > maxpx:
            im.scale(min(im.size[0], maxpx), min(im.size[1], maxpx))

import json
def inventory(name):
    rows=[]
    for o in bpy.context.scene.objects:
        if o.type!='MESH': continue
        d=o.dimensions
        rows.append(dict(obj=o.name,tris=sum(len(p.vertices)-2 for p in o.data.polygons),
            dim=[round(d.x,3),round(d.y,3),round(d.z,3)],mats=[m.name for m in o.data.materials if m]))
    json.dump(rows,open(os.path.join(out,name+".inventory.json"),"w"),indent=1)

def pbr(mat, base=None, normal=None, rough=None, metal=None, color=None, metallic=0.0, roughness=0.5):
    mat.use_nodes=True; nt=mat.node_tree; b=nt.nodes.get("Principled BSDF") or nt.nodes.new("ShaderNodeBsdfPrincipled")
    def img(path, cs):
        n=nt.nodes.new("ShaderNodeTexImage"); n.image=bpy.data.images.load(path); n.image.colorspace_settings.name=cs; return n
    if color: b.inputs["Base Color"].default_value=color
    b.inputs["Metallic"].default_value=metallic; b.inputs["Roughness"].default_value=roughness
    if base and os.path.exists(base): nt.links.new(img(base,"sRGB").outputs["Color"], b.inputs["Base Color"])
    if rough and os.path.exists(rough): nt.links.new(img(rough,"Non-Color").outputs["Color"], b.inputs["Roughness"])
    if metal and os.path.exists(metal): nt.links.new(img(metal,"Non-Color").outputs["Color"], b.inputs["Metallic"])
    if normal and os.path.exists(normal):
        nm=nt.nodes.new("ShaderNodeNormalMap"); nt.links.new(img(normal,"Non-Color").outputs["Color"], nm.inputs["Color"]); nt.links.new(nm.outputs["Normal"], b.inputs["Normal"])

def fix_table():
    t=f"{src}/table_aiStandardSurface1_"
    for o in bpy.context.scene.objects:
        if o.type!='MESH': continue
        o.data.materials.clear(); m=bpy.data.materials.new("table")
        pbr(m, t+"BaseColor.png", t+"Normal.png", t+"Roughness.png", t+"Metalness.png"); o.data.materials.append(m)

def fix_knife():
    for o in bpy.context.scene.objects:
        if o.type!='MESH': continue
        for i,m in enumerate(o.data.materials):
            if m is None: continue
            if "blade" in m.name.lower(): pbr(m, color=(0.75,0.76,0.78,1), metallic=1.0, roughness=0.18)
            else: pbr(m, color=(0.05,0.03,0.02,1), roughness=0.55)

def unparent_all():
    # deep parent chains (e.g. ~100 seed spheres) blow the glTF exporter's recursion
    for o in list(bpy.context.scene.objects):
        if o.parent:
            m = o.matrix_world.copy(); o.parent = None; o.matrix_world = m

def simplify_materials():
    # fallback: flat Principled BSDF, keeping only the first image texture found as base color
    for mat in bpy.data.materials:
        if not mat.use_nodes: continue
        nt = mat.node_tree
        imgs = [n.image for n in nt.nodes if n.type == 'TEX_IMAGE' and n.image]
        col = (0.8, 0.8, 0.8, 1)
        b = nt.nodes.get("Principled BSDF")
        if b: col = tuple(b.inputs["Base Color"].default_value)
        for n in list(nt.nodes): nt.nodes.remove(n)
        out = nt.nodes.new("ShaderNodeOutputMaterial"); b = nt.nodes.new("ShaderNodeBsdfPrincipled")
        b.inputs["Base Color"].default_value = col
        nt.links.new(b.outputs["BSDF"], out.inputs["Surface"])
        if imgs:
            t = nt.nodes.new("ShaderNodeTexImage"); t.image = imgs[0]
            nt.links.new(t.outputs["Color"], b.inputs["Base Color"])

def export(name, tris, maxpx):
    sys.setrecursionlimit(50000)
    for o in [o for o in bpy.context.scene.objects if o.type not in ('MESH',)]:
        bpy.data.objects.remove(o, do_unlink=True)
    unparent_all()
    for o in list(bpy.context.scene.objects): decimate_to(o, tris)
    cap_textures(maxpx)
    inventory(name)          # after decimation: real triangle counts of what is exported
    path = os.path.join(out, name + ".glb")
    kw = dict(filepath=path, export_format='GLB', export_image_format='JPEG', export_apply=True)
    try:
        bpy.ops.export_scene.gltf(**kw)
    except Exception as e:
        print("retry with simplified materials:", name, repr(e)[:120])
        simplify_materials(); bpy.ops.export_scene.gltf(**kw)

jobs = [  # (name, loader, triangle budget, texture cap)
 ("knife",  lambda: bpy.ops.wm.obj_import(filepath=f"{src}/hunting_knife.obj"), 60000, 2048, fix_knife),
 ("table",  lambda: bpy.ops.wm.obj_import(filepath=f"{src}/format2.obj"),       80000, 4096, fix_table),
 ("grenade",lambda: bpy.ops.wm.open_mainfile(filepath=f"{src}/RGD5_grenade.blend"), 40000, 2048, None),
 ("melon_cherry", lambda: bpy.ops.wm.open_mainfile(filepath=f"{src}/Watermelon and Cherries.blend"), 120000, 2048, None),
 ("fruits", lambda: bpy.ops.wm.open_mainfile(filepath=f"{src}/Fruits.blend"), 120000, 2048, None),
 ("lime",   lambda: bpy.ops.wm.open_mainfile(filepath=f"{src}/LIME.blend"),    60000, 2048, None),
]
for name, load, tris, px, post in jobs:
    try:
        reset(); load()
        if post: post()
        export(name, tris, px); print("OK", name)
    except Exception as e:
        print("FAIL", name, e)
