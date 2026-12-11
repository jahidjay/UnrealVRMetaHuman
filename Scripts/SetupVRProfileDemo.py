import os
import unreal

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary

# 0. Clean /Game/VRProfile for a deterministic fresh build
if eal.does_directory_exist("/Game/VRProfile"):
    eal.delete_directory("/Game/VRProfile")

for sub in ["Avatar", "Materials", "Blueprints", "Levels"]:
    eal.make_directory(f"/Game/VRProfile/{sub}")

# 1. Import unified SK_VRAvatar.fbx (Blender-joined mesh with 72 named ARKit+Oculus morphs & unpacked textures)
fbx_path = r"d:\Projects\EpicsMegaGrantGame\VRProfile\RawAssets\SK_VRAvatar.fbx"
task = unreal.AssetImportTask()
task.filename = fbx_path
task.destination_path = "/Game/VRProfile/Avatar"
task.destination_name = "SK_VRAvatar"
task.replace_existing = True
task.automated = True
task.save = True
asset_tools.import_asset_tasks([task])

# Locate imported SkeletalMesh & Skeleton
avatar_assets = eal.list_assets("/Game/VRProfile/Avatar", recursive=True)
sk_mesh = None
skeleton = None
for a in avatar_assets:
    obj = eal.load_asset(a)
    if isinstance(obj, unreal.SkeletalMesh) and sk_mesh is None:
        sk_mesh = obj
    elif isinstance(obj, unreal.Skeleton) and skeleton is None:
        skeleton = obj

assert sk_mesh is not None, f"Failed to find SkeletalMesh in {avatar_assets}"
if skeleton is None:
    skeleton = sk_mesh.get_editor_property("skeleton")

morphs = sk_mesh.get_editor_property("morph_targets")
morph_names = [m.get_name() for m in morphs]
unreal.log(f"[SETUP] SkeletalMesh: {sk_mesh.get_path_name()} | Skeleton: {skeleton.get_path_name()} | Morphs: {len(morph_names)}")
assert "jawOpen" in morph_names and "eyeBlinkLeft" in morph_names, f"Expected ARKit morphs missing! Found: {morph_names[:10]}"

# 2. Create ABP_VRAvatar (AnimBlueprint inheriting UVRAvatarAnimInstance)
anim_factory = unreal.AnimBlueprintFactory()
anim_factory.set_editor_property("target_skeleton", skeleton)
anim_factory.set_editor_property("parent_class", unreal.load_class(None, "/Script/VRProfile.VRAvatarAnimInstance"))
abp = asset_tools.create_asset("ABP_VRAvatar", "/Game/VRProfile/Avatar", unreal.AnimBlueprint, anim_factory)
unreal.BlueprintEditorLibrary.compile_blueprint(abp)
eal.save_loaded_asset(abp)
unreal.log(f"[SETUP] Created AnimBlueprint: {abp.get_path_name()}")

# 3. Create RT_VRMirror (1024x1024) & M_VRMirror (Unlit horizontally-flipped mirror material)
rt_factory = unreal.TextureRenderTargetFactoryNew()
rt_mirror = asset_tools.create_asset("RT_VRMirror", "/Game/VRProfile/Materials", unreal.TextureRenderTarget2D, rt_factory)
rt_mirror.set_editor_property("size_x", 1024)
rt_mirror.set_editor_property("size_y", 1024)
rt_mirror.set_editor_property("render_target_format", unreal.TextureRenderTargetFormat.RTF_RGBA16F)
eal.save_loaded_asset(rt_mirror)

mat_factory = unreal.MaterialFactoryNew()
mat_mirror = asset_tools.create_asset("M_VRMirror", "/Game/VRProfile/Materials", unreal.Material, mat_factory)
mat_mirror.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
mat_mirror.set_editor_property("two_sided", True)

mel = unreal.MaterialEditingLibrary
tex_coord = mel.create_material_expression(mat_mirror, unreal.MaterialExpressionTextureCoordinate, -650, 0)
mask_u = mel.create_material_expression(mat_mirror, unreal.MaterialExpressionComponentMask, -480, -80)
mask_u.set_editor_property("r", True)
mask_u.set_editor_property("g", False)
mask_u.set_editor_property("b", False)
mask_u.set_editor_property("a", False)
one_minus_u = mel.create_material_expression(mat_mirror, unreal.MaterialExpressionOneMinus, -320, -80)

mask_v = mel.create_material_expression(mat_mirror, unreal.MaterialExpressionComponentMask, -480, 80)
mask_v.set_editor_property("r", False)
mask_v.set_editor_property("g", True)
mask_v.set_editor_property("b", False)
mask_v.set_editor_property("a", False)

