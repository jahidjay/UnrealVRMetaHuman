# VRProfile — Unreal Engine 5.9 PCVR Character & Tracking Demo

A compact, C++ and Blueprint Unreal Engine 5.9 PCVR demo demonstrating live VR embodiment on a real **Meta Quest 2** headset, separate head/eye/face tracking pipelines with explicit `LIVE` / `SIMULATED` / `UNAVAILABLE` provenance badges, deterministic invalid-data neutral fallback, an in-world mirror + desktop spectator camera, and a concrete **Meta Quest Pro** live eye/face integration and device-validation plan.

---

## 1. Environment, Hardware & Runtime

| Item | Details |
|---|---|
| **Engine** | Unreal Engine `5.9.0` (`5.9.0-60738873`, Win64, C++20 / Visual Studio 18 MSVC `14.50.35739`, Windows SDK `10.0.26100.0`) |
| **Test VR Headset** | **Meta Quest 2** (6DoF HMD + 6DoF Oculus Touch controllers) |
| **Headset Capabilities** | **Head & Hands:** LIVE 6DoF via OpenXR. **Eye Tracking:** Hardware NOT present (`UNAVAILABLE`). **Face Tracking:** Hardware NOT present (`UNAVAILABLE`). |
| **Hardware Access Plan** | Locally owned Meta Quest 2 tethered via USB-C Meta Quest Link (or Air Link) on the primary dev workstation for continuous hands-on PCVR testing. Target headset remains **Meta Quest Pro** (see Section 6 for integration & validation plan). |
| **Active PCVR Runtime** | **Meta Horizon Link OpenXR** (`1.210.0`, `XR_API_VERSION_1_0`, `oculus_openxr_64.json`) |
| **Development PC** | Windows 11 Pro (`10.0.26300`), AMD Ryzen 9 7900X (12C/24T), 32 GB RAM, NVIDIA GeForce RTX 3070 (8 GB VRAM) |
| **Target Refresh / FPS** | 72 Hz / 90 Hz PCVR (`r.ForwardShading=True`, `vr.InstancedStereo=True`) |
| **Measured Performance** | *(Record live `stat fps` / `stat unit` numbers during Quest 2 VR Preview / Packaged run)* |
| **Enabled Plugins** | `OpenXR`, `OpenXREyeTracker`, `OpenXRHandTracking`, `XRBase`, `PICOController` (from UE VR Template), `PythonScriptPlugin` (Editor setup automation only) |

---

## 2. Character Source & Licence

