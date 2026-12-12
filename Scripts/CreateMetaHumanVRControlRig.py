import unreal

eal = unreal.EditorAssetLibrary
cr_path = "/Game/VRProfile/MetaHuman/CR_MetaHumanVR"
body_skm_path = "/MetaHumanCharacter/Body/IdentityTemplate/SKM_Body.SKM_Body"

if eal.does_asset_exist(cr_path):
    eal.delete_asset(cr_path)

body_skm = eal.load_asset(body_skm_path)
assert body_skm is not None, "Could not load SKM_Body"

# Create ControlRigBlueprint targeting SKM_Body
factory = unreal.ControlRigBlueprintFactory()
cr_bp = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
    "CR_MetaHumanVR", "/Game/VRProfile/MetaHuman", unreal.ControlRigBlueprint, factory
)
assert cr_bp is not None, "Failed to create CR_MetaHumanVR"

cr_bp.set_preview_mesh(body_skm)
hier_ctrl = cr_bp.get_hierarchy_controller()
hier_ctrl.import_bones(body_skm.get_editor_property("skeleton"))

hier = cr_bp.hierarchy

def add_transform_control_matching_bone(ctrl_name: str, bone_name: str):
    bone_key = unreal.RigElementKey(type=unreal.RigElementType.BONE, name=bone_name)
    bone_xform = hier.get_global_transform(bone_key, True)
    settings = unreal.RigControlSettings()
    settings.control_type = unreal.RigControlType.EULER_TRANSFORM
    settings.shape_name = "Box_Thin"
    ctrl_key = hier_ctrl.add_control(
        name=ctrl_name,
        parent=unreal.RigElementKey(),
        settings=settings,
        value=unreal.RigHierarchy.make_control_value_from_euler_transform(
            unreal.EulerTransform(
                location=unreal.Vector(0, 0, 0),
                rotation=unreal.Rotator(0, 0, 0),
                scale=unreal.Vector(1, 1, 1),
            )
        ),
        setup_undo=False,
    )
    hier.set_control_offset_transform(ctrl_key, bone_xform, True)
    unreal.log(f"[CR] Added Control {ctrl_name} matching bone {bone_name} at {bone_xform.translation}")
    return ctrl_key

def add_float_control(ctrl_name: str, default_val: float = 0.0):
    settings = unreal.RigControlSettings()
    settings.control_type = unreal.RigControlType.FLOAT
    settings.minimum_value = unreal.RigHierarchy.make_control_value_from_float(0.0)
    settings.maximum_value = unreal.RigHierarchy.make_control_value_from_float(1.0)
    settings.limit_enabled = [unreal.RigControlLimitEnabled(True, True)]
    ctrl_key = hier_ctrl.add_control(
        name=ctrl_name,
        parent=unreal.RigElementKey(),
        settings=settings,
        value=unreal.RigHierarchy.make_control_value_from_float(default_val),
        setup_undo=False,
    )
    return ctrl_key

add_transform_control_matching_bone("Head_Ctrl", "head")
add_transform_control_matching_bone("HandL_Ctrl", "hand_l")
add_transform_control_matching_bone("HandR_Ctrl", "hand_r")

add_float_control("Head_Alpha", 1.0)
add_float_control("HandL_Alpha", 0.0)
add_float_control("HandR_Alpha", 0.0)

# Finger gesture float controls (0 = open, 1 = curled)
add_float_control("LeftGrasp", 0.0)
add_float_control("LeftIndexCurl", 0.0)
add_float_control("LeftThumbCurl", 0.0)
add_float_control("RightGrasp", 0.0)
add_float_control("RightIndexCurl", 0.0)
add_float_control("RightThumbCurl", 0.0)

# Build the RigVM Graph: BeginExecution -> FullBodyIK (PBIK) -> Local Finger Gesture Curls
vm_ctrl = cr_bp.get_controller()
begin_node = vm_ctrl.add_unit_node_from_struct_path(
    "/Script/ControlRig.RigUnit_BeginExecution", "Execute", unreal.Vector2D(-500, 0), "BeginExecution"
)

