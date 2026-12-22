#pragma once

#include "CoreMinimal.h"
#include "NiagaraSystem.h"

class AActor;
class ACharacter;
class APawn;
class UWorld;

class FKDEncounters
{
public:
    void Initialize(UWorld* World);
    void StartIntro();
    void Reset();
    void RegisterContact(AActor* OtherActor);
    void UpdateFalls(float DeltaSeconds);
    bool Tick(float DeltaSeconds, APawn* Player, bool bFreePlay);
    bool IntroRunning() const { return !Robots.IsEmpty() && Robots[0].Motion == TEXT("PlayRun"); }
    bool IntroDefeated() const { return !Robots.IsEmpty() && Robots[0].bDown; }
    int32 Defeated() const { return DownCount; }
    int32 Total() const;

private:
    struct FRobot
    {
        TWeakObjectPtr<ACharacter> Actor;
        FName Motion;
        bool bDown = false;
        bool bTouchedPlayer = false;
        FVector FallStart;
        FVector FallOffset;
        FRotator FallRotation;
        float FallTime = 0;

        void Play(FName Name);
        void StartFall(APawn* Player);
        void UpdateFall(float DeltaSeconds, UNiagaraSystem* Explosion);
    };

    TArray<FRobot> Robots;
    TStrongObjectPtr<UNiagaraSystem> ExplosionFX;
    int32 DownCount = 0;
    bool bReachedAisle = false;
};
