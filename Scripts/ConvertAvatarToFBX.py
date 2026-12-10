import bpy
import os

bpy.ops.wm.read_factory_settings(use_empty=True)

raw_dir = r"d:\Projects\EpicsMegaGrantGame\VRProfile\RawAssets"
glb_path = os.path.join(raw_dir, "brunette.glb")
fbx_path = os.path.join(raw_dir, "SK_VRAvatar.fbx")
tex_dir = os.path.join(raw_dir, "textures")
os.makedirs(tex_dir, exist_ok=True)

bpy.ops.import_scene.gltf(filepath=glb_path)

# Remove glasses so eye gaze & eyelids are completely unobstructed
for obj in list(bpy.data.objects):
    if "Glasses" in obj.name:
        bpy.data.objects.remove(obj, do_unlink=True)

# Unpack all images as real PNG files on disk so UE Interchange imports every texture cleanly
for idx, img in enumerate(bpy.data.images):
    if img.packed_file:
        safe_name = f"T_VRAvatar_{idx:02d}_{img.name}".replace(" ", "_").replace(".", "_")
        if not safe_name.lower().endswith(".png"):
            safe_name += ".png"
        out_img = os.path.join(tex_dir, safe_name)
        img.filepath_raw = out_img
        img.file_format = 'PNG'
        img.save()
        print(f"Saved texture: {out_img}")

# Join all mesh objects into ONE unified SkeletalMesh (Wolf3D_Head as active so all 72 ARKit shape keys stay intact)
mesh_objs = [o for o in bpy.data.objects if o.type == 'MESH']
head_obj = next((o for o in mesh_objs if "Head" in o.name), mesh_objs[0])

# Ensure non-head meshes have a Basis shape key so join preserves every shape key cleanly
for o in mesh_objs:
    if not o.data.shape_keys:
        o.shape_key_add(name='Basis', from_mix=False)

bpy.ops.object.select_all(action='DESELECT')
for o in mesh_objs:
    o.select_set(True)
bpy.context.view_layer.objects.active = head_obj
bpy.ops.object.join()

head_obj.name = "SK_VRAvatar"
head_obj.data.name = "SK_VRAvatar"

keys = [k.name for k in head_obj.data.shape_keys.key_blocks]
mats = [m.name for m in head_obj.data.materials]
print(f"Unified Mesh: {head_obj.name} | Materials({len(mats)}): {mats} | ShapeKeys({len(keys)}): {keys[:8]} ... {keys[-5:]}")

bpy.ops.export_scene.fbx(
    filepath=fbx_path,
    use_selection=False,
    apply_scale_options='FBX_SCALE_ALL',
    object_types={'ARMATURE', 'MESH'},
    use_mesh_modifiers=False,
    add_leaf_bones=False,
    bake_anim=False,
    path_mode='RELATIVE',
    embed_textures=False,
    axis_forward='-Y',
    axis_up='Z',
)
print(f"Exported unified FBX: {fbx_path} ({os.path.getsize(fbx_path)} bytes)")
