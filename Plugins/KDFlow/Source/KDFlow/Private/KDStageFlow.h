#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "GameFramework/Actor.h"
#include "KDEncounters.h"
#include "SKDOverlay.h"
#include "KDStageFlow.generated.h"

class UBoxComponent;
class UUserWidget;

UCLASS(Transient)
class UKDSeatView : public UCameraModifier
{
    GENERATED_BODY()

public:
    float Stand = 0.f;
    virtual bool ModifyCamera(float DeltaTime, FMinimalViewInfo& View) override;
};

UCLASS(Transient, NotPlaceable)
class AKDStageFlow final : public AActor
{
    GENERATED_BODY()

public:
    AKDStageFlow();
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    UPROPERTY(VisibleInstanceOnly, Category="KD")
    FName PhaseName;

    UPROPERTY(VisibleInstanceOnly, Category="KD")
    int32 KillCount = 0;

    UPROPERTY()
    TObjectPtr<UTexture2D> TitleTexture;

    UPROPERTY()
    TObjectPtr<UTexture2D> AgreementTexture;

    UPROPERTY()
    TObjectPtr<UKDSeatView> SeatView;

    TWeakObjectPtr<APlayerController> Player;
    TWeakObjectPtr<APawn> You;
    TWeakObjectPtr<UUserWidget> Reticle;
    TSharedPtr<SKDOverlay> Overlay;
    FKDEncounters Encounters;
    FTransform StartPose;
    FRotator StartView;
    float LookYaw = 0.f;
    bool bEquipped = false;

    UFUNCTION()
    void OnPlayerHit(AActor* SelfActor, AActor* OtherActor, FVector NormalImpulse, const FHitResult& Hit);

    void Initialize(APlayerController* PC);
    void Enter(EKDPhase Phase);
    void SetRifleVisible(bool bVisible);
    void LockDoors();
    void Finish();
    void ReturnToTitle();
};
