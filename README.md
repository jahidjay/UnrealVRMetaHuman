# VRProfile — Unreal Engine 5.9 PCVR MetaHuman Character & Tracking Demo

A C++ and Blueprint Unreal Engine 5.9 PCVR demo demonstrating live VR embodiment on a real **Meta Quest 2** headset using a **native UE 5.9 MetaHuman** driven by **FullBodyIK (`PBIK`) Control Rig** (head tilt/movement, 6DoF hands, and live Touch controller hand gestures) + **RigLogic Facial Controls**, with explicit `LIVE` / `SIMULATED` / `UNAVAILABLE` provenance badges, deterministic invalid-data neutral fallback, a linear HDR in-world mirror with a 3D World-Space VR dashboard, and a concrete **Meta Quest Pro** live eye/face integration and device-validation plan.

---

## 1. Environment, Hardware & Runtime

| Item | Details |
|---|---|
| **Engine** | Unreal Engine `5.9.0` (`5.9.0-60738873`, Win64, C++20 / Visual Studio 18 MSVC `14.50.35739`, Windows SDK `10.0.26100.0`) |
| **Test VR Headset** | **Meta Quest 2** (6DoF HMD + 6DoF Oculus Touch controllers) |
| **Headset Capabilities** | **Head, Hands & Touch Gestures:** LIVE 6DoF + analog Grip/Trigger/Thumb via OpenXR. **Eye Tracking:** Hardware NOT present (`UNAVAILABLE`). **Face Tracking:** Hardware NOT present (`UNAVAILABLE`). |
| **Hardware Access Plan** | Locally owned Meta Quest 2 tethered via USB-C Meta Quest Link (or Air Link) on the primary dev workstation for continuous hands-on PCVR testing. Target headset remains **Meta Quest Pro** (see Section 6 for integration & validation plan). |
| **Active PCVR Runtime** | **Meta Horizon Link OpenXR** (`1.210.0`, `XR_API_VERSION_1_0`, `oculus_openxr_64.json`) |
| **Development PC** | Windows 11 Pro (`10.0.26300`), AMD Ryzen 9 7900X (12C/24T), 32 GB RAM, NVIDIA GeForce RTX 3070 (8 GB VRAM) |
| **Target Refresh / FPS** | 72 Hz / 90 Hz PCVR (`r.ForwardShading=True`, `vr.InstancedStereo=True`) |
| **Measured Performance** | *(Record live `stat fps` / `stat unit` numbers during Quest 2 VR Preview / Packaged run)* |
| **Enabled Plugins** | Built-in UE 5.9 plugins only: `OpenXR`, `OpenXREyeTracker`, `OpenXRHandTracking`, `XRBase`, `MetaHumanCharacter`, `FullBodyIK`, `ControlRig`, `PICOController` (from UE VR Template), `PythonScriptPlugin` (Editor setup scripts only) |

---

## 2. Character Source & Licence

- **Character:** Native Unreal Engine 5.9 **MetaHuman** archetype included with Epic's built-in `MetaHumanCharacter` plugin:
  - **Body:** `/MetaHumanCharacter/Body/IdentityTemplate/SKM_Body` (`metahuman_base_skel`, `pelvis → spine_01..05 → neck_01/02 → head`, `clavicle → upperarm → lowerarm → hand → fingers`; `neck_01 = 133.0 cm`, `head = 143.4 cm`, eyes `≈ 151.0 cm`).
  - **Face:** `/MetaHumanCharacter/Face/SKM_Face` running `/MetaHumanCharacter/Face/ABP_Face` (`CopyPoseFromMesh` + RigLogic DNA) driven by `/MetaHumanCharacter/Face/Face_ControlBoard_CtrlRig`.
- **Licence:** Unreal Engine EULA / MetaHuman Terms of Service (built-in UE 5.9 `MetaHumanCharacter` plugin assets; no external third-party character download required to open or run).
- *(Note: `RawAssets/brunette.glb` from `met4citizen/TalkingHead`, CC BY-NC 4.0, and the earlier `/Game/VRProfile/Avatar/SK_VRAvatar` morph-target prototype remain in the repo for reference, while `BP_VRDemoPawn` runs the native UE 5.9 MetaHuman + FullBodyIK Control Rig.)*