pbik_node = vm_ctrl.add_unit_node_from_struct_path(
    "/Script/PBIK.RigUnit_PBIK", "Execute", unreal.Vector2D(150, 0), "FullBodyIK"
)
vm_ctrl.set_pin_default_value(f"{pbik_node.get_name()}.Root", "pelvis")
vm_ctrl.set_pin_default_value(f"{pbik_node.get_name()}.Settings.Iterations", "20")
vm_ctrl.set_pin_default_value(f"{pbik_node.get_name()}.Settings.bAllowStretch", "False")
vm_ctrl.set_pin_default_value(f"{pbik_node.get_name()}.Settings.RootBehavior", "PinToInput")

# Add 3 Effectors: [0]=head, [1]=hand_l, [2]=hand_r
vm_ctrl.set_array_pin_size(f"{pbik_node.get_name()}.Effectors", 3)
vm_ctrl.set_pin_default_value(f"{pbik_node.get_name()}.Effectors.0.Bone", "head")
vm_ctrl.set_pin_default_value(f"{pbik_node.get_name()}.Effectors.0.PositionAlpha", "0.35")
vm_ctrl.set_pin_default_value(f"{pbik_node.get_name()}.Effectors.0.RotationAlpha", "1.0")
vm_ctrl.set_pin_default_value(f"{pbik_node.get_name()}.Effectors.0.PinRotation", "1.0")

vm_ctrl.set_pin_default_value(f"{pbik_node.get_name()}.Effectors.1.Bone", "hand_l")
vm_ctrl.set_pin_default_value(f"{pbik_node.get_name()}.Effectors.1.PinRotation", "1.0")

vm_ctrl.set_pin_default_value(f"{pbik_node.get_name()}.Effectors.2.Bone", "hand_r")
vm_ctrl.set_pin_default_value(f"{pbik_node.get_name()}.Effectors.2.PinRotation", "1.0")

# Add Spine & Clavicle stiffness BoneSettings for natural upper-body motion
bone_stiffness = [
    ("spine_01", 0.82),
    ("spine_02", 0.78),
    ("spine_03", 0.72),
    ("spine_04", 0.65),
    ("spine_05", 0.60),
    ("clavicle_l", 0.78),
    ("clavicle_r", 0.78),
]
vm_ctrl.set_array_pin_size(f"{pbik_node.get_name()}.BoneSettings", len(bone_stiffness))
for idx, (bn, stiff) in enumerate(bone_stiffness):
    vm_ctrl.set_pin_default_value(f"{pbik_node.get_name()}.BoneSettings.{idx}.Bone", bn)
    vm_ctrl.set_pin_default_value(f"{pbik_node.get_name()}.BoneSettings.{idx}.RotationStiffness", str(stiff))

# Wire Control GetTransform nodes into PBIK Effectors
def wire_ctrl_transform(ctrl_name: str, target_pin: str, y_pos: float):
    n = vm_ctrl.add_unit_node_from_struct_path(
        "/Script/ControlRig.RigUnit_GetTransform", "Execute", unreal.Vector2D(-250, y_pos), f"Get_{ctrl_name}"
    )
    vm_ctrl.set_pin_default_value(f"{n.get_name()}.Item.Type", "Control")
    vm_ctrl.set_pin_default_value(f"{n.get_name()}.Item.Name", ctrl_name)
    vm_ctrl.set_pin_default_value(f"{n.get_name()}.Space", "GlobalSpace")
    vm_ctrl.add_link(f"{n.get_name()}.Transform", target_pin)

def wire_ctrl_float(ctrl_name: str, target_pins: list, y_pos: float):
    n = vm_ctrl.add_unit_node_from_struct_path(
        "/Script/ControlRig.RigUnit_GetControlFloat", "Execute", unreal.Vector2D(-250, y_pos), f"Get_{ctrl_name}"
    )
    vm_ctrl.set_pin_default_value(f"{n.get_name()}.Control", ctrl_name)
    for tp in target_pins:
        vm_ctrl.add_link(f"{n.get_name()}.FloatValue", tp)

wire_ctrl_transform("Head_Ctrl", f"{pbik_node.get_name()}.Effectors.0.Transform", -220)
wire_ctrl_transform("HandL_Ctrl", f"{pbik_node.get_name()}.Effectors.1.Transform", -60)
wire_ctrl_transform("HandR_Ctrl", f"{pbik_node.get_name()}.Effectors.2.Transform", 100)

