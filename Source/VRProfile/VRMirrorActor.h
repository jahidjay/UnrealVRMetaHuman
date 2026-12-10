#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VRMirrorActor.generated.h"

class USceneCaptureComponent2D;
class UStaticMeshComponent;
class UTextRenderComponent;
class UTextureRenderTarget2D;
class UVRTrackingComponent;

/**
 * In-world VR mirror + front-facing desktop spectator camera + live 3D status board.
 * Placed in front of the player so the headset remains unobstructed first-person while
 * clearly proving live head/hand embodiment, separate eye gaze, mouth mapping, and fallback.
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

	/** Mirror surface mesh (assign a plane with MI_VRMirror using RT_VRMirror). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "VR Mirror")
	TObjectPtr<UStaticMeshComponent> MirrorSurface;

	/** Front-facing camera capturing the avatar's face and upper body. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "VR Mirror")
	TObjectPtr<USceneCaptureComponent2D> MirrorCapture;

	/** Always-readable in-world status header visible inside the VR headset beside the mirror. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "VR Mirror")
	TObjectPtr<UTextRenderComponent> InWorldStatusText;

	/** RenderTarget asset (created automatically at runtime if left unset in Blueprint). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Mirror")
	TObjectPtr<UTextureRenderTarget2D> MirrorRenderTarget = nullptr;

	/** If true, sends MirrorCapture to the desktop VR spectator window on BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Mirror")
	bool bEnableDesktopSpectatorOnBeginPlay = true;

	/** Gently aim the capture camera at the player's upper body/face height for clear close-up proof. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Mirror")
	bool bTrackPlayerUpperBody = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Mirror")
	int32 RenderTargetSize = 1024;

private:
	UVRTrackingComponent* FindPlayerTrackingComponent() const;

	UPROPERTY(Transient)
	TWeakObjectPtr<UVRTrackingComponent> CachedTrackingComp;
};
