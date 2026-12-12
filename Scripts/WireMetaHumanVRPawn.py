import unreal

eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)

body_skm = eal.load_asset("/MetaHumanCharacter/Body/IdentityTemplate/SKM_Body.SKM_Body")
face_skm = eal.load_asset("/MetaHumanCharacter/Face/SKM_Face.SKM_Face")
face_abp = eal.load_asset("/MetaHumanCharacter/Face/ABP_Face.ABP_Face")
body_cr = eal.load_asset("/Game/VRProfile/MetaHuman/CR_MetaHumanVR.CR_MetaHumanVR")
face_cr = eal.load_asset("/MetaHumanCharacter/Face/Face_ControlBoard_CtrlRig.Face_ControlBoard_CtrlRig")
wbp_hud = eal.load_asset("/Game/VRProfile/Blueprints/WBP_TrackingHUD.WBP_TrackingHUD")
xr_pawn_bp = eal.load_asset("/Game/XRFramework/Blueprints/BP_XRPawn.BP_XRPawn")
bp_gm = eal.load_asset("/Game/VRProfile/Blueprints/BP_VRDemoGameMode.BP_VRDemoGameMode")

assert all([body_skm, face_skm, face_abp, body_cr, face_cr, wbp_hud, xr_pawn_bp, bp_gm]), "Missing required MetaHuman or VR asset!"

# Recreate BP_VRDemoPawn cleanly with native UE 5.9 MetaHuman Body + Face + ControlRigComponents
bp_pawn_path = "/Game/VRProfile/Blueprints/BP_VRDemoPawn"
if eal.does_asset_exist(bp_pawn_path):
    eal.delete_asset(bp_pawn_path)

pawn_factory = unreal.BlueprintFactory()
pawn_factory.set_editor_property("parent_class", xr_pawn_bp.generated_class())
bp_pawn = asset_tools.create_asset("BP_VRDemoPawn", "/Game/VRProfile/Blueprints", unreal.Blueprint, pawn_factory)

handles = sds.k2_gather_subobject_data_for_blueprint(bp_pawn)
root_handle = handles[0]

def add_component(parent_h, cls, name):
    p = unreal.AddNewSubobjectParams()
    p.parent_handle = parent_h
    p.new_class = cls
    p.blueprint_context = bp_pawn
    h, fail = sds.add_new_subobject(p)
    assert not str(fail), f"Failed adding {name}: {fail}"
    sds.rename_subobject(h, unreal.Text(name))
    data = unreal.SubobjectDataBlueprintFunctionLibrary.get_data(h)
    obj = unreal.SubobjectDataBlueprintFunctionLibrary.get_object_for_blueprint(data, bp_pawn)
    return h, obj

# 1. AvatarMesh (MetaHuman Body)
body_h, body_comp = add_component(root_handle, unreal.SkeletalMeshComponent, "AvatarMesh")
body_comp.set_skeletal_mesh_asset(body_skm)
body_comp.set_editor_property("owner_no_see", True)
body_comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
body_comp.set_editor_property("visibility_based_anim_tick_option", unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)

# 2. FaceMesh (MetaHuman Face attached to Body, driven by ABP_Face CopyPose + RigLogic)
face_h, face_comp = add_component(body_h, unreal.SkeletalMeshComponent, "FaceMesh")
face_comp.set_skeletal_mesh_asset(face_skm)
face_comp.set_anim_instance_class(face_abp.generated_class())
face_comp.set_editor_property("owner_no_see", True)
face_comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
face_comp.set_editor_property("visibility_based_anim_tick_option", unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)

# 3. BodyControlRig (FullBodyIK PBIK + Touch Finger Gestures)
cr_comp_cls = unreal.load_class(None, "/Script/ControlRig.ControlRigComponent")
_, body_cr_comp = add_component(body_h, cr_comp_cls, "BodyControlRig")
body_cr_comp.set_control_rig_class(body_cr.generated_class())

# 4. FaceControlRig (MetaHuman Face_ControlBoard_CtrlRig for RigLogic Eyes, Blink, Jaw, Lips)
_, face_cr_comp = add_component(face_h, cr_comp_cls, "FaceControlRig")
face_cr_comp.set_control_rig_class(face_cr.generated_class())

# 5. VRTracking (C++ runtime/validation/fallback/calibration/ControlRig driver)
track_cls = unreal.load_class(None, "/Script/VRProfile.VRTrackingComponent")
_, track_comp = add_component(root_handle, track_cls, "VRTracking")
track_comp.set_editor_property("hud_widget_class", wbp_hud.generated_class())

unreal.BlueprintEditorLibrary.compile_blueprint(bp_pawn)
eal.save_loaded_asset(bp_pawn)
unreal.log(f"[WIRE] Compiled & saved MetaHuman BP_VRDemoPawn: {bp_pawn.get_path_name()}")

# Re-link DefaultPawnClass on BP_VRDemoGameMode
gm_cdo = unreal.get_default_object(bp_gm.generated_class())
gm_cdo.set_editor_property("default_pawn_class", bp_pawn.generated_class())
unreal.BlueprintEditorLibrary.compile_blueprint(bp_gm)
eal.save_loaded_asset(bp_gm)
unreal.log("[WIRE] Re-linked BP_VRDemoGameMode -> MetaHuman BP_VRDemoPawn!")