---

## 3. Implementation Ownership (C++ vs Blueprints & Template Changes)

### Unmodified UE 5.9 VR Template & Built-In Plugin Assets Reused
- `Content/XRFramework/` (`BP_XRPawn`, `BP_XRGameMode`, `L_XRTemplate`, Enhanced Input actions)
- `Content/XRMannequins/` (first-person XR controller hand meshes kept visible in 1st-person HMD and hidden from the mirror)
- `Content/LevelPrototyping/`, `Content/VRSpectator/`, and UE 5.9 `MetaHumanCharacter` (`SKM_Body`, `SKM_Face`, `ABP_Face`, `Face_ControlBoard_CtrlRig`)

### New C++ Module (`Source/VRProfile/`) — Owns Data, Validation, Fallback, Calibration & ControlRig Driving
1. **`VRTrackingTypes.h`** — Data contract: `EVRTrackingSource` (`Live`, `Simulated`, `Unavailable`), `EVRChannelValidity` (`Valid`, `InvalidFallback`, `DisabledFallback`, `StaleFallback`), `EVRChannelInputMode`, `FVRRawEyeSample`, `FVRRawFaceSample`, `FVRResolvedEyeState`, `FVRResolvedFaceState`, `FVRCalibrationState`, `FVRBodyTrackingTargets`.
2. **`VRTrackingComponent.h/.cpp`** — Core `UActorComponent`:
   - Queries `GEngine->XRSystem` & `UEyeTrackerFunctionLibrary` to report active runtime, HMD model, and real hardware availability (never misreports simulated inputs as `LIVE`).
   - Validates every eye and face sample (`FMath::IsFinite` NaN/Inf rejection, `MinValidConfidence` gate, `MaxSampleAgeSec` staleness timeout, plus live fault-injection `bForceInvalidDataTest`).
   - Smoothly decays all gaze angles, blinks, and facial weights back to a safe neutral pose (`0.0`) on invalid, stale, or disabled channels (`FallbackDecaySpeed`).
   - Drives **`BodyControlRig` (`CR_MetaHumanVR`)** via `UControlRigComponent`:
     - Anchors torso to estimated C7 neck pivot so nodding/tilting keeps the body grounded whether standing or seated.
     - Feeds clamped Pitch/Yaw/Roll head tilt into `Head_Ctrl`, per-hand `IsTracked()`-gated 6DoF controller poses (`-6 cm` palm-to-wrist offset + orthonormal `MakeFromXZ` palm orientation) into `HandL_Ctrl` / `HandR_Ctrl`, and live Quest 2 Touch Grip/Trigger/Thumb inputs into `LeftGrasp`, `LeftIndexCurl`, `LeftThumbCurl`, `RightGrasp`, `RightIndexCurl`, `RightThumbCurl`.
   - Drives **`FaceControlRig` (`Face_ControlBoard_CtrlRig`)** for MetaHuman RigLogic eye gaze (`CTRL_C_eye`), eyelid blink (`CTRL_L/R_eye_blink`), jaw (`CTRL_C_jaw`), smile (`CTRL_L/R_mouth_cornerPull`), pucker (`purseU/D`), funnel (`funnelU/D`), frown (`cornerDepress`), and brows (`brow_raiseIn/Out`), plus a deterministic `SIMULATED` speaking sequence (`"Ah–Oh–Oo–Ee–Mmm"`).
   - Implements standing height calibration & recenter (`CalibrateHeightAndRecenter()`).
   - Exposes `SubmitExternalLiveEyeSample()` and `SubmitExternalLiveFaceSample()` as the exact live ingestion seam for Meta Quest Pro.
3. **`VRMirrorActor.h/.cpp`** — Linear HDR in-world mirror (`SCS_FinalColorHDR` → `RTF_RGBA16f` to prevent double-tonemapping), 850-lumen shadowless vanity fill light, explicit `MirrorCapture->HideComponent()` masking of `BP_XRPawn`'s first-person robot hands, angled 3D World-Space `UWidgetComponent` dashboard right beside the mirror, and optional desktop spectator routing (`[M]`).
4. **`VRTrackingHUDWidget.h/.cpp`** — Interactive Slate/UMG dashboard (`UUserWidget`) rendering on both the angled 3D VR panel beside the mirror and the PC desktop overlay (`[H]` to toggle), with color-coded `LIVE` (green) / `SIMULATED` (amber) / `UNAVAILABLE` (red) badges, calibration readout, eye/mouth test sliders, speaking test toggle, and invalid-data fallback trigger.

