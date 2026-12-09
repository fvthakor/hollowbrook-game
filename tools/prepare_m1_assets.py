"""Mission 1 models from polyfork.dev (free GLBs, no auth). Run with Blender in background mode:
   blender -b -P tools/prepare_m1_assets.py -- <raw_dir> <hollowbrook_root>
Reuses the conversion helpers of the city demo (character rigs -> Idle/Walk/Run/Drive clips, vehicles -> body + wheel)."""
import importlib.util
import os
import sys

import bpy

spec = importlib.util.spec_from_file_location("prep", r"E:\games\polyfork-city-demo\tools\prepare_assets.py")
prep = importlib.util.module_from_spec(spec)
spec.loader.exec_module(prep)


def export_static(src, dst, forward_fix=True):
    prep.reset_scene()
    bpy.ops.import_scene.gltf(filepath=src)
    meshes = [o for o in bpy.data.objects if o.type == "MESH"]
    min_z = min((o.matrix_world @ v.co).z for o in meshes for v in o.data.vertices)
    for o in bpy.data.objects:
        if o.parent is None:
            o.location.z -= min_z
    bpy.ops.object.select_all(action="SELECT")
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=dst, export_format="GLB", use_selection=True, export_yup=True,
                              export_attributes=True, export_materials="EXPORT")
    print("STATIC", os.path.basename(dst), "ok")


def main():
    argv = sys.argv[sys.argv.index("--") + 1:]
    raw, root = argv[0], argv[1]
    cdir = os.path.join(root, "assets", "characters")
    vdir = os.path.join(root, "assets", "vehicles")
    pdir = os.path.join(root, "assets", "props")
    prep.export_polyfork_char(os.path.join(raw, "poker-pro-da0258.glb"), os.path.join(cdir, "marcus.glb"))
    prep.export_polyfork_char(os.path.join(raw, "construction-worker-c1ad8c.glb"), os.path.join(cdir, "worker.glb"))
    prep.export_polyfork_char(os.path.join(raw, "casino-security-officer-adca27.glb"), os.path.join(cdir, "gang_a.glb"))
    prep.export_polyfork_char(os.path.join(raw, "outlaw-e0fd6a.glb"), os.path.join(cdir, "gang_b.glb"))
    peds = ["backpacker-f56207", "barista-505240", "cafe-customer-ca7e8e", "diner-waitress-60f6a1",
            "arriving-hotel-guest-b03353", "student-in-a-hoodie-7c8223", "student-with-backpack-65d2b4",
            "suburban-resident-a9db9c", "pool-guest-78b655", "parent-chaperone-79e535",
            "salaryman-commuter-4170c1", "commuter-381e7f"]
    for i, name in enumerate(peds):  # city crowd: assets/characters/ped_<i>.glb
        prep.export_polyfork_char(os.path.join(raw, name + ".glb"), os.path.join(cdir, f"ped_{i}.glb"))
    prep.split_polyfork_vehicle(os.path.join(raw, "boxy-sedan-70s-7d55f7.glb"), os.path.join(vdir, "sedan_body.glb"),
                                os.path.join(vdir, "sedan_wheel.glb"), "sedan")
    export_static(os.path.join(raw, "city-bus-49fd97.glb"), os.path.join(vdir, "city_bus.glb"))
    export_static(os.path.join(raw, "tool-case-d92909.glb"), os.path.join(pdir, "case.glb"))


main()
