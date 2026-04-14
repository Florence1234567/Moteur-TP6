#include "SandSimulationActor.h"
#include "Algo/RandomShuffle.h"
#include "DrawDebugHelpers.h"
#include "Algo/Unique.h"


ASandSimulationActor::ASandSimulationActor()
{
	PrimaryActorTick.bCanEverTick = true;

	VoxelMeshComponent = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("VoxelMeshComponent"));
	RootComponent = VoxelMeshComponent;

	VoxelMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VoxelMeshComponent->SetSimulatePhysics(false);
	VoxelMeshComponent->SetGenerateOverlapEvents(false);
}

void ASandSimulationActor::BeginPlay()
{
	Super::BeginPlay();
	InitializeGrid();
	SpawnTopLayers();      
	RebuildMeshInstances();
	DirtyIndices.Empty();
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
	UpdateDirtyInstances();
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
			int32 Idx = GetIndex(X, Y, 0);
			VoxelGrid[Idx].bOccupied = false;
			DirtyIndices.Add(Idx);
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
				int32 Idx = GetIndex(X, Y, Z);
				VoxelGrid[Idx].bOccupied = FMath::RandBool();
				DirtyIndices.Add(Idx);
			}
		}
	}
}

void ASandSimulationActor::UpdateDirtyInstances()
{
	if (DirtyIndices.Num() == 0)
		return;
	
	ActiveVoxelCount = 0;

	int32 Count = 0;
	bool bAnyUpdate = false;
	
	for(int32 Idx : DirtyIndices)
	{
		if (Count++ >= MaxUpdatesPerFrame)
			break;
		
		const int32 X = Idx % GridSizeX;
		const int32 Y = (Idx / GridSizeX) % GridSizeY;
		const int32 Z = Idx / (GridSizeX * GridSizeY);

		FTransform Transform;

		if (VoxelGrid[Idx].bOccupied)
		{
			ActiveVoxelCount++;
			Transform.SetLocation(FVector(X * VoxelSize, Y* VoxelSize, Z * VoxelSize));
			Transform.SetScale3D(FVector(VoxelSize / 100.f));
		}
		else
		{
			Transform.SetScale3D(FVector::ZeroVector);
		}

		VoxelMeshComponent->UpdateInstanceTransform(Idx, Transform, false, false, true);
	}

	if (bAnyUpdate)
		VoxelMeshComponent->MarkRenderStateDirty();

	if (DirtyIndices.Num() > MaxUpdatesPerFrame)
	{
		int32 Removed = 0;

		for (auto It = DirtyIndices.CreateIterator(); It && Removed < MaxUpdatesPerFrame; ++It)
		{
			It.RemoveCurrent();
			Removed++;
		}
	}
	else
		DirtyIndices.Reset();
}

void ASandSimulationActor::RebuildMeshInstances()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(RebuildMeshInstances)

	const int32 TotalVoxels = GridSizeX * GridSizeY * GridSizeZ;

	if (VoxelMeshComponent->GetInstanceCount() != TotalVoxels)
	{
		VoxelMeshComponent->ClearInstances();
		
		FTransform HiddenTransform;
		HiddenTransform.SetScale3D(FVector::ZeroVector);

		for (int32 i = 0; i < TotalVoxels; i++)
			VoxelMeshComponent->AddInstance(HiddenTransform);
	}

	ActiveVoxelCount = 0;
	TArray<FTransform> NewTransforms;
	NewTransforms.SetNum(TotalVoxels);

	for (int32 Z = 0; Z < GridSizeZ; Z++)
		for (int32 Y = 0; Y < GridSizeY; Y++)
			for (int32 X = 0; X < GridSizeX; X++)
			{
				const int32 Idx = GetIndex(X, Y, Z);
				FTransform& Transform = NewTransforms[Idx];

				if (VoxelGrid[Idx].bOccupied)
				{
					ActiveVoxelCount++;
					Transform.SetLocation(FVector(X * VoxelSize, Y* VoxelSize, Z * VoxelSize));
					Transform.SetScale3D(FVector(VoxelSize / 100.f));
				}
				else
				{
					Transform.SetScale3D(FVector::ZeroVector);
				}
			}

	VoxelMeshComponent->BatchUpdateInstancesTransforms(0, NewTransforms, false,true);
	
	/*VoxelMeshComponent->ClearInstances();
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
	}*/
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
					VoxelGrid[NIdx].bOccupied = true;
					VoxelGrid[Idx].bOccupied = false;
					
					DirtyIndices.Add(NIdx);
					DirtyIndices.Add(Idx);
					
					return true;
				};

				// 1. Directly below
				if (TryMove(X, Y, Z - 1))
					continue;

				// 2. Random diagonal lower
				bool bDidMove = false;
				
				int StartDiag = FMath::RandRange(0, 3);

				for (int i = 0; i < 4; i++)
				{
					const FIntVector& D = DiagOffsets[(StartDiag + i) % 4];

					if (TryMove( X + D.X,  Y + D.Y, Z + D.Z))
					{
						bDidMove = true;
						break;
					}
				}
				
				if (bDidMove)
					continue;

				// 3. Random axis-aligned lower
				int StartSide = FMath::RandRange(0, 3);

				for (int i = 0; i < 4; i++)
				{
					const FIntVector& S = SideOffsets[(StartSide + i) % 4];

					if (TryMove( X + S.X,  Y + S.Y, Z + S.Z))
						break;
				}
			}
		}
	}
}
