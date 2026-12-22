#pragma once

#include "CoreMinimal.h"

class ACharacter;
class APawn;
class UWorld;

class FKDEncounters
{
public:
    void Initialize(UWorld* World);
    void StartIntro();
    void Reset();
    void Tick(float DeltaSeconds, APawn* Player, bool bFreePlay);
    bool IntroDefeated() const { return !Robots.IsEmpty() && Robots[0].bDown; }
    int32 Defeated() const { return DownCount; }
    int32 Total() const;

private:
    struct FRobot
    {
        TWeakObjectPtr<ACharacter> Actor;
        FName Motion;
        bool bDown = false;

        void Play(FName Name);
    };

    TArray<FRobot> Robots;
    int32 DownCount = 0;
    bool bReachedAisle = false;
};
