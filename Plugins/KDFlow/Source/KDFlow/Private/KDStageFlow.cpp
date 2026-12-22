#include "KDStageFlow.h"
#include "Blueprint/UserWidget.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Components/ChildActorComponent.h"
#include "Components/DecalComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "ImageUtils.h"
#include "UObject/UnrealType.h"

bool UKDSeatView::ModifyCamera(float DeltaTime, FMinimalViewInfo& View)
{
    const float Rise = FMath::SmoothStep(0.f, .66f, Stand);
    const float Slide = FMath::SmoothStep(.18f, .72f, Stand);
    const float Draw = FMath::SmoothStep(.72f, 1.f, Stand);
    const FVector Seat(309, -113, 117);
    View.Location.X = FMath::Lerp(Seat.X, View.Location.X, Slide);
    View.Location.Y = FMath::Lerp(Seat.Y, View.Location.Y, Slide);
    View.Location.Z = FMath::Lerp(Seat.Z, View.Location.Z, Rise) + 19.f * (Slide - Draw);
    return false;
}

AKDStageFlow::AKDStageFlow()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Stage")));
}

void AKDStageFlow::Initialize(APlayerController* PC)
{
    Player = PC;
    You = PC->GetPawn();
    StartPose = You->GetActorTransform();
    StartView = PC->GetControlRotation();
    You->DisableInput(PC);
    PC->SetIgnoreMoveInput(true);
    if (const FObjectPropertyBase* Ref = FindFProperty<FObjectPropertyBase>(You->GetClass(), TEXT("ReticleWidget")))
        Reticle = Cast<UUserWidget>(Ref->GetObjectPropertyValue_InContainer(You.Get()));
    if (Reticle.IsValid()) Reticle->SetVisibility(ESlateVisibility::Collapsed);

    const FString Art = FPaths::ProjectPluginsDir() / TEXT("KDFlow/Resources/Title.png");
    TitleTexture = FImageUtils::ImportFileAsTexture2D(Art);
    AgreementTexture = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Main/Enemy/AdmissionRobot/Textures/T_AdmissionAgreement_BaseColor.T_AdmissionAgreement_BaseColor"));
    Overlay = SNew(SKDOverlay).TitleTexture(TitleTexture.Get()).AgreementTexture(AgreementTexture.Get());
    You->OnActorHit.AddDynamic(this, &AKDStageFlow::OnPlayerHit);
    GetWorld()->GetGameViewport()->AddViewportWidgetContent(Overlay.ToSharedRef(), 1000);
    Encounters.Initialize(GetWorld());
    Overlay->Total = Encounters.Total();
    Enter(EKDPhase::Title);
}

void AKDStageFlow::OnPlayerHit(AActor* SelfActor, AActor* OtherActor, FVector NormalImpulse, const FHitResult& Hit)
{
    if (Overlay && (Overlay->Phase == EKDPhase::FirstFight || Overlay->Phase == EKDPhase::Escape) &&
        Cast<ACharacter>(OtherActor))
        Encounters.RegisterContact(OtherActor);
}

void AKDStageFlow::SetRifleVisible(bool bVisible)
{
    You->SetActorHiddenInGame(!bVisible);
    TInlineComponentArray<UChildActorComponent*> ChildComponents(You.Get());
    for (UChildActorComponent* Child : ChildComponents)
        if (AActor* Rifle = Child->GetChildActor())
            Rifle->SetActorHiddenInGame(!bVisible);
    bEquipped = bVisible;
}

void AKDStageFlow::LockDoors()
{
    for (double Y : {-132.5, -887.5})
    {
        UBoxComponent* Door = NewObject<UBoxComponent>(this);
        Door->SetupAttachment(GetRootComponent());
        Door->SetRelativeLocation(FVector(0, Y, 112.5));
        Door->InitBoxExtent(FVector(5, 64, 112.5));
        Door->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Door->SetCollisionResponseToAllChannels(ECR_Ignore);
        Door->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
        Door->SetGenerateOverlapEvents(false);
        Door->SetCanEverAffectNavigation(false);
        Door->RegisterComponent();
    }
}

