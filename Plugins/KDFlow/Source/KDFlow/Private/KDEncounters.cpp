#include "KDEncounters.h"
#include "Engine/LatentActionManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/UnrealType.h"

namespace
{
    struct FKDSpawn
    {
        FVector Position;
        double Yaw;
        double SpawnBelowZ;
    };

    // Capsule centres along the KDStage route. Prepare the next floor on the stairs.
    const FKDSpawn KDSpawns[] = {
        {{  -92, -890,   98.15},   0,  300},
        {{ -117, -420,   98.15}, -90,  300},
        {{-1390,  180,   98.15},   0,  300},
        {{-1290,  460, -216.85}, 180,   10},
        {{-1190,  200, -216.85}, 180,   10},
        {{ -715, -450, -531.85}, 180, -300},
        {{  615, -300, -531.85}, 180, -300}
    };

    ACharacter* SpawnRobot(UWorld* World, UClass* Class, const FKDSpawn& Spawn)
    {
        FActorSpawnParameters Params;
        Params.ObjectFlags |= RF_Transient;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
        return World->SpawnActor<ACharacter>(Class, Spawn.Position, FRotator(0, Spawn.Yaw, 0), Params);
    }
}

int32 FKDEncounters::Total() const
{
    return UE_ARRAY_COUNT(KDSpawns);
}

void FKDEncounters::FRobot::Play(FName Name)
{
    if (Motion != Name)
    {
        Motion = Name;
        Actor->ProcessEvent(Actor->FindFunctionChecked(Name), nullptr);
    }
}

void FKDEncounters::Initialize(UWorld* World)
{
    UClass* Class = LoadClass<ACharacter>(nullptr, TEXT("/Game/Main/Enemy/BP_AdmissionRobot.BP_AdmissionRobot_C"));
    if (!Class) return;

    TActorIterator<ACharacter> It(World, Class);
    ACharacter* Intro = It ? *It : SpawnRobot(World, Class, KDSpawns[0]);
    if (!Intro) return;

    Robots.Reset(Total());
    DownCount = 0;
    bReachedAisle = false;
    Robots.AddDefaulted_GetRef().Actor = Intro;
    if (FBoolProperty* Preview = FindFProperty<FBoolProperty>(Class, TEXT("PreviewEnabled")))
        Preview->SetPropertyValue_InContainer(Intro, false);
    World->GetLatentActionManager().RemoveActionsForObject(Intro);
    Intro->GetCharacterMovement()->DisableMovement();
    Intro->SetActorEnableCollision(false);
    Intro->SetActorHiddenInGame(true);
}

void FKDEncounters::StartIntro()
{
    if (Robots.IsEmpty() || !Robots[0].Actor.IsValid()) return;
    ACharacter* Intro = Robots[0].Actor.Get();
    Intro->SetActorLocationAndRotation(KDSpawns[0].Position, FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
    Intro->SetActorEnableCollision(true);
    Intro->SetActorHiddenInGame(false);
    Robots[0].Play(TEXT("PlayWalk"));
}

void FKDEncounters::Reset()
{
    for (int32 Index = 1; Index < Robots.Num(); ++Index)
        if (ACharacter* Robot = Robots[Index].Actor.Get())
            Robot->Destroy();
    if (Robots.IsEmpty()) return;
    Robots.SetNum(1);
    DownCount = 0;
    bReachedAisle = false;
    FRobot& First = Robots[0];
    First.bDown = false;
    First.bTouchedPlayer = false;
    if (ACharacter* Intro = First.Actor.Get())
    {
        Intro->SetActorHiddenInGame(true);
        Intro->SetActorEnableCollision(false);
        Intro->GetCharacterMovement()->DisableMovement();
        First.Play(TEXT("PlayIdle"));
    }
}

void FKDEncounters::RegisterContact(AActor* OtherActor)
{
    for (FRobot& Robot : Robots)
        if (!Robot.bDown && Robot.Actor.Get() == OtherActor)
            Robot.bTouchedPlayer = true;
}

bool FKDEncounters::Tick(float DeltaSeconds, APawn* Player, bool bFreePlay)
{
    if (!Player || Robots.IsEmpty() || !Robots[0].Actor.IsValid()) return false;
    const FVector Pawn = Player->GetActorLocation();
    UClass* Class = Robots[0].Actor->GetClass();
    if (bFreePlay && IntroDefeated())
    {
        while (Robots.Num() < Total() && Pawn.Z < KDSpawns[Robots.Num()].SpawnBelowZ)
        {
            ACharacter* Enemy = SpawnRobot(Player->GetWorld(), Class, KDSpawns[Robots.Num()]);
            if (!Enemy) break;
            Robots.AddDefaulted_GetRef().Actor = Enemy;
        }
    }

    FBoolProperty* Hit = FindFProperty<FBoolProperty>(Class, TEXT("IsHitReacting"));
    if (!Hit) return false;
    bool bCaught = false;
    for (int32 Index = 0; Index < Robots.Num(); ++Index)
    {
        FRobot& Robot = Robots[Index];
        ACharacter* Enemy = Robot.Actor.Get();
        if (Robot.bDown || !Enemy) continue;

        // You.TraceShot has already resolved the hit and triggered the robot's sparks.
        if (Hit->GetPropertyValue_InContainer(Enemy))
        {
            Hit->SetPropertyValue_InContainer(Enemy, false);
            Robot.Play(TEXT("PlayFall"));
            Enemy->SetActorEnableCollision(false);
            Robot.bDown = true;
            ++DownCount;
            continue;
        }

        if (Robot.bTouchedPlayer)
        {
            Robot.Play(TEXT("PlayIdle"));
            bCaught = true;
            continue;
        }

        const FVector Here = Enemy->GetActorLocation();
        if (Index != 0 && (FMath::Abs(Pawn.Z - KDSpawns[Index].Position.Z) > 75 ||
            (KDSpawns[Index].Position.Z > 0 && Pawn.X > 0)))
        {
            Robot.Play(TEXT("PlayIdle"));
            continue;
        }

        FVector Goal = Pawn;
        if (Index == 0)
        {
            bReachedAisle |= Here.X >= 397;
            if (!bReachedAisle) Goal = FVector(402, -890, Here.Z);
            else if (Pawn.Y > -135 && Here.Y < -135) Goal = FVector(402, -92, Here.Z);
        }
        else if (KDSpawns[Index].Position.Z > 0)
        {
            // Turn around the atrium parapet instead of running into its inside corner.
            if ((Here.X < -160 && Pawn.Y < 0) || (Here.Y < 60 && Pawn.X < -218))
                Goal = FVector(-117, 109, Here.Z);
        }

        const FVector Direction = (Goal - Here).GetSafeNormal2D();
        if (!Direction.IsNearlyZero())
            Enemy->SetActorRotation(FMath::RInterpConstantTo(Enemy->GetActorRotation(), Direction.Rotation(), DeltaSeconds, 360));

        Robot.Play(Index == 0 && !bReachedAisle ? TEXT("PlayWalk") : TEXT("PlayRun"));
        Enemy->AddMovementInput(Direction, 1, true);
    }
    return bCaught;
}
