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
    if (UTexture2D* Paper = InArgs._AgreementTexture)
    {
        Agreement.SetResourceObject(Paper);
        Agreement.DrawAs = ESlateBrushDrawType::Image;
        Agreement.ImageType = ESlateBrushImageType::FullColor;
        Agreement.SetImageSize(FVector2f(Paper->GetSizeX(), Paper->GetSizeY()));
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
    else if (Phase == EKDPhase::Caught)
    {
        Box(0, 0, W, H, FLinearColor::Black.CopyWithNewOpacity(Fade));
    }
    else if (Phase == EKDPhase::GameOver)
    {
        const float U = FMath::Min(W / 1500.f, H / 1080.f);
        const float Ratio = U / S;
        const float Center = W * .5f;
        const float Top = H * .5f - 540.f * U;
        const FLinearColor Gold(1.f, .66f, .20f);
        const FLinearColor Navy(.018f, .062f, .085f);
        Box(0, 0, W, H, Navy);
        Shade(0, 0, Center, H, true, false);
        Shade(Center, 0, Center, H, true, true);

        FRandomStream Confetti(73);
        for (int32 I = 0; I < 72; ++I)
        {
            const float X = W * Confetti.FRand();
            const float Y = FMath::Fmod(H * Confetti.FRand() + PhaseTime * U * (32 + I % 7 * 11), H);
            const float Angle = I + PhaseTime * .8f;
            const float Piece = U * (4 + I % 5);
            const FLinearColor Color = I % 3 ? Gold : Ice;
            FSlateDrawElement::MakeRotatedBox(Elements, ++LayerId, Bounds(X, Y, Piece, Piece * 2.5f), Solid,
                ESlateDrawEffect::None, Angle, TOptional<FVector2f>(), FSlateDrawElement::RelativeToElement,
                Color.CopyWithNewOpacity(.24f + .42f * FMath::Abs(FMath::Sin(Angle))));
        }

        Text(TEXT("GAME OVER"), Center, Top + 48 * U, 19 * Ratio, Ice, true, TEXT("Bold"), 280);
        for (int32 Side : {-1, 1})
            Box(Center + (Side * 183 - 52) * U, Top + 48 * U, 104 * U, 2 * U, Ice);
        const float Heading = Top + 148 * U;
        Text(TEXT("入学おめでとう！"), Center, Heading + 5 * U, 96 * Ratio, FLinearColor(.42f, .13f, .015f), true, TEXT("Black"), 40);
        Text(TEXT("入学おめでとう！"), Center, Heading, 96 * Ratio, FLinearColor(1.f, .83f, .43f), true, TEXT("Black"), 40);

        const float P = U * .55f;
        const float X = Center - 800 * P;
        const float Y = Top + 252 * U;
        Box(X - 16 * U, Y - 16 * U, 1600 * P + 32 * U, 2260 * P, Ink);
        Box(X - 4 * U, Y - 4 * U, 1600 * P + 8 * U, 2260 * P, Gold);
        FSlateDrawElement::MakeBox(Elements, ++LayerId, Bounds(X, Y, 1600 * P, 2260 * P), &Agreement,
            ESlateDrawEffect::NoPixelSnapping, White);

        // Use the original 1600 x 2260 form coordinates for the pen strokes.
        auto Stroke = [&](float Start, float Duration, TArray<FVector2f> Points)
        {
            if (PhaseTime <= Start) return;
            const float End = FMath::Min((PhaseTime - Start) / Duration, 1.f) * (Points.Num() - 1);
            const int32 Last = FMath::CeilToInt(End);
            Points.SetNum(Last + 1);
            Points[Last] = FMath::Lerp(Points[Last - 1], Points[Last], End - (Last - 1));
            for (FVector2f& V : Points) V = FVector2f(X, Y) + V * P;
            FSlateDrawElement::MakeLines(Elements, ++LayerId, Geometry.ToPaintGeometry(), MoveTemp(Points),
                ESlateDrawEffect::None, FLinearColor(.009f, .048f, .28f), true, 11 * P);
        };
        Stroke(.9f, .40f, {{449,616},{466,573},{501,533},{532,521},{543,534},{538,566},{524,620},
            {530,646},{556,648},{593,626},{644,575},{692,504},{664,574},{623,661},{581,720},
            {539,751},{505,753},{496,731},{521,706},{592,676},{714,631}});
        Stroke(1.30f, .38f, {{766,591},{738,584},{707,600},{684,638},{686,666},{704,673},{738,656},
            {763,618},{758,594},{744,599},{759,621},{797,615},{846,578},{811,649},{824,670},
            {852,657},{917,573},{887,639},{893,654},{933,642},{999,602},{1072,589}});
        Stroke(1.68f, .16f, {{465,714},{562,693},{777,663},{1010,644},{1240,640},{1041,674}});
        Stroke(1.93f, .14f, {{748,1140},{782,1184},{848,1088}});
        Stroke(2.15f, .14f, {{1133,1140},{1167,1184},{1233,1088}});

        const float Left = X * .5f;
        const int32 Centis = FMath::FloorToInt(PlaySeconds * 100.f);
        Text(TEXT("生存タイム"), Left, Top + 520 * U, 21 * Ratio, Ice, true);
        Text(TEXT("撃破数"), W - Left, Top + 520 * U, 21 * Ratio, Ice, true);
        Text(FString::Printf(TEXT("%02d:%02d.%02d"), Centis / 6000, (Centis / 100) % 60, Centis % 100),
            Left, Top + 584 * U, 35 * Ratio, White, true, TEXT("Bold"));
        Text(FString::Printf(TEXT("%d / %d"), Kills, Total), W - Left, Top + 584 * U, 35 * Ratio, White, true, TEXT("Bold"));
        Shade(0, Top + 930 * U, W, 72 * U, false, true);
        Box(0, Top + 1002 * U, W, H - Top - 1002 * U, Ink);
        if (bReady)
            Text(TEXT("クリック または キー入力でタイトルへ"), Center, Top + 1030 * U, 22 * Ratio, White, true);
        if (PhaseTime < 1.f)
            Box(0, 0, W, H, FLinearColor::Black.CopyWithNewOpacity(1.f - FMath::SmoothStep(0.f, 1.f, PhaseTime)));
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