void AKDStageFlow::Enter(EKDPhase Phase)
{
    static const FName Names[] = {
        TEXT("Title"), TEXT("Blackout"), TEXT("Wake"), TEXT("Approach"), TEXT("Stand"),
        TEXT("FirstFight"), TEXT("Escape"), TEXT("Whiteout"), TEXT("Result"), TEXT("Caught"), TEXT("GameOver")
    };
    PhaseName = Names[static_cast<uint8>(Phase)];
    Overlay->Phase = Phase;
    Overlay->PhaseTime = 0;
    Overlay->Progress = 0;
    Overlay->bReady = false;
    switch (Phase)
    {
    case EKDPhase::Wake:
        SetRifleVisible(false);
        SeatView = Cast<UKDSeatView>(Player->PlayerCameraManager->AddNewCameraModifier(UKDSeatView::StaticClass()));
        Player->PlayerCameraManager->SetGameCameraCutThisFrame();
        break;
    case EKDPhase::Approach:
        Encounters.StartIntro();
        break;
    case EKDPhase::FirstFight:
        if (SeatView) Player->PlayerCameraManager->RemoveCameraModifier(SeatView);
        SeatView = nullptr;
        LockDoors();
        Player->SetIgnoreMoveInput(false);
        You->EnableInput(Player.Get());
        if (Reticle.IsValid()) Reticle->SetVisibility(ESlateVisibility::HitTestInvisible);
        break;
    case EKDPhase::Caught:
    case EKDPhase::Escape:
        for (UBoxComponent* Door : TInlineComponentArray<UBoxComponent*>(this))
            Door->DestroyComponent();
        if (Phase == EKDPhase::Caught) Finish();
        break;
    case EKDPhase::Whiteout:
        Finish();
        break;
    default:
        break;
    }
}

void AKDStageFlow::Finish()
{
    if (FBoolProperty* ADS = FindFProperty<FBoolProperty>(You->GetClass(), TEXT("IsADS")))
        ADS->SetPropertyValue_InContainer(You.Get(), false);
    if (UFunction* Stop = You->FindFunction(TEXT("StopFiring")))
        You->ProcessEvent(Stop, nullptr);
    You->DisableInput(Player.Get());
    Player->SetIgnoreMoveInput(true);
    if (ACharacter* Character = Cast<ACharacter>(You.Get()))
    {
        Character->StopJumping();
        Character->GetCharacterMovement()->StopMovementImmediately();
    }
    if (Reticle.IsValid()) Reticle->SetVisibility(ESlateVisibility::Collapsed);
}

void AKDStageFlow::ReturnToTitle()
{
    if (FArrayProperty* Marks = FindFProperty<FArrayProperty>(You->GetClass(), TEXT("TrackedBulletMarks")))
    {
        if (FObjectPropertyBase* Item = CastField<FObjectPropertyBase>(Marks->Inner))
        {
            FScriptArrayHelper List(Marks, Marks->ContainerPtrToValuePtr<void>(You.Get()));
            for (int32 Index = 0; Index < List.Num(); ++Index)
            {
                auto* Decal = Cast<UDecalComponent>(Item->GetObjectPropertyValue(List.GetRawPtr(Index)));
                if (IsValid(Decal)) Decal->DestroyComponent();
            }
            List.EmptyValues();
        }
    }
    Encounters.Reset();
    You->SetActorTransform(StartPose, false, nullptr, ETeleportType::TeleportPhysics);
    Player->SetControlRotation(StartView);
    Player->PlayerCameraManager->SetGameCameraCutThisFrame();
    LookYaw = 0.f;
    KillCount = 0;
    Overlay->Kills = 0;
    Overlay->PlaySeconds = 0.f;
    Overlay->Floor = 3;
    Enter(EKDPhase::Title);
}

