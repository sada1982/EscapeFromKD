#include "KDStageFlow.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Modules/ModuleManager.h"

class FKDFlowModule final : public IModuleInterface
{
    FDelegateHandle WorldHandle;

    static void OnActorsReady(const FActorsInitializedParams& Params)
    {
        UWorld* World = Params.World;
        if (!World || !World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer)
            return;

        if (UGameplayStatics::GetCurrentLevelName(World, true) == TEXT("KDStage"))
            World->SpawnActor<AKDStageFlow>();
    }

    virtual void StartupModule() override
    {
        if (!IsRunningCommandlet() && !FParse::Param(FCommandLine::Get(), TEXT("KDExhibitRoute")))
            WorldHandle = FWorldDelegates::OnWorldInitializedActors.AddStatic(&OnActorsReady);
    }

    virtual void ShutdownModule() override
    {
        FWorldDelegates::OnWorldInitializedActors.Remove(WorldHandle);
    }
};

IMPLEMENT_MODULE(FKDFlowModule, KDFlow)