### New Control Rig, Blueprints & Scene Assets (`Content/VRProfile/`) — Owns Rigging, Assembly & Presentation
- `Content/VRProfile/MetaHuman/CR_MetaHumanVR` — Native UE 5.9 **`FullBodyIK` (`FRigUnit_PBIK`)** Control Rig (`Root = pelvis`, `bAllowStretch = false`, `20` iterations, spine & clavicle stiffness weights, `Head_Ctrl`, `HandL_Ctrl`, `HandR_Ctrl`) followed by local-space additive finger-curl gesture nodes (reproducible via `Scripts/CreateMetaHumanVRControlRig.py`).
- `Content/VRProfile/Blueprints/BP_VRDemoPawn` — Child of `BP_XRPawn` assembling `AvatarMesh` (`SKM_Body`), `FaceMesh` (`SKM_Face` + `ABP_Face`), `BodyControlRig` (`CR_MetaHumanVR`), `FaceControlRig` (`Face_ControlBoard_CtrlRig`), and `VRTracking` (reproducible via `Scripts/WireMetaHumanVRPawn.py`).
- `Content/VRProfile/Blueprints/BP_VRDemoGameMode`, `BP_VRMirror`, `WBP_TrackingHUD`
- `Content/VRProfile/Materials/M_VRMirror` (Unlit horizontally-flipped `1 - U` `LinearColor` mirror shader) & `RT_VRMirror` (`1024×1024`, `RTF_RGBA16f`)
- `Content/VRProfile/Levels/L_VRDemo` (clean copy of `L_XRTemplate` with `BP_VRMirror_Main` placed 1.75 m in front of `PlayerStart`; set as default map in `Config/DefaultEngine.ini`)

---

## 4. Actual Data Path (Meta Quest 2 PCVR)

```text
[Meta Quest 2 HMD + Touch Controllers]
        │ (USB-C / Air Link -> Meta Horizon Link OpenXR 1.210.0)
        ▼
[UE 5.9 OpenXR + XRBase]
   ├── HMD Camera + Left/Right Touch Grips & Analog Buttons ──► LIVE ──► UVRTrackingComponent
   │       └──► BodyControlRig (CR_MetaHumanVR: FullBodyIK PBIK + Local Finger Gestures)
   │              • Head tilt (Pitch/Yaw/Roll) + spine/neck follow
   │              • 6DoF Left & Right Arms/Wrists (bAllowStretch = false)
   │              • Live Touch Hand Gestures (Open / Point / Fist / Thumbs-Up)
   ├── UEyeTrackerFunctionLibrary::IsEyeTrackerConnected()
   │       └── Returns FALSE on Quest 2 ──► UNAVAILABLE (Neutral Fallback)
   │                                        OR user selects SIMULATED controls (Right A / Sliders / Keys)
   │                                              └──► ResolveEyeChannel() [Finite/Conf/Stale Validator]
   │                                                     └──► FaceControlRig (CTRL_C_eye, CTRL_L/R_eye_blink)
   └── Face Tracking Hardware
           └── Not present on Quest 2 ──► UNAVAILABLE (Neutral Fallback)
                                          OR user selects SIMULATED sliders / Speaking Test [Left Y / V]
                                                └──► ResolveFaceChannel() [Finite/Conf/Stale Validator]
                                                       └──► FaceControlRig (CTRL_C_jaw, cornerPull, purse, funnel, brow)
```

- **First-person HMD view:** `AvatarMesh` and `FaceMesh` use `bOwnerNoSee = true` (`AlwaysTickPoseAndRefreshBones`) so the headset stays completely unobstructed while first-person XR hands remain visible.
- **In-world Mirror & Desktop Spectator:** `BP_VRMirror` hides all non-MetaHuman pawn primitives via `MirrorCapture->HideComponent()`, renders the MetaHuman in linear HDR (`SCS_FinalColorHDR` → `RTF_RGBA16f`) under an 850-lumen vanity fill light, and displays the live tracking dashboard on an angled 3D World-Space panel right beside the mirror.

