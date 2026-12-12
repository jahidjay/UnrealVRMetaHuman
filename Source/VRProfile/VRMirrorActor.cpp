#include "VRMirrorActor.h"

#include "VRTrackingComponent.h"
#include "VRTrackingHUDWidget.h"
#include "Components/PointLightComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/WidgetComponent.h"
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
	MirrorCapture->SetRelativeLocation(FVector(10.0f, 0.0f, 132.0f));
	MirrorCapture->FOVAngle = 56.0f;
	// ponytail: SCS_FinalColorHDR captures linear HDR pre-tonemap so our Unlit Emissive mirror plane
	// goes through the HMD's ACES tonemapper only ONCE instead of dark double-tonemapped LDR.
	MirrorCapture->CaptureSource = ESceneCaptureSource::SCS_FinalColorHDR;
	MirrorCapture->bCaptureEveryFrame = true;
	MirrorCapture->bCaptureOnMovement = false;

	MirrorFillLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MirrorFillLight"));
	MirrorFillLight->SetupAttachment(Root);
	MirrorFillLight->SetRelativeLocation(FVector(35.0f, 0.0f, 150.0f));
	MirrorFillLight->SetIntensityUnits(ELightUnits::Lumens);
	MirrorFillLight->SetIntensity(850.0f);
	MirrorFillLight->SetAttenuationRadius(360.0f);
	MirrorFillLight->SetSourceRadius(15.0f);
	MirrorFillLight->SetLightColor(FLinearColor(1.0f, 0.98f, 0.94f));
	MirrorFillLight->SetCastShadows(false);

	// Ergonomic 3D VR Dashboard right beside the mirror's right edge, angled 22 deg toward the player's eyes.
	InWorldHUDWidget = CreateDefaultSubobject<UWidgetComponent>(TEXT("InWorldHUDWidget"));
	InWorldHUDWidget->SetupAttachment(Root);
	InWorldHUDWidget->SetWidgetSpace(EWidgetSpace::World);
	InWorldHUDWidget->SetWidgetClass(UVRTrackingHUDWidget::StaticClass());
	InWorldHUDWidget->SetDrawSize(FIntPoint(510, 560));
	InWorldHUDWidget->SetRelativeLocation(FVector(12.0f, -112.0f, 128.0f));
	InWorldHUDWidget->SetRelativeRotation(FRotator(0.0f, 22.0f, 0.0f));
	InWorldHUDWidget->SetRelativeScale3D(FVector(0.135f));
	InWorldHUDWidget->SetBlendMode(EWidgetBlendMode::Transparent);
	InWorldHUDWidget->SetTwoSided(true);
	InWorldHUDWidget->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	InWorldStatusText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("InWorldStatusText"));
	InWorldStatusText->SetupAttachment(Root);
	InWorldStatusText->SetRelativeLocation(FVector(5.0f, 110.0f, 175.0f));
	InWorldStatusText->SetVisibility(false);
}

void AVRMirrorActor::BeginPlay()
{
	Super::BeginPlay();

	if (!MirrorRenderTarget)
	{
		MirrorRenderTarget = NewObject<UTextureRenderTarget2D>(this, TEXT("RT_VRMirrorDynamic"));
	}

	// Ensure linear HDR format matching SCS_FinalColorHDR so mirror brightness matches real scene lighting.
	MirrorRenderTarget->RenderTargetFormat = RTF_RGBA16f;
	MirrorRenderTarget->InitAutoFormat(RenderTargetSize, RenderTargetSize);
	MirrorRenderTarget->UpdateResourceImmediate(true);

	MirrorCapture->CaptureSource = ESceneCaptureSource::SCS_FinalColorHDR;
	MirrorCapture->FOVAngle = 56.0f;
	MirrorCapture->TextureTarget = MirrorRenderTarget;

	if (MirrorSurface && MirrorSurface->GetMaterial(0))
	{
		if (UMaterialInstanceDynamic* MID = MirrorSurface->CreateAndSetMaterialInstanceDynamic(0))
		{
			MID->SetTextureParameterValue(TEXT("MirrorTexture"), MirrorRenderTarget);
		}
	}

	if (InWorldHUDWidget)
	{
		TSubclassOf<UUserWidget> WidgetCls = InWorldHUDWidget->GetWidgetClass();
		if (!WidgetCls)
		{
			WidgetCls = UVRTrackingHUDWidget::StaticClass();
		}
		if (UVRTrackingHUDWidget* WorldHUD = CreateWidget<UVRTrackingHUDWidget>(GetWorld(), WidgetCls))
		{
			WorldHUD->bIsWorldSpacePanel = true;
			InWorldHUDWidget->SetWidget(WorldHUD);
		}
		if (InWorldStatusText)
		{
			InWorldStatusText->SetVisibility(false);
		}
	}

	if (UVRTrackingComponent* Tracking = FindPlayerTrackingComponent())
	{
		CachedTrackingComp = Tracking;
		HideFirstPersonPawnPrimitives(Tracking);
		Tracking->SetDesktopSpectatorTexture(MirrorRenderTarget, bEnableDesktopSpectatorOnBeginPlay);
		if (InWorldHUDWidget)
		{
			if (UVRTrackingHUDWidget* WorldHUD = Cast<UVRTrackingHUDWidget>(InWorldHUDWidget->GetUserWidgetObject()))
			{
				WorldHUD->SetTrackingComponent(Tracking);
			}
		}
	}
}

