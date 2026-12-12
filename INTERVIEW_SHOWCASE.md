# PCVR MetaHuman Embodiment & Facial/Eye Tracking — Interview Showcase & Design Decisions

## 1. 30-Second Interview Pitch
I built a **Unreal Engine 5.9 C++ and Blueprint PCVR prototype** tested hands-on on a physical **Meta Quest 2** over **Meta Horizon Link OpenXR (`1.210.0`)**, driving a **native UE 5.9 MetaHuman** (`SKM_Body` + `SKM_Face` + RigLogic) with **FullBodyIK (`PBIK`) head tilt, 6DoF hands, and live Touch controller hand gestures**, while architected cleanly toward **Meta Quest Pro** as the target device.

Because Quest 2 provides live 6DoF HMD, Touch controllers, and analog hand-gesture inputs (`LIVE`) without hardware eye or facial cameras (`UNAVAILABLE`), I built a **hardware-honest C++ tracking pipeline** (`UVRTrackingComponent`) where live OpenXR/MetaXR sensor frames and clearly labelled `SIMULATED` test inputs enter the **exact same validation, clamping, smoothing, neutral-fallback, and Control Rig mapping path**—verified visually via a linear HDR in-world mirror, an angled 3D World-Space VR dashboard, and an optional desktop spectator feed.

---

## 2. Key Architectural & Engineering Decisions

### Decision 1 — Native UE 5.9 MetaHuman + `FullBodyIK` (`PBIK`) Control Rig Over Custom C++ Bone Math
- **Why I pivoted from custom `FCSPose` math to `FullBodyIK` Control Rig:**
  - Initially I prototyped a lightweight glTF avatar (`brunette.glb`) with a custom C++ `FAnimInstanceProxy` TwoBoneIK solver. Hands-on VR testing exposed classic low-level pitfalls: glTF Interchange split meshes & renamed morph targets numerically, `FCSPose` child-bone flags could strand fingers, and fixed-root TwoBoneIK lacked spine/clavicle cooperation.
  - Moving to a **native UE 5.9 MetaHuman** (`SKM_Body` + `SKM_Face` + `ABP_Face` RigLogic) driven by a dedicated **`FullBodyIK` (`FRigUnit_PBIK`) Control Rig (`CR_MetaHumanVR`)** eliminated custom bone-space hacks completely:
    - `Root = pelvis`, `bAllowStretch = false`, `20` iterations, spine & clavicle stiffness weights.
    - `Head_Ctrl` drives full Pitch / Yaw / Roll head tilt with natural neck/upper-spine follow.
    - `HandL_Ctrl` / `HandR_Ctrl` drive 6DoF wrists (`-6 cm` palm-to-wrist offset + orthonormal `MakeFromXZ` palm orientation), gated by `UMotionControllerComponent::IsTracked()`.
    - Local-space additive finger-curl nodes after `PBIK` drive live Touch gestures (**Open**, **Point**, **Fist/Grab**, **Thumbs-Up**) without ever detaching finger sockets.

### Decision 2 — C++ Owns Data, Validation, Fallback & Calibration; Blueprints & Control Rig Own Assembly & Pose Solving
- **C++ (`Source/VRProfile/`):**
  - `VRTrackingTypes.h` — Clean `LIVE` / `SIMULATED` / `UNAVAILABLE` provenance & `Valid` / `InvalidFallback` / `DisabledFallback` / `StaleFallback` contracts.
  - `VRTrackingComponent` — OpenXR runtime/eye-tracker detection, NaN/confidence/staleness validation, neutral fallback decay, C7 neck-pivot torso alignment, height calibration, Quest Pro `SubmitExternalLiveEyeSample` / `SubmitExternalLiveFaceSample` ingestion seam, and direct `UControlRigComponent` driving of both `BodyControlRig` (`CR_MetaHumanVR`) and `FaceControlRig` (`Face_ControlBoard_CtrlRig`).
  - `VRMirrorActor` & `VRTrackingHUDWidget` — Linear HDR mirror capture, first-person gizmo masking, and shared 3D World-Space / Desktop telemetry dashboard.
