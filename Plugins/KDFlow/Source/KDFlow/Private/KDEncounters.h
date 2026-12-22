#pragma once

#include "CoreMinimal.h"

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

        void Play(FName Name);
    };

    TArray<FRobot> Robots;
    int32 DownCount = 0;
    bool bReachedAisle = false;
};
