#pragma once

#include "GameFramework/Actor.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "SandSimulationActor.generated.h"

struct FSandVoxel
{
	bool bOccupied;
	FColor Color;
};

UCLASS()
class MY3DSANDGAME_API ASandSimulationActor : public AActor
{
	GENERATED_BODY()

public:
	ASandSimulationActor();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sand Simulation")
	int32 GridSizeX = 10;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sand Simulation")
	int32 GridSizeY = 10;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sand Simulation")
	int32 GridSizeZ = 10;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sand Simulation")
	float VoxelSize = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sand Simulation")
	int32 ClearInterval = 30;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sand Simulation")
	int32 SpawnInterval = 30;

	// Time in seconds between simulation steps
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sand Simulation", meta = (ClampMin = "0.0"))
	float StepInterval = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sand Simulation", meta = (ClampMin = "1"))
	int32 SpawnLayerCount = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sand Simulation")
	bool bShowBounds = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sand Simulation")
	TObjectPtr<UInstancedStaticMeshComponent> VoxelMeshComponent;

	TArray<FSandVoxel> VoxelGrid;

	// Fills a sphere of voxels centered on WorldCenter with radius in voxels
	void SpawnSandSphere(FVector WorldCenter, int32 RadiusVoxels);

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

private:
	void InitializeGrid();
	void SimulationStep();
	void RebuildMeshInstances();
	void ClearBottomLayer();
	void SpawnTopLayers();
	void UpdateDirtyInstances();
	
	int32 StepCount = 0;
	int32 ClearStepCount = 0;
	int32 SpawnStepCount = 0;
	float StepAccumulator = 0.f;

	FORCEINLINE int32 GetIndex(int32 X, int32 Y, int32 Z) const
	{
		return X + Y * GridSizeX + Z * GridSizeX * GridSizeY;
	}

	FORCEINLINE bool IsValidCoord(int32 X, int32 Y, int32 Z) const
	{
		return X >= 0 && X < GridSizeX
			&& Y >= 0 && Y < GridSizeY
			&& Z >= 0 && Z < GridSizeZ;
	}

	const int32 MaxUpdatesPerFrame = 2000;

	int32 ActiveVoxelCount = 0;

	TSet<int32> DirtyIndices;

	// Diagonal-down offsets: all 4 corners one level below
	FIntVector DiagOffsets[4] = {
		FIntVector( 1,  1, -1),
		FIntVector( 1, -1, -1),
		FIntVector(-1,  1, -1),
		FIntVector(-1, -1, -1)
	};

	// Axis-aligned same-level offsets
	FIntVector SideOffsets[4] = {
		FIntVector( 1,  0, -1),
		FIntVector(-1,  0, -1),
		FIntVector( 0,  1, -1),
		FIntVector( 0, -1, -1)
	};
};