- **Blueprints & Control Rig (`Content/VRProfile/`):**
  - `CR_MetaHumanVR`, `BP_VRDemoPawn` (inheriting `BP_XRPawn`), `BP_VRDemoGameMode`, `BP_VRMirror`, `WBP_TrackingHUD`, `M_VRMirror`, and `L_VRDemo`.

### Decision 3 — Hardware Honesty & Vendor-Agnostic Quest Pro Seam
- In default `Auto (Prefer Live)` mode on Quest 2, `Head & Hands` report **`LIVE` (green)** while `Eye` and `Face` honestly report **`UNAVAILABLE` (red)** in a safe neutral pose.
- Activating sliders, keyboard keys, or Touch demo buttons (`Right A` gaze presets, `Left Y` deterministic speaking sequence) explicitly flips badges to **`SIMULATED` (amber)**.
- Fault injection (`Left X` / `[F]`) injects `NaN` and `0.0` confidence into the validator, flipping status to **`UNAVAILABLE (INVALID -> NEUTRAL)`** and smoothly decaying MetaHuman RigLogic eyes and mouth back to neutral.

---

## 3. Four Real VR Bugs Diagnosed & Fixed Hands-On

1. **Duplicate First-Person VR Robot Hands & `BeginPlay` Hide Race in `SceneCapture2D`:**
   - *Cause:* `BP_XRPawn`'s floating robot hands rendered inside the mirror because `USceneCaptureComponent2D` has no player `ViewOwner` (ignoring `bOnlyOwnerSee`). Additionally, level-placed `BP_VRMirror_Main::BeginPlay()` ran before spawned `BP_VRDemoPawn`'s `BeginPlay()`, initially seeing `AvatarMesh == nullptr` and hiding it too.
   - *Fix:* Guarded `HideFirstPersonPawnPrimitives()` until `AvatarMesh` & `FaceMesh` are bound, explicitly removed both from `HiddenComponents`, and hid all remaining pawn primitives via `MirrorCapture->HideComponent()`.
2. **Double-Tonemapped Dark Mirror Reflection:**
   - *Cause:* `SCS_FinalColorLDR` bakes ACES tonemapping into sRGB; displaying it on an `Unlit` `Emissive` mirror ran ACES tonemapping a second time on the HMD camera, crushing shadows.
   - *Fix:* Switched `MirrorCapture` to **`SCS_FinalColorHDR`** → linear **`RTF_RGBA16f`** (`SAMPLERTYPE_LinearColor`) so tonemapping runs once, and added an **850-lumen shadowless vanity fill light** on `BP_VRMirror`.
3. **Seated vs. Standing Arm Stretching & Palm-to-Wrist Offset:**
   - *Cause:* Pinning the avatar to `FloorZ = 0` left shoulders 50+ cm above a seated user's hands, and OpenXR's `Grip` pose sits at the palm center (`~6 cm` past the wrist joint).
   - *Fix:* Anchored torso height to the estimated C7 neck pivot (`HmdLoc - HmdUp * 12 - HmdFwd * 7`), shifted wrist effectors `-6 cm` back along controller forward, gated IK by `IsTracked()`, and solved the upper body with `FullBodyIK` (`bAllowStretch = false`).
4. **Uncomfortable Left-Corner 2D UI in VR:**
   - *Cause:* 2D screen-space `AddToViewport()` HUDs sit outside the VR lens sweet spot and cause eye strain.
   - *Fix:* Mounted the live dashboard onto an angled (`22°`) **World-Space 3D `UWidgetComponent`** right beside the mirror at eye level (`~1.75 m`), added `[H]` to toggle the 2D PC overlay, and mapped conflict-free Touch shortcuts (`Grip/Trigger/Thumb` gestures, `Right A` gaze presets, `Right B` calibrate, `Left Y` speak test, `Left X` invalid fallback).

---

## 4. Recommended 3–5 Minute Demo Walkthrough Flow