void AVRMirrorActor::HideFirstPersonPawnPrimitives(const UVRTrackingComponent* Tracking)
{
	if (!Tracking || !MirrorCapture)
	{
		return;
	}

	// Wait until UVRTrackingComponent::BeginPlay() has bound AvatarMesh!
	// Otherwise AvatarMesh is still nullptr during level actor BeginPlay and would get hidden too.
	USkeletalMeshComponent* AvatarMesh = Tracking->GetAvatarMesh();
	USkeletalMeshComponent* FaceMesh = Tracking->GetFaceMesh();
	if (!AvatarMesh)
	{
		return;
	}

	MirrorCapture->HiddenComponents.Remove(AvatarMesh);
	if (FaceMesh)
	{
		MirrorCapture->HiddenComponents.Remove(FaceMesh);
	}

	AActor* PawnOwner = Tracking->GetOwner();
	if (!PawnOwner)
	{
		return;
	}

	TArray<UPrimitiveComponent*> PawnPrimitives;
	PawnOwner->GetComponents<UPrimitiveComponent>(PawnPrimitives, true);
	for (UPrimitiveComponent* Prim : PawnPrimitives)
	{
		if (Prim && Prim != AvatarMesh && Prim != FaceMesh
			&& !Prim->GetName().Contains(TEXT("Avatar"))
			&& !Prim->GetName().Contains(TEXT("Face"))
			&& !Prim->GetName().Contains(TEXT("Body")))
		{
			MirrorCapture->HideComponent(Prim);
		}
	}

	TArray<AActor*> AttachedActors;
	PawnOwner->GetAttachedActors(AttachedActors, true, true);
	for (AActor* ChildActor : AttachedActors)
	{
		if (ChildActor)
		{
			MirrorCapture->HideActorComponents(ChildActor);
		}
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
		if (Tracking)
		{
			HideFirstPersonPawnPrimitives(Tracking);
			if (MirrorRenderTarget)
			{
				Tracking->SetDesktopSpectatorTexture(MirrorRenderTarget, bEnableDesktopSpectatorOnBeginPlay);
			}
			if (InWorldHUDWidget)
			{
				if (UVRTrackingHUDWidget* WorldHUD = Cast<UVRTrackingHUDWidget>(InWorldHUDWidget->GetUserWidgetObject()))
				{
					WorldHUD->SetTrackingComponent(Tracking);
				}
			}
		}
	}

	if (!Tracking)
	{
		return;
	}

	// Keep hiding any dynamically-spawned pawn gizmos (teleport/menu rays/weapons) from the mirror reflection.
	HideFirstPersonPawnPrimitives(Tracking);

	if (bTrackPlayerUpperBody && Tracking->BodyTargets.bHasHeadTransform && MirrorCapture)
	{
		// Slide mirror camera vertically (and softly horizontally along mirror plane) while keeping it strictly
		// perpendicular to the mirror surface so perspective never skews and the head never swings out of frame!
		const FVector LocalHead = GetActorTransform().InverseTransformPosition(Tracking->BodyTargets.HeadWorldTransform.GetLocation());
		const FVector CurrentRel = MirrorCapture->GetRelativeLocation();
		const float TargetY = FMath::Clamp(LocalHead.Y, -45.0f, 45.0f);
		const float TargetZ = FMath::Clamp(LocalHead.Z - 18.0f, 75.0f, 165.0f);
		MirrorCapture->SetRelativeLocation(FVector(
			CurrentRel.X,
			FMath::FInterpTo(CurrentRel.Y, TargetY, DeltaTime, 6.0f),
			FMath::FInterpTo(CurrentRel.Z, TargetZ, DeltaTime, 6.0f)));
		MirrorCapture->SetRelativeRotation(FRotator::ZeroRotator);
	}
}

UVRTrackingComponent* AVRMirrorActor::FindPlayerTrackingComponent() const
{
	const UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	return Pawn ? Pawn->FindComponentByClass<UVRTrackingComponent>() : nullptr;
}