append_uv = mel.create_material_expression(mat_mirror, unreal.MaterialExpressionAppendVector, -160, 0)
tex_param = mel.create_material_expression(mat_mirror, unreal.MaterialExpressionTextureSampleParameter2D, 40, 0)
tex_param.set_editor_property("parameter_name", "MirrorTexture")
tex_param.set_editor_property("texture", rt_mirror)
tex_param.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)

mel.connect_material_expressions(tex_coord, "", mask_u, "")
mel.connect_material_expressions(mask_u, "", one_minus_u, "")
mel.connect_material_expressions(tex_coord, "", mask_v, "")
mel.connect_material_expressions(one_minus_u, "", append_uv, "A")
mel.connect_material_expressions(mask_v, "", append_uv, "B")
mel.connect_material_expressions(append_uv, "", tex_param, "UVs")
mel.connect_material_property(tex_param, "RGB", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
mel.recompile_material(mat_mirror)
eal.save_loaded_asset(mat_mirror)
unreal.log(f"[SETUP] Created Mirror Material & RT: {mat_mirror.get_path_name()}, {rt_mirror.get_path_name()}")

# 4. Create WBP_TrackingHUD (WidgetBlueprint subclass of UVRTrackingHUDWidget)
hud_bp_factory = unreal.WidgetBlueprintFactory()
hud_bp_factory.set_editor_property("parent_class", unreal.load_class(None, "/Script/VRProfile.VRTrackingHUDWidget"))
wbp_hud = asset_tools.create_asset("WBP_TrackingHUD", "/Game/VRProfile/Blueprints", unreal.WidgetBlueprint, hud_bp_factory)
unreal.BlueprintEditorLibrary.compile_blueprint(wbp_hud)
eal.save_loaded_asset(wbp_hud)
unreal.log(f"[SETUP] Created HUD WidgetBlueprint: {wbp_hud.get_path_name()}")

# 5. Create BP_VRMirror (Blueprint subclass of AVRMirrorActor)
mirror_factory = unreal.BlueprintFactory()
mirror_factory.set_editor_property("parent_class", unreal.load_class(None, "/Script/VRProfile.VRMirrorActor"))
bp_mirror = asset_tools.create_asset("BP_VRMirror", "/Game/VRProfile/Blueprints", unreal.Blueprint, mirror_factory)
mirror_cdo = unreal.get_default_object(bp_mirror.generated_class())
mirror_cdo.set_editor_property("mirror_render_target", rt_mirror)
mirror_cdo.set_editor_property("enable_desktop_spectator_on_begin_play", False)

plane_mesh = eal.load_asset("/Engine/BasicShapes/Plane.Plane")
mirror_surf = mirror_cdo.get_editor_property("mirror_surface")
if mirror_surf and plane_mesh:
    mirror_surf.set_static_mesh(plane_mesh)
    mirror_surf.set_material(0, mat_mirror)
    # Plane normal (+Z) faces +X toward player, +Y (V=bottom) faces -Z (down), +X (U) runs horizontally (1.4m wide x 1.8m tall).
    mirror_surf.set_editor_property("relative_location", unreal.Vector(0.0, 0.0, 120.0))
    mirror_surf.set_editor_property("relative_rotation", unreal.Rotator(roll=-90.0, pitch=0.0, yaw=-90.0))
    mirror_surf.set_editor_property("relative_scale3d", unreal.Vector(1.4, 1.8, 1.0))

unreal.BlueprintEditorLibrary.compile_blueprint(bp_mirror)
eal.save_loaded_asset(bp_mirror)
unreal.log(f"[SETUP] Created Mirror Blueprint: {bp_mirror.get_path_name()}")

# 6. Create BP_VRDemoPawn (child of /Game/XRFramework/Blueprints/BP_XRPawn)
xr_pawn_bp = eal.load_asset("/Game/XRFramework/Blueprints/BP_XRPawn")
assert xr_pawn_bp is not None, "Could not load BP_XRPawn"
pawn_factory = unreal.BlueprintFactory()
pawn_factory.set_editor_property("parent_class", xr_pawn_bp.generated_class())
bp_pawn = asset_tools.create_asset("BP_VRDemoPawn", "/Game/VRProfile/Blueprints", unreal.Blueprint, pawn_factory)

sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
handles = sds.k2_gather_subobject_data_for_blueprint(bp_pawn)
root_handle = handles[0]

# Add AvatarMesh (SkeletalMeshComponent) under root
params_mesh = unreal.AddNewSubobjectParams()
params_mesh.parent_handle = root_handle
params_mesh.new_class = unreal.SkeletalMeshComponent
params_mesh.blueprint_context = bp_pawn
mesh_handle, fail_reason = sds.add_new_subobject(params_mesh)
unreal.log(f"[SETUP] Add AvatarMesh result: {fail_reason}")
sds.rename_subobject(mesh_handle, unreal.Text("AvatarMesh"))
mesh_data = unreal.SubobjectDataBlueprintFunctionLibrary.get_data(mesh_handle)
mesh_obj = unreal.SubobjectDataBlueprintFunctionLibrary.get_object_for_blueprint(mesh_data, bp_pawn)
if mesh_obj:
    mesh_obj.set_skeletal_mesh_asset(sk_mesh)
    mesh_obj.set_anim_instance_class(abp.generated_class())
    mesh_obj.set_editor_property("owner_no_see", True)
    mesh_obj.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    mesh_obj.set_editor_property("visibility_based_anim_tick_option", unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)

# Add VRTrackingComponent (ActorComponent)
params_track = unreal.AddNewSubobjectParams()
params_track.parent_handle = root_handle
params_track.new_class = unreal.load_class(None, "/Script/VRProfile.VRTrackingComponent")
params_track.blueprint_context = bp_pawn
track_handle, fail_reason2 = sds.add_new_subobject(params_track)
unreal.log(f"[SETUP] Add VRTrackingComponent result: {fail_reason2}")
sds.rename_subobject(track_handle, unreal.Text("VRTracking"))
track_data = unreal.SubobjectDataBlueprintFunctionLibrary.get_data(track_handle)
track_obj = unreal.SubobjectDataBlueprintFunctionLibrary.get_object_for_blueprint(track_data, bp_pawn)
if track_obj:
    track_obj.set_editor_property("hud_widget_class", wbp_hud.generated_class())

unreal.BlueprintEditorLibrary.compile_blueprint(bp_pawn)
eal.save_loaded_asset(bp_pawn)
unreal.log(f"[SETUP] Created Pawn Blueprint: {bp_pawn.get_path_name()}")

# 7. Create BP_VRDemoGameMode (child of /Game/XRFramework/Blueprints/BP_XRGameMode)
xr_gm_bp = eal.load_asset("/Game/XRFramework/Blueprints/BP_XRGameMode")
gm_factory = unreal.BlueprintFactory()
gm_factory.set_editor_property("parent_class", xr_gm_bp.generated_class())
bp_gm = asset_tools.create_asset("BP_VRDemoGameMode", "/Game/VRProfile/Blueprints", unreal.Blueprint, gm_factory)
gm_cdo = unreal.get_default_object(bp_gm.generated_class())
gm_cdo.set_editor_property("default_pawn_class", bp_pawn.generated_class())
unreal.BlueprintEditorLibrary.compile_blueprint(bp_gm)
eal.save_loaded_asset(bp_gm)
unreal.log(f"[SETUP] Created GameMode Blueprint: {bp_gm.get_path_name()}")

# 8. Duplicate L_XRTemplate -> /Game/VRProfile/Levels/L_VRDemo and place BP_VRMirror in front of PlayerStart
eal.duplicate_asset("/Game/XRFramework/Levels/L_XRTemplate", "/Game/VRProfile/Levels/L_VRDemo")
eal.save_asset("/Game/VRProfile/Levels/L_VRDemo", only_if_is_dirty=False)
level_subsys = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
level_subsys.load_level("/Game/VRProfile/Levels/L_VRDemo")

actor_subsys = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
all_actors = actor_subsys.get_all_level_actors()
ps_loc = unreal.Vector(0.0, 0.0, 0.0)
ps_rot = unreal.Rotator(0.0, 0.0, 0.0)
for act in all_actors:
    if isinstance(act, unreal.PlayerStart):
        ps_loc = act.get_actor_location()
        ps_rot = act.get_actor_rotation()
        unreal.log(f"[SETUP] Found PlayerStart at Loc={ps_loc} Rot={ps_rot}")
        break

# Place BP_VRMirror 175 cm directly in front of PlayerStart, facing back toward PlayerStart
forward = unreal.MathLibrary.get_forward_vector(ps_rot)
mirror_loc = unreal.Vector(ps_loc.x + forward.x * 175.0, ps_loc.y + forward.y * 175.0, 0.0)
mirror_rot = unreal.Rotator(roll=0.0, pitch=0.0, yaw=ps_rot.yaw + 180.0)
mirror_actor = actor_subsys.spawn_actor_from_class(bp_mirror.generated_class(), mirror_loc, mirror_rot)
mirror_actor.set_actor_label("BP_VRMirror_Main")
unreal.log(f"[SETUP] Spawned BP_VRMirror at Loc={mirror_loc} Rot={mirror_rot}")

# Set WorldSettings GameModeOverride on L_VRDemo
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if world:
    ws = world.get_world_settings()
    ws.set_editor_property("default_game_mode", bp_gm.generated_class())

level_subsys.save_current_level()
eal.save_directory("/Game/VRProfile", only_if_is_dirty=False, recursive=True)
unreal.log("[SETUP] ALL VRPROFILE ASSETS & LEVEL SAVED SUCCESSFULLY!")