1. **Embodiment, Calibration & Hand Gestures (`0:00–1:00`):** In VR facing the mirror, press **Right `B`** to calibrate & recenter. Show head tilt (pitch/yaw/roll), 6DoF arm/wrist movement, and live Touch gestures (**Open**, **Point** with Grip, **Fist** with Grip+Trigger, **Thumbs-Up**).
2. **Hardware Honesty (`1:00–1:25`):** Show the angled 3D board beside the mirror: `HEAD & HANDS = LIVE` (green), `EYE TRACKING = UNAVAILABLE` (red), `FACE / MOUTH = UNAVAILABLE` (red).
3. **Decoupled Eye Gaze & Blink (`1:25–2:05`):** Hold head still. Press **Right `A`** to cycle `Left → Right → Up → Down → Circle → Center` gaze and hold **`B`** (or HUD slider) for blink; highlight the **`SIMULATED` (amber)** badge and RigLogic eyeball/eyelid motion independent of head.
4. **Mouth & Facial Mapping (`2:05–2:40`):** Drag `Jaw Open`, `Smile`, `Pucker`, `Funnel` sliders and press **Left `Y`** (`Speak [V]`) for the `SIMULATED` speaking sequence.
5. **Invalid-Data Fallback & Spectator (`2:40–3:10`):** Press **Left `X`** (`Force Invalid [F]`) → show `UNAVAILABLE (INVALID -> NEUTRAL)` smooth decay to neutral, plus **`[M]`** desktop spectator camera toggle.
6. **Code & Rig Walkthrough (`3:10–4:30`):** Briefly show `VRTrackingComponent.cpp` (validation, fallback, ControlRig driving, Quest Pro `SubmitExternalLive*` seam), `CR_MetaHumanVR` (`FullBodyIK` + finger curls), and `BP_VRDemoPawn` / `BP_VRMirror`.

---

## 5. Crisp Answers for Likely Interview Follow-Ups

- **Quest Pro Live Eye & Face Integration:** Enable Meta's `OculusXR` (`MetaXR`) plugin + Meta Horizon Link Beta *Eye Tracking* (`XR_FB_eye_tracking_social`) and *Natural Facial Expressions* (`XR_FB_face_tracking2`). Poll `GetEyeGazesState()` and `GetFaceState()` (70 FACS weights + confidence) into `SubmitExternalLiveEyeSample()` and `SubmitExternalLiveFaceSample()`. Validate on device with a 9-point head-stationary gaze test, blink-gated gaze stabilization (`Blink > 0.75`), live speech gain tuning, and IR-occlusion fallback tests.
- **Scaling to 2 Remote VR Users + 1 Desktop Operator:** Server-authoritative session with client-authoritative local tracking acquisition. Each VR client sends ~20–30 Hz quantized tracking snapshots (HMD/hand transforms, 8-bit gesture/gaze/blink/face weights, and source/validity bitmask) via unreliable Server RPC; server validates bounds/rate and replicates to remote clients (`COND_SkipOwner`) for local `FullBodyIK` + RigLogic evaluation. The desktop operator connects as a non-VR `SpectatorPawn` using reliable RPCs to switch cameras, inspect both users' channel telemetry, and trigger remote fallback/recenter diagnostics.
- **Adding Seated & Lying Poses Without Leg Trackers:** Classify posture via calibrated `HmdFloorZ / StandingEyeHeight` (`> 0.82` Standing, `0.52–0.78` Seated, `< 0.42` + HMD pitch/up-vector Lying) with hysteresis or manual override; blend tracked upper-body effectors (`head`, `hand_l`, `hand_r`) over inferred lower-body pelvis/knee/foot poses in `FullBodyIK`, clearly documenting IK limits without lower-body trackers.

---

## 6. Workflow & Collaboration Note
I owned the system architecture, made the pivot from custom `FCSPose` math to a native MetaHuman + `FullBodyIK` Control Rig after hands-on testing, and verified every fix live on my Meta Quest 2. An AI coding assistant helped me a lot with accelerating C++ implementation, UE Python ControlRig/Blueprint automation scripts, and rapid debugging iteration—with every change verified directly against UE 5.9 engine headers, compiled cleanly with UnrealBuildTool, and tested on real VR hardware.
