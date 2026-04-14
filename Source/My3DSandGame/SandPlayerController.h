#pragma once

#include "GameFramework/PlayerController.h"
#include "SandPlayerController.generated.h"

class ASandSimulationActor;

UCLASS()
class MY3DSANDGAME_API ASandPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	// World-unit distance in front of the camera where sand is spawned
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sand Spawning")
	float SpawnDistance = 300.f;

	// Spawn sphere radius in voxels
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sand Spawning")
	int32 SpawnRadius = 3;

	// Manually assign or leave null to auto-find on BeginPlay
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sand Spawning")
	TObjectPtr<ASandSimulationActor> SandActor;

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void Tick(float DeltaTime) override;

private:
	void OnLMBPressed();
	void OnLMBReleased();

	bool bSpawning = false;
};