---

## 5. Setup & Controls

### Launching in VR Preview (Meta Quest 2)
1. Connect **Meta Quest 2** via Meta Quest Link (ensure Meta Horizon Link is set as the active Windows OpenXR runtime; disable VPNs like Cloudflare WARP if using Air Link over Wi-Fi).
2. Open `VRProfile.uproject` in **Unreal Engine 5.9** (default startup map is `/Game/VRProfile/Levels/L_VRDemo`).
3. Click the Play dropdown → **VR Preview**.
4. Face `BP_VRMirror_Main` and press **Right Touch `B`** (or keyboard **`R`** / HUD button) to calibrate height and recenter.

### Controls (VR Touch Controllers, Keyboard & 3D/Desktop HUD)
| Action | Quest 2 Controller | Keyboard | Desktop / 3D VR HUD |
|---|---|---|---|
| **Hand Gestures (LIVE)** | **Grip** (Point), **Grip+Trigger** (Fist), **Thumb lift** (Thumbs-Up), **Release** (Open) | — | — |
| **Recenter & Height Calibrate** | Right `B` or Right Stick Click | `R` | `Calibrate / Recenter [R]` |
| **Eye Mode: Auto (Live) / Sim / Off** | — | `1` / `2` / `3` | `Auto` / `Sim` / `Off` |
| **Simulated Eye Gaze (L/R/U/D)** | Right `A` (cycles Left/Right/Up/Down/Circle/Center) | `Arrow Keys` (`0` resets) | `Eye Gaze L/R`, `Eye Gaze D/U` sliders |
| **Simulated Blink (L/R)** | — | Hold `B` | `Blink Left / Right` slider |
| **Face Mode: Auto (Live) / Sim / Off** | — | `4` / `5` / `6` | `Auto` / `Sim` / `Off` |
| **Simulated Mouth Shapes** | — | Hold `J` (Jaw), `K` (Smile), `L` (Pucker) | `Jaw Open`, `Smile`, `Pucker`, `Funnel` sliders |
| **Simulated Speaking Sequence** | Left `Y` | `V` | `Speak [V]` |
| **Force Invalid Data (Fallback Test)** | Left `X` | `F` | `Force Invalid [F]` |
| **Toggle Desktop Spectator Camera** | — | `M` | `Spectator Cam [M]` |
| **Show / Hide 2D Desktop UI** | — | `H` | *(3D World-Space HUD stays beside mirror in VR)* |

---

## 6. Target Hardware Plan — Meta Quest Pro Integration & Validation (Q10)

### How Live Quest Pro Data Enters This Exact Pipeline
1. **Plugin & Runtime Configuration:**
   - Install/enable Meta's **MetaXR (`OculusXR`)** Unreal Engine plugin (matching the target UE version) alongside OpenXR.
   - In Meta Horizon Link Desktop App → *Settings → Beta*: enable **Developer Runtime Features**, **Eye tracking over Meta Quest Link**, and **Natural Facial Expressions over Meta Quest Link**.
   - In Project Settings → *Meta XR*: enable **Eye Tracking (`XR_FB_eye_tracking_social`)** and **Face Tracking (`XR_FB_face_tracking2`, Visual data source)**. (For standalone Android builds, request `com.oculus.permission.EYE_TRACKING` and `com.oculus.permission.FACE_TRACKING`.)
2. **Thin Vendor Adapter Component (`UMetaXRTrackingAdapter`):**
   - **Eyes:** Query `UOculusXREyeTrackingFunctionLibrary::GetEyeGazesState()` (or standard OpenXR `OpenXREyeTracker` via `XR_EXT_eye_gaze_interaction` already polled in `PollOpenXREyeTracker()`). Extract head-local yaw/pitch degrees, stereo gaze confidence, and per-eye eyelid closure (`EyesClosedL` / `EyesClosedR` from FaceTracking2), pack into `FVRRawEyeSample`, and call `UVRTrackingComponent::SubmitExternalLiveEyeSample()`.
   - **Face:** Query `UOculusXRFaceTrackingFunctionLibrary::GetFaceState()` (70 FACS weights + upper/lower face confidence), map into `FVRRawFaceSample`, and call `UVRTrackingComponent::SubmitExternalLiveFaceSample()`.
   - **Zero Downstream Changes:** `ResolveEyeChannel()`, `ResolveFaceChannel()`, NaN/confidence/staleness validation, neutral fallback decay, `FaceControlRig`, the mirror, and both HUDs automatically switch their badges from `UNAVAILABLE` / `SIMULATED` to **`LIVE`** (green).

