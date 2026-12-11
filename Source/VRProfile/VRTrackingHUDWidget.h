#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VRTrackingHUDWidget.generated.h"

class UVRTrackingComponent;

/**
 * Interactive tracking status & simulation control panel.
 * Renders cleanly on both the PC desktop overlay and an in-world VR WidgetComponent,
 * showing per-channel LIVE / SIMULATED / UNAVAILABLE badges, calibration, sliders,
 * speaking test sequence, and neutral fallback fault-injection.
 */
UCLASS(Blueprintable)
class VRPROFILE_API UVRTrackingHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "VR Tracking|HUD")
	void SetTrackingComponent(UVRTrackingComponent* InTrackingComponent);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|HUD")
	FString PanelTitle = TEXT("VR PROFILE — TRACKING & FALLBACK MONITOR");

	/** Set true automatically when mounted on AVRMirrorActor's 3D World-Space UWidgetComponent. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VR Tracking|HUD")
	bool bIsWorldSpacePanel = false;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UVRTrackingComponent* GetTracking() const;
	TSharedRef<SWidget> BuildBadgeRow(const FString& ChannelLabel, TAttribute<FText> StatusText, TAttribute<FSlateColor> BadgeColor, TAttribute<FText> DetailText);
	TSharedRef<SWidget> BuildSliderRow(const FString& Label, TAttribute<float> ValueAttr, TFunction<void(float)> OnChanged);
	TSharedRef<SWidget> BuildActionButton(const FString& Label, TFunction<void()> OnClicked, TAttribute<FSlateColor> BgColor = FLinearColor(0.18f, 0.22f, 0.30f, 1.0f));

	UPROPERTY(Transient)
	mutable TWeakObjectPtr<UVRTrackingComponent> CachedTracking;
};