void AKDStageFlow::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!Overlay)
    {
        APlayerController* PC = GetWorld()->GetFirstPlayerController();
        if (PC && PC->IsLocalController() && PC->PlayerCameraManager && PC->GetPawn() &&
            PC->GetPawn()->HasActorBegunPlay() && GetWorld()->GetGameViewport())
            Initialize(PC);
        return;
    }
    if (!Player.IsValid() || !You.IsValid()) return;

    const EKDPhase Phase = Overlay->Phase;
    const float Time = Overlay->PhaseTime += DeltaSeconds;
    if (Phase == EKDPhase::Title || Phase == EKDPhase::Result || Phase == EKDPhase::GameOver)
    {
        UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
        const float Delay = Phase == EKDPhase::GameOver ? 2.45f : (Phase == EKDPhase::Title ? .2f : .65f);
        Overlay->bReady = Time >= Delay && Viewport && !Viewport->IgnoreInput();
        if (Overlay->bReady && Player->WasInputKeyJustPressed(EKeys::AnyKey))
        {
            if (Phase == EKDPhase::Title)
                Enter(EKDPhase::Blackout);
            else
                ReturnToTitle();
        }
        return;
    }
    Encounters.UpdateFalls(DeltaSeconds);
    if (Phase >= EKDPhase::Approach && Phase <= EKDPhase::Escape)
    {
        const bool bCaught = Encounters.Tick(DeltaSeconds, You.Get(), Phase == EKDPhase::Escape);
        KillCount = Encounters.Defeated();
        Overlay->Kills = KillCount;
        if (bCaught)
        {
            Enter(EKDPhase::Caught);
            return;
        }
    }
    if (Phase == EKDPhase::Wake || Phase == EKDPhase::Approach)
    {
        float DX, DY;
        Player->GetInputMouseDelta(DX, DY);
        LookYaw = FMath::Clamp(LookYaw + DX, -55.f, 55.f);
        Player->SetControlRotation(FRotator(-5, -90 + LookYaw, 0));
    }

    switch (Phase)
    {
    case EKDPhase::Blackout:
        Overlay->Progress = FMath::Min(Time / .7f, 1.f);
        if (Time >= .8f) Enter(EKDPhase::Wake);
        break;
    case EKDPhase::Wake:
        if (Time < 1.35f)
            Overlay->Progress = FMath::Clamp((Time - .25f) / .45f, 0.f, 1.f);
        else
        {
            const float Blink = Time - (Time < 1.77f ? 1.35f : 1.77f);
            const float Open = Blink < .10f ? 1.f - Blink / .10f : (Blink - .15f) / .16f;
            Overlay->Progress = FMath::Clamp(Open, 0.f, 1.f);
        }
        if (Time >= 2.45f) Enter(EKDPhase::Approach);
        break;
    case EKDPhase::Approach:
        Overlay->Progress = FMath::Min(Time / 2.f, 1.f);
        if (Encounters.IntroRunning()) Enter(EKDPhase::Stand);
        break;
    case EKDPhase::Stand:
    {
        const float Alpha = FMath::Min(Time / .85f, 1.f);
        if (SeatView) SeatView->Stand = Alpha;
        const float Align = FMath::SmoothStep(0.f, .85f, Alpha);
        Player->SetControlRotation(FRotator(-5 + 2 * Align, -90 + LookYaw * (1 - Align), 0));
        if (!bEquipped && Alpha >= .72f) SetRifleVisible(true);
        if (Alpha >= 1.f) Enter(EKDPhase::FirstFight);
        break;
    }
    case EKDPhase::FirstFight:
        Overlay->PlaySeconds += DeltaSeconds;
        if (Encounters.IntroDefeated()) Enter(EKDPhase::Escape);
        break;
    case EKDPhase::Escape:
    {
        Overlay->PlaySeconds += DeltaSeconds;
        const FVector Position = You->GetActorLocation();
        Overlay->Floor = Position.Z > -60 ? 3 : Position.Z > -375 ? 2 : 1;
        if (Position.Z < -420 && Position.Z > -650 && Position.X >= 870 && FMath::Abs(Position.Y + 220) < 120)
            Enter(EKDPhase::Whiteout);
        break;
    }
    case EKDPhase::Caught:
        Overlay->Progress = FMath::Min(Time, 1.f);
        if (Time >= 1.f - UE_KINDA_SMALL_NUMBER) Enter(EKDPhase::GameOver);
        break;
    case EKDPhase::Whiteout:
        Overlay->Progress = FMath::Min(Time / 2.35f, 1.f);
        if (Time >= 2.55f) Enter(EKDPhase::Result);
        break;
    default:
        break;
    }
}

void AKDStageFlow::EndPlay(const EEndPlayReason::Type Reason)
{
    if (You.IsValid()) You->OnActorHit.RemoveDynamic(this, &AKDStageFlow::OnPlayerHit);
    if (Overlay)
    {
        if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
            Viewport->RemoveViewportWidgetContent(Overlay.ToSharedRef());
        Overlay.Reset();
    }
    Super::EndPlay(Reason);
}