### Concrete Quest Pro Device-Validation Plan & Unverified Items
1. **Runtime & Permission Smoke Test:** Verify Quest Pro Link exposes `XR_FB_eye_tracking_social` and `XR_FB_face_tracking2` cleanly and HUD badges read `LIVE`.
2. **Head-Stationary 9-Point Gaze Check:** Run Meta eye calibration, hold head still facing the mirror, fixate 9 points (center, L/R/U/D, 4 corners), and confirm MetaHuman eyeballs + eyelids track smoothly without head drift.
3. **Blink & Wink Gating Check:** Verify rapid blinks and asymmetric left/right winks drive `CTRL_L/R_eye_blink` without pupil-loss gaze snaps (gating gaze updates while `Blink > 0.75`).
4. **Facial & Speaking Calibration Pass:** Tune FACS→MetaHuman `Face_ControlBoard` gains and smoothing (`TrackingInterpSpeed`) on live speech and isolated expressions.
5. **Occlusion & Fallback Check:** Cover IR eye sensors / partially lift headset / toggle Link face/eye off at runtime and confirm immediate `InvalidFallback`/`StaleFallback` neutral decay.
6. **90 Hz Profiling:** Profile `stat unit` / GPU timings with live eye+face+mirror capture active.
- **Explicitly Unverified Until Quest Pro Hardware Is Available:** Live `XR_FB_eye_tracking_social` / `XR_FB_face_tracking2` Link handshake & latency, real IR confidence distributions, blink-time gaze spikes, FACS→RigLogic gain tuning, and MetaXR plugin binary compatibility with UE 5.9.

---

## 7. Known Issues, Reuse, AI Disclosure & Next Improvements

- **Known Limitations:**
  - Lower-body IK and seated/lying poses are intentionally out of scope for the core demo; `FullBodyIK` pins `pelvis` cleanly while solving upper spine, neck, head, clavicles, arms, and wrists.
  - The built-in MetaHuman archetype (`SKM_Body` + `SKM_Face`) uses the default lookdev clay/skin material until customized and assembled with hair/wardrobe in MetaHuman Creator (`Content/VRProfile/MetaHuman/MHC_VRHero`).
  - UE 5.9's OpenXR loader logs a harmless non-fatal `xrCreateInstance called with invalid API version 1.1` message against Meta Horizon Link's 1.0 loader before falling back cleanly to OpenXR 1.0.
- **Reused Assets & AI Disclosure:**
  - Reused UE 5.9 VR Template (`XRFramework`, `XRMannequins`), UE 5.9 built-in `MetaHumanCharacter` archetype (`SKM_Body`, `SKM_Face`, `ABP_Face`, `Face_ControlBoard_CtrlRig`), and built-in `OpenXR` / `FullBodyIK` / `ControlRig` plugins.
  - An AI coding assistant helped significantly with drafting C++ tracking/validation/ControlRig/HUD code, UE Python asset-setup scripts, and documentation; all architectural decisions, engine-header verification, compilation, and live Meta Quest 2 PCVR debugging/verification were directed and executed locally.
- **Actual Hours Spent:** *(Update with your exact total hours after Quest 2 recording)*
- **Next Improvements:**
  - Integrate MetaXR `UOculusXREyeTrackingFunctionLibrary` + `UOculusXRFaceTrackingFunctionLibrary` adapter on Quest Pro and verify on-device.
  - Assemble a styled MetaHuman via `MHC_VRHero` (wardrobe + groom) and add seated/lying height-ratio pose states over `FullBodyIK`.
  - Add an optional `AUDIO_DRIVEN` microphone viseme mode (explicitly labelled `AUDIO_DRIVEN`) for headsets without facial cameras.