wire_ctrl_float("HandL_Alpha", [
    f"{pbik_node.get_name()}.Effectors.1.PositionAlpha",
    f"{pbik_node.get_name()}.Effectors.1.RotationAlpha",
    f"{pbik_node.get_name()}.Effectors.1.StrengthAlpha",
], 260)
wire_ctrl_float("HandR_Alpha", [
    f"{pbik_node.get_name()}.Effectors.2.PositionAlpha",
    f"{pbik_node.get_name()}.Effectors.2.RotationAlpha",
    f"{pbik_node.get_name()}.Effectors.2.StrengthAlpha",
], 380)

# Link execution BeginExecution -> FullBodyIK
vm_ctrl.add_link(f"{begin_node.get_name()}.ExecuteContext", f"{pbik_node.get_name()}.ExecuteContext")

# Add local-space finger curl chain after PBIK (pure local rotation around finger bend axis Z)
last_exec_pin = f"{pbik_node.get_name()}.ExecuteContext"

finger_groups = [
    ("LeftIndexCurl",  ["index_01_l", "index_02_l", "index_03_l"], -75.0),
    ("LeftGrasp",      ["middle_01_l", "middle_02_l", "middle_03_l", "ring_01_l", "ring_02_l", "ring_03_l", "pinky_01_l", "pinky_02_l", "pinky_03_l"], -78.0),
    ("LeftThumbCurl",  ["thumb_02_l", "thumb_03_l"], -45.0),
    ("RightIndexCurl", ["index_01_r", "index_02_r", "index_03_r"], -75.0),
    ("RightGrasp",     ["middle_01_r", "middle_02_r", "middle_03_r", "ring_01_r", "ring_02_r", "ring_03_r", "pinky_01_r", "pinky_02_r", "pinky_03_r"], -78.0),
    ("RightThumbCurl", ["thumb_02_r", "thumb_03_r"], -45.0),
]

x_cursor = 650.0
for g_idx, (ctrl_name, bones, max_deg) in enumerate(finger_groups):
    y_base = g_idx * 220.0
    get_f = vm_ctrl.add_unit_node_from_struct_path(
        "/Script/ControlRig.RigUnit_GetControlFloat", "Execute", unreal.Vector2D(x_cursor - 200, y_base), f"GetF_{ctrl_name}"
    )
    vm_ctrl.set_pin_default_value(f"{get_f.get_name()}.Control", ctrl_name)

    mul_f = vm_ctrl.add_unit_node_from_struct_path(
        "/Script/RigVM.RigVMFunction_MathFloatMul", "Execute", unreal.Vector2D(x_cursor, y_base), f"Mul_{ctrl_name}"
    )
    vm_ctrl.add_link(f"{get_f.get_name()}.FloatValue", f"{mul_f.get_name()}.A")
    vm_ctrl.set_pin_default_value(f"{mul_f.get_name()}.B", str(max_deg))

    # Build local rotation (Pitch=0, Yaw=curlDeg, Roll=0) -> Quat -> ModifyBone (Additive Local)
    rot_from_euler = vm_ctrl.add_unit_node_from_struct_path(
        "/Script/RigVM.RigVMFunction_MathQuaternionFromEuler", "Execute", unreal.Vector2D(x_cursor + 200, y_base), f"Quat_{ctrl_name}"
    )
    vm_ctrl.add_link(f"{mul_f.get_name()}.Result", f"{rot_from_euler.get_name()}.Euler.Z")

    for b_idx, bn in enumerate(bones):
        mod = vm_ctrl.add_unit_node_from_struct_path(
            "/Script/ControlRig.RigUnit_ModifyBoneTransforms", "Execute",
            unreal.Vector2D(x_cursor + 450 + b_idx * 260, y_base), f"Curl_{bn}"
        )
        vm_ctrl.set_array_pin_size(f"{mod.get_name()}.BoneToModify", 1)
        vm_ctrl.set_pin_default_value(f"{mod.get_name()}.BoneToModify.0.Bone", bn)
        vm_ctrl.set_pin_default_value(f"{mod.get_name()}.Mode", "AdditiveLocal")
        vm_ctrl.add_link(f"{rot_from_euler.get_name()}.Result", f"{mod.get_name()}.BoneToModify.0.Transform.Rotation")
        vm_ctrl.add_link(last_exec_pin, f"{mod.get_name()}.ExecuteContext")
        last_exec_pin = f"{mod.get_name()}.ExecuteContext"

cr_bp.recompile_vm()
eal.save_loaded_asset(cr_bp)
unreal.log(f"[CR] SUCCESSFULLY BUILT & COMPILED {cr_bp.get_path_name()}!")
