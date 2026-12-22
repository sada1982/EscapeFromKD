#pragma once

#include "Styling/SlateBrush.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"

class UTexture2D;

enum class EKDPhase : uint8
{
    Title, Blackout, Wake, Approach, Stand, FirstFight, Escape, Whiteout, Result, Caught, GameOver
};

class SKDOverlay final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SKDOverlay) : _TitleTexture(nullptr), _AgreementTexture(nullptr) {}
        SLATE_ARGUMENT(UTexture2D*, TitleTexture)
        SLATE_ARGUMENT(UTexture2D*, AgreementTexture)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);

    EKDPhase Phase = EKDPhase::Title;
    float PhaseTime = 0.0f;
    float Progress = 0.0f;
    float PlaySeconds = 0.0f;
    int32 Kills = 0;
    int32 Total = 0;
    int32 Floor = 3;
    bool bReady = false;

private:
    FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
    int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
        FSlateWindowElementList& Elements, int32 LayerId, const FWidgetStyle& Style, bool bParentEnabled) const override;

    FSlateBrush Artwork;
    FSlateBrush Agreement;
    float ArtAspect = 16.f / 9.f;
};
