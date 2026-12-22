#include "SKDOverlay.h"

#include "Engine/Texture2D.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Rendering/SlateResourceHandle.h"
#include "Styling/CoreStyle.h"

void SKDOverlay::Construct(const FArguments& InArgs)
{
    SetCanTick(false);
    ForceVolatile(true);
    SetVisibility(EVisibility::HitTestInvisible);
    SetClipping(EWidgetClipping::ClipToBounds);
    if (UTexture2D* Texture = InArgs._TitleTexture)
    {
        Artwork.SetResourceObject(Texture);
        Artwork.DrawAs = ESlateBrushDrawType::Image;
        Artwork.ImageType = ESlateBrushImageType::FullColor;
        Artwork.SetImageSize(FVector2f(float(Texture->GetSizeX()), float(Texture->GetSizeY())));
        ArtAspect = float(Texture->GetSizeX()) / FMath::Max(1, Texture->GetSizeY());
    }
}

static void DrawEyelids(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 Layer, float Open)
{
    const FVector2f Size = Geometry.GetLocalSize();
    const FSlateRenderTransform& Transform = Geometry.GetAccumulatedRenderTransform();
    constexpr int32 Segments = 40;
    TArray<FSlateVertex> Verts;
    TArray<SlateIndex> Indices;
    Verts.Reserve(6 * (Segments + 1));
    Indices.Reserve(24 * Segments);
    for (int32 Side : {-1, 1})
    {
        for (int32 I = 0; I <= Segments; ++I)
        {
            const float U = float(I) / Segments;
            const float Curve = FMath::Square(2.f * U - 1.f);
            const float Gap = 0.64f * Open - 0.17f * Curve * (1.f - Open);
            const float Y = Size.Y * (0.49f + Side * Gap);
            const float Feather = Size.Y * 0.085f;
            const SlateIndex Base = static_cast<SlateIndex>(Verts.Num());
            auto Vertex = [&](float Height, uint8 Alpha)
            {
                Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform,
                    FVector2f(U * Size.X, Height), FVector2f::ZeroVector, FColor(0, 0, 0, Alpha)));
            };
            Vertex(Side < 0 ? 0.f : Size.Y, 255);
            Vertex(FMath::Clamp(Y, 0.f, Size.Y), 255);
            Vertex(Y - Side * Feather, 0);
            if (I > 0)
            {
                for (int32 J = 0; J < 2; ++J)
                {
                    const int32 B = Base + J;
                    Indices.Add(SlateIndex(B - 3));
                    Indices.Add(SlateIndex(B));
                    Indices.Add(SlateIndex(B + 1));
                    Indices.Add(SlateIndex(B - 3));
                    Indices.Add(SlateIndex(B + 1));
                    Indices.Add(SlateIndex(B - 2));
                }
            }
        }
    }
    FSlateDrawElement::MakeCustomVerts(Elements, Layer, FSlateResourceHandle(), Verts, Indices, nullptr, 0, 0);
}

