#include "SandSimulationActor.h"
#include "Algo/RandomShuffle.h"
#include "DrawDebugHelpers.h"


ASandSimulationActor::ASandSimulationActor()
{
	PrimaryActorTick.bCanEverTick = true;

	VoxelMeshComponent = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("VoxelMeshComponent"));
	RootComponent = VoxelMeshComponent;
}

void ASandSimulationActor::BeginPlay()
{
	Super::BeginPlay();
	InitializeGrid();
}

void ASandSimulationActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bShowBounds)
	{
		const FVector HalfExtent(GridSizeX * VoxelSize * 0.5f,
		                         GridSizeY * VoxelSize * 0.5f,
		                         GridSizeZ * VoxelSize * 0.5f);
		const FVector Center = GetActorLocation() + HalfExtent;
		DrawDebugBox(GetWorld(), Center, HalfExtent, GetActorQuat(), FColor::Cyan, false, -1.f, 0, 2.f);
	}

	StepAccumulator += DeltaTime;
	if (StepAccumulator < StepInterval)
		return;

	StepAccumulator -= StepInterval;
	SimulationStep();
	RebuildMeshInstances();
}

void ASandSimulationActor::InitializeGrid()
{
	const int32 TotalVoxels = GridSizeX * GridSizeY * GridSizeZ;
	VoxelGrid.SetNum(TotalVoxels);

	for (FSandVoxel& Voxel : VoxelGrid)
	{
		Voxel.bOccupied = false;
		Voxel.Color = FColor::Yellow;
	}
}

void ASandSimulationActor::SpawnSandSphere(FVector WorldCenter, int32 RadiusVoxels)
{
	const FVector LocalCenter = GetActorTransform().InverseTransformPosition(WorldCenter);
	const int32 CX = FMath::RoundToInt(LocalCenter.X / VoxelSize);
	const int32 CY = FMath::RoundToInt(LocalCenter.Y / VoxelSize);
	const int32 CZ = FMath::RoundToInt(LocalCenter.Z / VoxelSize);
	const int32 R2 = RadiusVoxels * RadiusVoxels;

	for (int32 DZ = -RadiusVoxels; DZ <= RadiusVoxels; DZ++)
	for (int32 DY = -RadiusVoxels; DY <= RadiusVoxels; DY++)
	for (int32 DX = -RadiusVoxels; DX <= RadiusVoxels; DX++)
	{
		if (DX*DX + DY*DY + DZ*DZ > R2)
			continue;
		const int32 GX = CX + DX;
		const int32 GY = CY + DY;
		const int32 GZ = CZ + DZ;
		if (!IsValidCoord(GX, GY, GZ))
			continue;
		VoxelGrid[GetIndex(GX, GY, GZ)].bOccupied = true;
	}
}

void ASandSimulationActor::ClearBottomLayer()
{
	for (int32 Y = 0; Y < GridSizeY; Y++)
	{
		for (int32 X = 0; X < GridSizeX; X++)
		{
			VoxelGrid[GetIndex(X, Y, 0)].bOccupied = false;
		}
	}
}

void ASandSimulationActor::SpawnTopLayers()
{
	const int32 NumSpawnLayers = FMath::Min(SpawnLayerCount, GridSizeZ);
	for (int32 Layer = 0; Layer < NumSpawnLayers; Layer++)
	{
		const int32 Z = GridSizeZ - 1 - Layer;
		for (int32 Y = 0; Y < GridSizeY; Y++)
		{
			for (int32 X = 0; X < GridSizeX; X++)
			{
				VoxelGrid[GetIndex(X, Y, Z)].bOccupied = FMath::RandBool();
			}
		}
	}
}

void ASandSimulationActor::RebuildMeshInstances()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(RebuildMeshInstances);
	
	VoxelMeshComponent->ClearInstances();
	for (int32 Z = 0; Z < GridSizeZ; Z++)
	for (int32 Y = 0; Y < GridSizeY; Y++)
	for (int32 X = 0; X < GridSizeX; X++)
	{
		if (!VoxelGrid[GetIndex(X, Y, Z)].bOccupied)
			continue;
		FTransform InstanceTransform;
		InstanceTransform.SetLocation(FVector(X * VoxelSize, Y * VoxelSize, Z * VoxelSize));
		InstanceTransform.SetScale3D(FVector(VoxelSize / 100.f));
		VoxelMeshComponent->AddInstance(InstanceTransform);
	}
}

void ASandSimulationActor::SimulationStep()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(SimulationStep);
	
	++StepCount;
	if (ClearInterval > 0 && StepCount % ClearInterval == 0)
		ClearBottomLayer();
	if (SpawnInterval > 0 && StepCount % SpawnInterval == 0)
		SpawnTopLayers();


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

	// Process bottom-up so falling sand doesn't get processed twice
	for (int32 Z = 0; Z < GridSizeZ; Z++)
	{
		for (int32 Y = 0; Y < GridSizeY; Y++)
		{
			for (int32 X = 0; X < GridSizeX; X++)
			{
				const int32 Idx = GetIndex(X, Y, Z);
				if (!VoxelGrid[Idx].bOccupied)
					continue;

				// Helper lambda: attempt to move this voxel to (NX, NY, NZ)
				auto TryMove = [&](int32 NX, int32 NY, int32 NZ) -> bool
				{
					if (!IsValidCoord(NX, NY, NZ))
						return false;
					const int32 NIdx = GetIndex(NX, NY, NZ);
					if (VoxelGrid[NIdx].bOccupied)
						return false;
					VoxelGrid[NIdx] = VoxelGrid[Idx];
					VoxelGrid[Idx].bOccupied = false;
					return true;
				};

				// 1. Directly below
				if (TryMove(X, Y, Z - 1))
					continue;

				// 2. Random diagonal lower
				Algo::RandomShuffle(DiagOffsets);
				bool bDidMove = false;
				for (const FIntVector& D : DiagOffsets)
				{
					if (TryMove(X + D.X, Y + D.Y, Z + D.Z))
					{
						bDidMove = true;
						break;
					}
				}
				if (bDidMove)
					continue;

				// 3. Random axis-aligned lower
				Algo::RandomShuffle(SideOffsets);
				for (const FIntVector& D : SideOffsets)
				{
					if (TryMove(X + D.X, Y + D.Y, Z + D.Z))
						break;
				}
			}
		}
	}
}
