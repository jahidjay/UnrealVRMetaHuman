#include "VRMirrorActor.h"

#include "VRTrackingComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetMathLibrary.h"

AVRMirrorActor::AVRMirrorActor()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	MirrorSurface = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MirrorSurface"));
	MirrorSurface->SetupAttachment(Root);
	MirrorSurface->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	MirrorCapture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("MirrorCapture"));
	MirrorCapture->SetupAttachment(Root);
	MirrorCapture->SetRelativeLocation(FVector(10.0f, 0.0f, 145.0f));
	MirrorCapture->FOVAngle = 42.0f;
	MirrorCapture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	MirrorCapture->bCaptureEveryFrame = true;
	MirrorCapture->bCaptureOnMovement = false;

	InWorldStatusText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("InWorldStatusText"));
	InWorldStatusText->SetupAttachment(Root);
	InWorldStatusText->SetRelativeLocation(FVector(5.0f, 110.0f, 175.0f));
	InWorldStatusText->SetHorizontalAlignment(EHTA_Left);
	InWorldStatusText->SetVerticalAlignment(EVRTA_TextTop);
	InWorldStatusText->SetWorldSize(7.5f);
	InWorldStatusText->SetTextRenderColor(FColor::White);
	InWorldStatusText->SetText(FText::FromString(TEXT("VR Tracking Status Initializing...")));
}

void AVRMirrorActor::BeginPlay()
{
	Super::BeginPlay();

	// Create a dynamic render target if one wasn't assigned in the Blueprint.
	if (!MirrorRenderTarget)
	{
		MirrorRenderTarget = NewObject<UTextureRenderTarget2D>(this, TEXT("RT_VRMirrorDynamic"));
		MirrorRenderTarget->RenderTargetFormat = RTF_RGBA8_SRGB;
		MirrorRenderTarget->InitAutoFormat(RenderTargetSize, RenderTargetSize);
		MirrorRenderTarget->UpdateResourceImmediate(true);
	}

	MirrorCapture->TextureTarget = MirrorRenderTarget;

	// Bind MirrorRenderTarget into dynamic material instance if the surface material exposes "MirrorTexture".
	if (MirrorSurface && MirrorSurface->GetMaterial(0))
	{
		if (UMaterialInstanceDynamic* MID = MirrorSurface->CreateAndSetMaterialInstanceDynamic(0))
		{
			MID->SetTextureParameterValue(TEXT("MirrorTexture"), MirrorRenderTarget);
		}
	}

	if (UVRTrackingComponent* Tracking = FindPlayerTrackingComponent())
	{
		CachedTrackingComp = Tracking;
		Tracking->SetDesktopSpectatorTexture(MirrorRenderTarget, bEnableDesktopSpectatorOnBeginPlay);
	}
}

void AVRMirrorActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UVRTrackingComponent* Tracking = CachedTrackingComp.Get();
	if (!Tracking)
	{
		Tracking = FindPlayerTrackingComponent();
		CachedTrackingComp = Tracking;
		if (Tracking && MirrorRenderTarget)
		{
			Tracking->SetDesktopSpectatorTexture(MirrorRenderTarget, bEnableDesktopSpectatorOnBeginPlay);
		}
	}

	if (!Tracking)
	{
		return;
	}

	if (InWorldStatusText)
	{
		InWorldStatusText->SetText(FText::FromString(Tracking->BuildStatusSummaryText()));
	}

	if (bTrackPlayerUpperBody && Tracking->BodyTargets.bHasHeadTransform && MirrorCapture)
	{
		const FVector HeadLoc = Tracking->BodyTargets.HeadWorldTransform.GetLocation();
		const FVector AimPoint = HeadLoc - FVector(0.0f, 0.0f, 12.0f); // Center on face & upper chest.
		const FRotator LookRot = UKismetMathLibrary::FindLookAtRotation(MirrorCapture->GetComponentLocation(), AimPoint);
		MirrorCapture->SetWorldRotation(FMath::RInterpTo(MirrorCapture->GetComponentRotation(), LookRot, DeltaTime, 6.0f));
	}
}

UVRTrackingComponent* AVRMirrorActor::FindPlayerTrackingComponent() const
{
	const UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	return Pawn ? Pawn->FindComponentByClass<UVRTrackingComponent>() : nullptr;
}
