#include "SandPlayerController.h"
#include "SandSimulationActor.h"
#include "Kismet/GameplayStatics.h"

void ASandPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!SandActor)
	{
		AActor* Found = UGameplayStatics::GetActorOfClass(GetWorld(), ASandSimulationActor::StaticClass());
		SandActor = Cast<ASandSimulationActor>(Found);
	}
}

void ASandPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed,  this, &ASandPlayerController::OnLMBPressed);
	InputComponent->BindKey(EKeys::LeftMouseButton, IE_Released, this, &ASandPlayerController::OnLMBReleased);
}

void ASandPlayerController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bSpawning || !SandActor)
		return;

	FVector CamLocation;
	FRotator CamRotation;
	GetPlayerViewPoint(CamLocation, CamRotation);

	const FVector SpawnCenter = CamLocation + CamRotation.Vector() * SpawnDistance;
	SandActor->SpawnSandSphere(SpawnCenter, SpawnRadius);
}

void ASandPlayerController::OnLMBPressed()
{
	bSpawning = true;
}

void ASandPlayerController::OnLMBReleased()
{
	bSpawning = false;
}
