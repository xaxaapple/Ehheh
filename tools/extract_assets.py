# Rebuilds the original files from the release uploads (split zips, rar, nested zips).
# usage: python3 tools/extract_assets.py <downloaded_dir> <out_dir>
import sys, os, glob, zipfile, subprocess, shutil
dl, out = sys.argv[1:3]
tmp = os.path.join(out, "_tmp"); os.makedirs(tmp, exist_ok=True)
flat = os.path.join(out, "flat"); os.makedirs(flat, exist_ok=True)
here = os.path.dirname(os.path.abspath(__file__))

def join(prefix, dst):
    parts = sorted(glob.glob(os.path.join(dl, prefix + "_zip.0*")))
    with open(dst, "wb") as o:
        for p in parts:
            with open(p, "rb") as f: shutil.copyfileobj(f, o)
    print("joined", len(parts), "parts ->", dst)

def unzip(z, d):
    os.makedirs(d, exist_ok=True)
    with zipfile.ZipFile(z) as zf: zf.extractall(d)

def unrar(r, d): subprocess.check_call(["node", os.path.join(here, "unrar.mjs"), r, d])

for pre in ["pWATERMELON_AND_CHERRIES", "Blend_file", "textur", "phunting_knife"]:
    z = os.path.join(tmp, pre + ".zip"); join(pre, z); unzip(z, os.path.join(tmp, pre))
# nested archives: repeat until no new archive shows up (zip inside zip inside zip...)
done = set(os.path.join(tmp, pre + ".zip") for pre in ["pWATERMELON_AND_CHERRIES", "Blend_file", "textur", "phunting_knife"])
while True:
    found = [a for a in glob.glob(os.path.join(tmp, "**", "*.*"), recursive=True)
             if a.lower().endswith((".zip", ".rar")) and a not in done and "__MACOSX" not in a]
    if not found: break
    for a in found:
        done.add(a)
        if a.lower().endswith(".zip"): unzip(a, a[:-4] + "_x")
        else: unrar(a, a[:-4] + "_x")
unrar(os.path.join(dl, "blend.rar"), os.path.join(tmp, "blend_x"))
# single-file assets uploaded directly
for n in ["format2.obj", "LIME.blend"]: shutil.copy(os.path.join(dl, n), flat)
# flatten everything useful into one folder (first occurrence wins; mac junk skipped)
exts = (".obj", ".mtl", ".blend", ".fbx", ".png", ".jpg", ".jpeg", ".tga", ".tif")
for root, _, files in os.walk(tmp):
    if "__MACOSX" in root: continue
    for f in files:
        if f.lower().endswith(exts) and not f.startswith("._") and not f.endswith(".blend1"):
            d = os.path.join(flat, f)
            if not os.path.exists(d): shutil.copy(os.path.join(root, f), d)
shutil.rmtree(tmp)
print(*sorted(os.listdir(flat)), sep="\n")