int32 SKDOverlay::OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
    FSlateWindowElementList& Elements, int32 LayerId, const FWidgetStyle&, bool) const
{
    const FVector2f Size = Geometry.GetLocalSize();
    const float W = Size.X;
    const float H = Size.Y;
    if (W < 1.f || H < 1.f || Phase == EKDPhase::Stand) return LayerId;

    const float S = FMath::Min(W / 1100.f, H / 1080.f);
    const FLinearColor Ink(0.002f, 0.005f, 0.009f);
    const FLinearColor Ice(0.30f, 0.82f, 1.f);
    const FLinearColor White = FLinearColor::White;
    const FSlateBrush* Solid = FCoreStyle::Get().GetBrush("WhiteBrush");
    auto Bounds = [&](float X, float Y, float Width, float Height)
    {
        return Geometry.ToPaintGeometry(FVector2f(Width, Height), FSlateLayoutTransform(FVector2f(X, Y)));
    };
    auto Box = [&](float X, float Y, float Width, float Height, FLinearColor Color)
    {
        FSlateDrawElement::MakeBox(Elements, ++LayerId, Bounds(X, Y, Width, Height), Solid, ESlateDrawEffect::None, Color);
    };
    auto Text = [&](const FString& Label, float X, float Y, float Points, FLinearColor Color,
                    bool Center = false, const TCHAR* Face = TEXT("Regular"), int32 Tracking = 0)
    {
        FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(FName(Face), Points * S);
        Font.LetterSpacing = Tracking;
        const FVector2f Extent = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(FStringView(Label), Font);
        const float Left = Center ? X - Extent.X * 0.5f : X;
        FSlateDrawElement::MakeText(Elements, ++LayerId, Bounds(Left, Y - Extent.Y * 0.5f, Extent.X, Extent.Y),
            Label, Font, ESlateDrawEffect::None, Color);
    };
    auto Art = [&](float CenterX, float Top, float Height, FLinearColor Tint)
    {
        if (!Artwork.GetResourceObject()) return;
        const float Width = Height * ArtAspect;
        FSlateDrawElement::MakeBox(Elements, ++LayerId, Bounds(CenterX - Width * 0.5f, Top, Width, Height),
            &Artwork, ESlateDrawEffect::NoPixelSnapping, Tint);
    };
    auto Shade = [&](float X, float Y, float Width, float Height, bool Across, bool Reverse)
    {
        const FLinearColor Clear = Ink.CopyWithNewOpacity(0);
        FSlateDrawElement::MakeGradient(Elements, ++LayerId, Bounds(X, Y, Width, Height),
            {FSlateGradientStop(FVector2f::ZeroVector, Reverse ? Clear : Ink),
             FSlateGradientStop(FVector2f(Width, Height), Reverse ? Ink : Clear)},
            Across ? Orient_Vertical : Orient_Horizontal);
    };

    const float Fade = FMath::SmoothStep(0.f, 1.f, Progress);
    if (Phase == EKDPhase::Title || Phase == EKDPhase::Blackout)
    {
        Box(0, 0, W, H, Ink);
        const float Breath = 0.5f - 0.5f * float(FMath::Cos(FSlateApplication::Get().GetCurrentTime() * 1.57));
        const float BaseHeight = FMath::Min(H * 0.919f, W / (ArtAspect * 0.575f));
        const float Bottom = (H * 0.919f + BaseHeight) * 0.5f;
        const float ArtHeight = BaseHeight * (1.f + Breath * 0.011f);
        Art(W * 0.5f, Bottom - ArtHeight, ArtHeight, White);
        const float Margin = (W - ArtHeight * ArtAspect) * 0.5f;
        const float BlurWidth = ArtHeight * ArtAspect * 0.14f;
        Shade(Margin, 0, BlurWidth, H, true, false);
        Shade(W - Margin - BlurWidth, 0, BlurWidth, H, true, true);
        Shade(0, Bottom - BaseHeight * 0.066f, W, BaseHeight * 0.066f, false, true);
        if (!Artwork.GetResourceObject()) Text(TEXT("ESCAPE FROM KD"), W * .5f, H * .5f, 76, White, true, TEXT("Black"));
        const float Y = Bottom + H * 0.033f;
        if (Phase == EKDPhase::Title)
        {
            const FLinearColor Pulse = Ice.CopyWithNewOpacity(0.54f + 0.42f * Breath);
            const float Offset = S * (bReady ? 300.f : 105.f);
            Box(W * .5f - Offset - 60.f * S, Y, 60.f * S, 2.f * S, Pulse);
            Box(W * .5f + Offset, Y, 60.f * S, 2.f * S, Pulse);
            Text(bReady ? TEXT("クリック または キー入力で開始") : TEXT("準備中"), W * .5f, Y, 22, White, true, TEXT("Regular"), 65);
        }
        else Box(0, 0, W, H, FLinearColor::Black.CopyWithNewOpacity(Fade));
    }
    else if (Phase == EKDPhase::Wake)
    {
        if (Fade <= 0.f) Box(0, 0, W, H, FLinearColor::Black);
        else if (Fade < 1.f) DrawEyelids(Geometry, Elements, ++LayerId, Fade);
    }
    else if (Phase == EKDPhase::Approach || Phase == EKDPhase::FirstFight)
    {
        const bool bLook = Phase == EKDPhase::Approach;
        const float Alpha = FMath::SmoothStep(0.f, 0.25f, PhaseTime) * (bLook ? 1.f - FMath::SmoothStep(0.75f, 1.f, Progress) : 1.f);
        Box(W * .5f - 240.f * S, H * .83f, 480.f * S, 62.f * S, Ink.CopyWithNewOpacity(0.78f * Alpha));
        Text(bLook ? TEXT("マウスで左右を見渡す") : TEXT("左クリックで敵を撃つ"), W * .5f, H * .83f + 30.f * S,
            21, White.CopyWithNewOpacity(Alpha), true);
    }
    else if (Phase == EKDPhase::Escape)
    {
        const float X = W * 0.035f;
        const float Y = H * 0.062f;
        Shade(0, 0, W, 168.f * S, false, false);
        Text(FString::Printf(TEXT("%dF"), Floor), X, Y, 24, Ice, false, TEXT("Bold"));
        Box(X + 62.f * S, Y - 13.f * S, 2.f * S, 26.f * S, Ice.CopyWithNewOpacity(0.65f));
        Text(Floor == 1 ? TEXT("正面玄関から脱出する") : TEXT("下り階段を目指す"), X + 85.f * S, Y, 18, White);
    }
    else if (Phase == EKDPhase::Whiteout)
    {
        Box(0, 0, W, H, White.CopyWithNewOpacity(Fade));
    }
    else if (Phase == EKDPhase::Result)
    {
        Box(0, 0, W, H, Ink);
        const float ArtHeight = FMath::Max(1.82f * H, W / ArtAspect);
        Art(W * .73f, -H * .05f, ArtHeight, FLinearColor(.42f, .48f, .53f));
        Box(0, 0, W * .28f, H, Ink);
        Shade(W * .28f, 0, W * .54f, H, true, false);

        const int32 Centis = FMath::FloorToInt(PlaySeconds * 100.f);
        const FString Time = FString::Printf(TEXT("%02d:%02d.%02d"), Centis / 6000, (Centis / 100) % 60, Centis % 100);
        const float Unit = FMath::Min(W / 1500.f, H / 1080.f);
        const float Left = W * .09f;
        const float Right = Left + 350.f * Unit;
        const float Ratio = Unit / S;
        Text(TEXT("MISSION COMPLETE"), Left, H * .245f, 18 * Ratio, Ice, false, TEXT("Bold"), 215);
        Text(TEXT("脱出成功"), Left, H * .35f, 71 * Ratio, White, false, TEXT("Bold"), 55);
        Box(Left, H * .458f, 592.f * Unit, FMath::Max(1.f, Unit), Ice.CopyWithNewOpacity(.52f));
        Text(TEXT("脱出タイム"), Left, H * .536f, 18 * Ratio, Ice);
        Text(TEXT("撃破数"), Right, H * .536f, 18 * Ratio, Ice);
        Text(Time, Left, H * .614f, 45 * Ratio, White, false, TEXT("Bold"));
        Text(FString::Printf(TEXT("%d / %d"), Kills, Total), Right, H * .614f, 45 * Ratio, White, false, TEXT("Bold"));
        if (bReady)
        {
            Box(Left, H * .798f - 14.f * Unit, 4.f * Unit, 28.f * Unit, Ice);
            Text(TEXT("クリック または キー入力でタイトルへ"), Left + 22.f * Unit, H * .798f, 20 * Ratio, White);
        }
        if (PhaseTime < .65f) Box(0, 0, W, H, White.CopyWithNewOpacity(1.f - FMath::SmoothStep(0.f, .65f, PhaseTime)));
    }
    return LayerId;
}
