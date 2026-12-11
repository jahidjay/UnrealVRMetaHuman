#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VRMirrorActor.generated.h"

class UPointLightComponent;
class USceneCaptureComponent2D;
class UStaticMeshComponent;
class UTextRenderComponent;
class UTextureRenderTarget2D;
class UVRTrackingComponent;
class UWidgetComponent;

/**
 * In-world VR mirror + linear HDR capture + soft vanity fill light + ergonomic angled 3D VR dashboard.
 */
UCLASS()
class VRPROFILE_API AVRMirrorActor : public AActor
{
	GENERATED_BODY()

public:
	AVRMirrorActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "VR Mirror")
	TObjectPtr<USceneComponent> Root;

	/** Mirror surface mesh (plane with M_VRMirror using RT_VRMirror). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "VR Mirror")
	TObjectPtr<UStaticMeshComponent> MirrorSurface;

	/** Front-facing linear HDR camera capturing the avatar's face and upper body (avoids double-tonemapping). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "VR Mirror")
	TObjectPtr<USceneCaptureComponent2D> MirrorCapture;

	/** Soft shadowless vanity fill light so the avatar's eyes, eyelids, and lips are always evenly lit in the mirror. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "VR Mirror")
	TObjectPtr<UPointLightComponent> MirrorFillLight;

	/** Ergonomic World-Space 3D Tracking Dashboard mounted right beside the mirror at eye level inside VR. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "VR Mirror")
	TObjectPtr<UWidgetComponent> InWorldHUDWidget;

	/** Legacy text fallback (automatically hidden when InWorldHUDWidget is active). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "VR Mirror")
	TObjectPtr<UTextRenderComponent> InWorldStatusText;

	/** RenderTarget asset (upgraded to linear HDR RTF_RGBA16f at BeginPlay to prevent double-tonemapping). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Mirror")
	TObjectPtr<UTextureRenderTarget2D> MirrorRenderTarget = nullptr;

	/** Keep false on startup so desktop shows normal view + clickable HUD sliders; press [M] anytime for full Spectator view. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Mirror")
	bool bEnableDesktopSpectatorOnBeginPlay = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Mirror")
	bool bTrackPlayerUpperBody = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Mirror")
	int32 RenderTargetSize = 1024;

private:
	UVRTrackingComponent* FindPlayerTrackingComponent() const;
	void HideFirstPersonPawnPrimitives(const UVRTrackingComponent* Tracking);

	UPROPERTY(Transient)
	TWeakObjectPtr<UVRTrackingComponent> CachedTrackingComp;
};