- **Source Asset:** `brunette.glb` from [met4citizen/TalkingHead](https://github.com/met4citizen/TalkingHead/blob/main/avatars/brunette.glb) (created with Ready Player Me).
- **Licence:** **CC BY-NC 4.0** (free for non-commercial use / technical assessment; full attribution to Ready Player Me & `met4citizen/TalkingHead`).
- **Rig & Blendshapes:** Full Mixamo-compatible humanoid skeleton (`Hips`, `Spine2`, `Neck`, `Head`, `LeftEye`, `RightEye`, `LeftArm/ForeArm/Hand`, `RightArm/ForeArm/Hand`, verified eye height = `163.4 cm`) with **72 named morph targets** (all 52 Apple ARKit facial blendshapes + 15 Oculus Visemes + convenience shapes).
- **Import Preprocessing (`Scripts/ConvertAvatarToFBX.py`):** Automated headless Blender 5.0 pass that unpacked all 16 PBR PNG textures, removed the `Wolf3D_Glasses` mesh so eye gaze and eyelids remain unobstructed, and joined the skinned submeshes into a single `RawAssets/SK_VRAvatar.fbx` imported cleanly into `/Game/VRProfile/Avatar/SK_VRAvatar`.

---

## 3. Implementation Ownership (C++ vs Blueprints & Template Changes)

### Unmodified UE 5.9 VR Template Assets Reused
- `Content/XRFramework/` (`BP_XRPawn`, `BP_XRGameMode`, `L_XRTemplate`, Enhanced Input actions)
- `Content/XRMannequins/` (first-person XR controller hand meshes kept visible for the player)
- `Content/LevelPrototyping/` & `Content/VRSpectator/`

### New C++ Module (`Source/VRProfile/`) — Owns Data, Validation, Fallback, Calibration & Pose Math
1. **`VRTrackingTypes.h`** — Data contract: `EVRTrackingSource` (`Live`, `Simulated`, `Unavailable`), `EVRChannelValidity` (`Valid`, `InvalidFallback`, `DisabledFallback`, `StaleFallback`), `EVRChannelInputMode`, `FVRRawEyeSample`, `FVRRawFaceSample`, `FVRResolvedEyeState`, `FVRResolvedFaceState`, `FVRCalibrationState`, `FVRBodyTrackingTargets`.
2. **`VRTrackingComponent.h/.cpp`** — Core `UActorComponent`:
   - Queries `GEngine->XRSystem` & `UEyeTrackerFunctionLibrary` to report active runtime, HMD model, and real hardware availability (never misreports simulated inputs as `LIVE`).
   - Validates every eye and face sample (`FMath::IsFinite` NaN/Inf rejection, `MinValidConfidence` gate, `MaxSampleAgeSec` staleness timeout, plus live fault-injection `bForceInvalidDataTest`).
   - Smoothly decays all gaze angles, blinks, and facial morph weights back to a safe neutral pose (`0.0`) on invalid, stale, or disabled channels (`FallbackDecaySpeed`).
   - Maps validated eye gaze (`±35°` yaw, `±25°` pitch) + blink weights to `SK_VRAvatar`'s ARKit eyelid/eye-look morphs (`eyeLookIn/Out/Up/Down`, `eyeBlinkLeft/Right`, `eyeWideLeft/Right`) and maps face channels + deterministic `SIMULATED` speaking sequence (`"Ah - Oh - Oo - Ee - Mmm"`) to `jawOpen`, `mouthOpen`, `mouthSmileLeft/Right`, `mouthPucker`, `mouthFunnel`, `mouthFrownLeft/Right`, `browInnerUp/OuterUp`, and `viseme_aa/O/U/E`.
   - Implements standing height calibration & recenter (`CalibrateHeightAndRecenter()` using OpenXR `LocalFloor` HMD Z height vs `163.4 cm` avatar eye height + `ResetOrientationAndPosition`).
   - Exposes `SubmitExternalLiveEyeSample()` and `SubmitExternalLiveFaceSample()` as the exact live ingestion seam for Meta Quest Pro.
3. **`VRAvatarAnimInstance.h/.cpp`** — Thread-safe `UAnimInstance` + `FVRAvatarAnimInstanceProxy` evaluating `Neck`, `Head`, strictly independent `LeftEye` / `RightEye` bone rotations (using conjugate Component-Space delta quaternions invariant to glTF/Mixamo bone roll), and `LeftArm/ForeArm/Hand` + `RightArm/ForeArm/Hand` via Unreal's `AnimationCore::SolveTwoBoneIK`.
4. **`VRMirrorActor.h/.cpp`** — Base actor for the in-world VR mirror (`USceneCaptureComponent2D` → `RT_VRMirror`), front-facing desktop spectator routing (`SetSpectatorScreenTexture` / `ESpectatorScreenMode::Texture`), and in-world 3D status board (`UTextRenderComponent`).
5. **`VRTrackingHUDWidget.h/.cpp`** — Interactive Slate/UMG dashboard (`UUserWidget`) displaying live color-coded `LIVE` (green) / `SIMULATED` (amber) / `UNAVAILABLE` (red) badges, calibration readout, eye/mouth test sliders, mode toggles, speaking test toggle, and invalid-data fallback button.

### New Blueprints & Scene Assets (`Content/VRProfile/`) — Owns Configuration & Presentation
- `Content/VRProfile/Avatar/SK_VRAvatar` & `ABP_VRAvatar` (child of `UVRAvatarAnimInstance`)
- `Content/VRProfile/Blueprints/BP_VRDemoPawn` (child of `BP_XRPawn`, adds `AvatarMesh` with `bOwnerNoSee=true` & `AlwaysTickPoseAndRefreshBones` plus `VRTracking` component)
- `Content/VRProfile/Blueprints/BP_VRDemoGameMode` (child of `BP_XRGameMode`, sets `DefaultPawnClass = BP_VRDemoPawn`)
- `Content/VRProfile/Blueprints/BP_VRMirror` (child of `AVRMirrorActor`, configures mirror plane + `M_VRMirror` + `RT_VRMirror`)
- `Content/VRProfile/Blueprints/WBP_TrackingHUD` (child of `UVRTrackingHUDWidget`)
- `Content/VRProfile/Materials/M_VRMirror` (Unlit horizontally-flipped `1 - U` mirror shader) & `RT_VRMirror` (`1024×1024`)
- `Content/VRProfile/Levels/L_VRDemo` (clean copy of `L_XRTemplate` with `BP_VRMirror_Main` positioned 1.75 m in front of `PlayerStart`; set as default map in `Config/DefaultEngine.ini`)

---

## 4. Actual Data Path (Meta Quest 2 PCVR)

```text
[Meta Quest 2 HMD + Touch Controllers]
        │ (USB-C / Air Link -> Meta Horizon Link OpenXR)
        ▼
[UE 5.9 OpenXR + XRBase]
   ├── HMD Camera + Left/Right MotionControllers ──► LIVE ──► UVRTrackingComponent::BodyTargets
   │                                                                └──► FVRAvatarAnimInstanceProxy
   │                                                                       • Root alignment + Neck/Head delta
   │                                                                       • TwoBoneIK Left & Right Arms
   ├── UEyeTrackerFunctionLibrary::IsEyeTrackerConnected()
   │       └── Returns FALSE on Quest 2 ──► UNAVAILABLE (Neutral Fallback)
   │                                        OR user selects SIMULATED controls (Sliders / Keys)
   │                                              └──► ResolveEyeChannel() [Finite/Conf/Stale Validator]
   │                                                     ├──► LeftEye / RightEye Bone Rotations
   │                                                     └──► ARKit Eyelid & Eye-Look Morph Targets
   └── Face Tracking Hardware
           └── Not present on Quest 2 ──► UNAVAILABLE (Neutral Fallback)
                                          OR user selects SIMULATED sliders / Speaking Test [V]
                                                └──► ResolveFaceChannel() [Finite/Conf/Stale Validator]
                                                       └──► ARKit + Oculus Viseme Morph Targets
```

- **First-person HMD view:** `AvatarMesh` uses `bOwnerNoSee = true` so the headset stays completely unobstructed while first-person XR hands remain visible.
- **In-world Mirror & Desktop Spectator:** `BP_VRMirror` (separate actor, so `bOwnerNoSee` does not hide the avatar from its `SceneCaptureComponent2D`) captures the avatar's face and upper body into `RT_VRMirror`, rendered horizontally flipped on the mirror plane in VR and optionally routed unflipped to the PC desktop spectator screen (`[M]`).

---

## 5. Setup & Controls

### Launching in VR Preview (Meta Quest 2)
1. Connect **Meta Quest 2** via Meta Quest Link (ensure Meta Horizon Link is set as the active Windows OpenXR runtime).
2. Open `VRProfile.uproject` in **Unreal Engine 5.9** (default startup map is `/Game/VRProfile/Levels/L_VRDemo`).
3. Click the Play dropdown → **VR Preview**.
4. Stand facing forward toward the in-world mirror and press **Right Touch `B`** (or keyboard **`R`** / HUD button) to calibrate height and recenter.

### Controls (VR Controllers, Keyboard & Desktop HUD)
| Action | Quest 2 Controller | Keyboard | Desktop / In-World 3D HUD |
|---|---|---|---|
| **Recenter & Height Calibrate** | Right `B` or Right Stick Click | `R` | `Calibrate / Recenter [R]` |
| **Eye Mode: Auto (Live) / Sim / Off** | — | `1` / `2` / `3` | `Auto` / `Sim` / `Off` |
| **Simulated Eye Gaze (L/R/U/D)** | Right `A` (cycles Left/Right/Up/Down/Circle/Center) | `Arrow Keys` (`0` resets) | `Eye Gaze L/R`, `Eye Gaze D/U` sliders |
| **Simulated Blink (L/R)** | Right Trigger (analog `0..1`) | Hold `B` | `Blink Left / Right` slider |
| **Face Mode: Auto (Live) / Sim / Off** | — | `4` / `5` / `6` | `Auto` / `Sim` / `Off` |
| **Simulated Mouth Shapes** | Left Trigger (analog `Jaw Open`) | Hold `J` (Jaw), `K` (Smile), `L` (Pucker) | `Jaw Open`, `Smile`, `Pucker`, `Funnel` sliders |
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
   - In Project Settings → *Meta XR*: enable **Eye Tracking (`XR_FB_eye_tracking_social`)** and **Face Tracking (`XR_FB_face_tracking2`, Visual data source)**. (For standalone Android builds, also request `com.oculus.permission.EYE_TRACKING` and `com.oculus.permission.FACE_TRACKING`.)
2. **Thin Vendor Adapter Component (`UMetaXRTrackingAdapter`):**
   - **Eyes:** Query `UOculusXREyeTrackingFunctionLibrary::GetEyeGazesState()` (or standard OpenXR `OpenXREyeTracker` via `XR_EXT_eye_gaze_interaction` already polled in `PollOpenXREyeTracker()`). Extract head-local yaw/pitch degrees, stereo gaze confidence, and per-eye eyelid closure (`EyesClosedL` / `EyesClosedR` from FaceTracking2), pack into `FVRRawEyeSample`, and call `UVRTrackingComponent::SubmitExternalLiveEyeSample()`.
   - **Face:** Query `UOculusXRFaceTrackingFunctionLibrary::GetFaceState()` (70 FACS expression weights + region confidence for upper/lower face). Map directly into `FVRRawFaceSample` (e.g., `JawDrop -> JawOpen`, `LipCornerPullerL/R -> MouthSmile`, `LipPuckerL/R -> MouthPucker`, `LipFunnel* -> MouthFunnel`, `InnerBrowRaiserL/R -> BrowRaise`, plus full 52-weight pass-through to `SK_VRAvatar`'s ARKit morph targets) and call `UVRTrackingComponent::SubmitExternalLiveFaceSample()`.
   - **Zero Downstream Changes:** `ResolveEyeChannel()`, `ResolveFaceChannel()`, NaN/confidence/staleness validation, neutral fallback decay, `FVRAvatarAnimInstanceProxy`, the mirror, and the HUD automatically switch their badges from `UNAVAILABLE` / `SIMULATED` to **`LIVE`** (green).

### Concrete Quest Pro Device-Validation Plan
1. **Runtime & Permission Smoke Test:** Verify Quest Pro Link exposes `XR_FB_eye_tracking_social` and `XR_FB_face_tracking2` cleanly, HUD badges read `LIVE`, and runtime/HMD strings report Meta Quest Pro.
2. **Head-Stationary Gaze Decoupling Check:** Run Meta's built-in eye calibration, hold head stationary facing the mirror, fixate 9 points (center, L/R/U/D, 4 corners), and verify avatar eyeballs + eyelids track smoothly without head drift and within `±35°` yaw / `±25°` pitch.
3. **Blink & Wink Check:** Verify rapid symmetric blinks, slow squints, and asymmetric left/right winks drive `eyeBlinkLeft` / `eyeBlinkRight` without false gaze snaps (suppressing gaze updates while `Blink > 0.75`).
4. **Facial & Speaking Calibration Pass:** Record a live speaking sentence + isolated expressions (jaw drop, smile, pucker, funnel, brow raise); tune per-expression gain/deadzone curves (`FACS -> ARKit`) and smoothing (`TrackingInterpSpeed`) so micro-jitter is eliminated without sluggish latency.
5. **Occlusion & Fallback Verification:** Cover IR eye sensors / partially lift headset / revoke Link eye/face toggle at runtime; verify `Validity` transitions immediately to `InvalidFallback` / `StaleFallback`, badge switches to `UNAVAILABLE`, and face/eyes decay smoothly to neutral with zero NaN explosions.
6. **Performance Verification:** Profile `stat unit` and GPU timings at Quest Pro's 90 Hz target with live eye+face+mirror capture active.

### Explicitly Unverified Until Quest Pro Hardware Is Available
- Live `XR_FB_eye_tracking_social` and `XR_FB_face_tracking2` runtime permissions, Link beta handshake, and sensor frame rate/latency on physical Quest Pro hardware.
- Real IR-camera confidence score distributions, blink-time gaze spikes, and per-blendshape FACS→ARKit gain tuning on `SK_VRAvatar`.
- Any UE 5.9 compatibility lag in Meta's official MetaXR plugin binary release (Meta typically ships MetaXR binaries for stable LTS/current UE releases; pinning to the latest MetaXR-supported UE version would be required for production Quest Pro deployment).

---

## 7. Test Steps (Demo Verification Checklist)

1. **VR Embodiment & Calibration:** Enter VR Preview on Meta Quest 2 → look at `BP_VRMirror_Main` → press `B` (or `R`) → verify height scale updates in HUD and avatar mirrors live head turns/tilts and left/right hand movements cleanly while HMD remains unobstructed first-person.
2. **Hardware Honesty (`UNAVAILABLE`):** In default `Auto` mode, confirm `HEAD & HANDS = LIVE (green)` while `EYE TRACKING = UNAVAILABLE (red)` and `FACE / MOUTH = UNAVAILABLE (red)` on Quest 2.
3. **Separate Eye Movement (`SIMULATED`):** Hold head still facing the mirror → move `Eye Gaze L/R`, `Eye Gaze D/U`, and `Blink` sliders (or press `Arrow Keys` / `B`) → confirm badge flips to `SIMULATED (amber)` and eyeballs + eyelids move cleanly without moving the head.
4. **Mouth / Face Mapping (`SIMULATED`):** Drag `Jaw Open`, `Smile`, `Pucker`, `Funnel` sliders (or hold `J`/`K`/`L`), then toggle `Speak [V]` (or Left `Y`) → confirm badge shows `SIMULATED [SIM SPEAK]` and mouth/jaw/visemes articulate cleanly.
5. **Invalid Data Fallback:** Press `F` (or Left `X` / `Force Invalid [F]`) while eyes and mouth are active → confirm C++ validator rejects NaN/zero-confidence frames, badges show `UNAVAILABLE (INVALID -> NEUTRAL)`, and avatar eyes + mouth smoothly return to neutral.
6. **Desktop Spectator Camera:** Press `M` (or `Spectator Cam [M]`) → confirm PC desktop window switches to the front-facing avatar mirror view while the Quest 2 headset remains first-person.

---

## 8. Known Issues, Time Spent, AI Use & Next Improvements

- **Known Limitations:**
  - Lower-body IK and seated/lying poses are intentionally out of scope for the core demo; avatar legs stay in grounded standing reference pose while root tracks HMD floor XY and softly follows HMD yaw.
  - Ready Player Me hand wrist roll/pitch orientation uses TwoBoneIK position effectors without full finger-curl retargeting onto the avatar mesh (first-person XR hands still show full Touch finger curl).
  - UE 5.9's OpenXR loader logs a harmless non-fatal `xrCreateInstance called with invalid API version 1.1` message against Meta Horizon Link's 1.0 loader before falling back cleanly to OpenXR 1.0.
- **Reused Assets & AI Disclosure:**
  - Reused UE 5.9 VR Template (`XRFramework`, `XRMannequins`), `brunette.glb` (Ready Player Me / `met4citizen/TalkingHead`, CC BY-NC 4.0), and Blender 5.0 for FBX conversion.
  - AI coding assistance (Antigravity / Gemini) was used to draft C++ tracking/validation/AnimProxy/HUD code, headless Blender/UE Python setup scripts, and documentation; all C++ compilation, asset imports, and live Quest 2 PCVR verification were executed locally.
- **Actual Hours Spent:** *(Update with your exact total hours after Quest 2 testing & recording)*
- **Next Improvements:**
  - Integrate MetaXR `UOculusXREyeTrackingFunctionLibrary` + `UOculusXRFaceTrackingFunctionLibrary` adapter on Quest Pro and verify on-device.
  - Add wrist/hand orientation + Touch controller finger-curl retargeting onto the avatar hands and add seated/lying height-ratio pose blending with FullBodyIK.
  - Add an optional `AUDIO_DRIVEN` microphone viseme mode (explicitly labelled `AUDIO_DRIVEN`) for headsets without facial cameras.
