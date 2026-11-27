#include "Gameplay/PowerUpPad.h"
#include "Character/JumperCharacter.h"
#include "FX/JumperVFXActor.h"
#include "Gameplay/ArenaGameState.h"

#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

APowerUpPad::APowerUpPad()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetCanBeDamaged(false);

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	TriggerSphere = CreateDefaultSubobject<USphereComponent>(TEXT("TriggerSphere"));
	TriggerSphere->SetupAttachment(Root);
	TriggerSphere->InitSphereRadius(85.f);
	TriggerSphere->SetRelativeLocation(FVector(0.f, 0.f, 65.f));
	TriggerSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	TriggerSphere->SetCollisionObjectType(ECC_WorldDynamic);
	TriggerSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	TriggerSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	TriggerSphere->SetGenerateOverlapEvents(true);

	BaseRingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BaseRingMesh"));
	BaseRingMesh->SetupAttachment(Root);
	BaseRingMesh->SetRelativeLocation(FVector(0.f, 0.f, 4.f));
	BaseRingMesh->SetRelativeScale3D(FVector(1.5f, 1.5f, 1.f));
	BaseRingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BaseRingMesh->SetCastShadow(false);

	IconMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("IconMesh"));
	IconMesh->SetupAttachment(Root);
	IconMesh->SetRelativeLocation(FVector(0.f, 0.f, BaseIconZ));
	IconMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	IconMesh->SetCastShadow(false);

	AccentRingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AccentRingMesh"));
	AccentRingMesh->SetupAttachment(IconMesh);
	AccentRingMesh->SetRelativeRotation(FRotator(70.f, 0.f, 0.f));
	AccentRingMesh->SetRelativeScale3D(FVector(1.45f, 1.45f, 1.f));
	AccentRingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AccentRingMesh->SetCastShadow(false);
}

FLinearColor APowerUpPad::GetColorForPowerUp(EJumpPowerUpType Type)
{
	switch (Type)
	{
	case EJumpPowerUpType::TurboOrb:      return FLinearColor(0.05f, 0.88f, 1.00f, 1.f); // Cyan
	case EJumpPowerUpType::Shield:        return FLinearColor(0.28f, 0.50f, 1.00f, 1.f); // Electric Blue
	case EJumpPowerUpType::ShockwaveSlam: return FLinearColor(1.00f, 0.42f, 0.04f, 1.f); // Fiery Orange
	case EJumpPowerUpType::SuperSpring:   return FLinearColor(0.18f, 1.00f, 0.30f, 1.f); // Neon Green
	default:                              return FLinearColor::White;
	}
}

FString APowerUpPad::GetDisplayNameForPowerUp(EJumpPowerUpType Type)
{
	switch (Type)
	{
	case EJumpPowerUpType::TurboOrb:      return TEXT("TURBO 100%");
	case EJumpPowerUpType::Shield:        return TEXT("TARCZA");
	case EJumpPowerUpType::ShockwaveSlam: return TEXT("SHOCKWAVE");
	case EJumpPowerUpType::SuperSpring:   return TEXT("SUPER SPREZYNA");
	default:                              return TEXT("POWER-UP");
	}
}

void APowerUpPad::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APowerUpPad, bIsAvailable);
}

void APowerUpPad::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ConfigureVisualsForType();
	UpdateAvailabilityVisuals();
}

void APowerUpPad::BeginPlay()
{
	Super::BeginPlay();

	BobTime = FMath::FRandRange(0.f, 6.28f);
	PickupSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/SFX_Pickup.SFX_Pickup"));

	ConfigureVisualsForType();
	UpdateAvailabilityVisuals();

	if (HasAuthority() && TriggerSphere)
	{
		TriggerSphere->OnComponentBeginOverlap.AddUniqueDynamic(this, &APowerUpPad::OnTriggerOverlap);
	}
}

void APowerUpPad::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RespawnTimerHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void APowerUpPad::ConfigureVisualsForType()
{
	const FLinearColor Color = GetColorForPowerUp(PowerUpType);

	if (BaseRingMesh)
	{
		if (UStaticMesh* Plane = AJumperVFXActor::GetPlaneMesh())
		{
			BaseRingMesh->SetStaticMesh(Plane);
		}
		if (UMaterialInterface* RingMat = AJumperVFXActor::GetRingMaterial())
		{
			BaseRingMID = BaseRingMesh->CreateAndSetMaterialInstanceDynamicFromMaterial(0, RingMat);
			if (BaseRingMID)
			{
				BaseRingMID->SetVectorParameterValue(TEXT("Color"), Color);
				BaseRingMID->SetScalarParameterValue(TEXT("InnerRadius"), 0.34f);
				BaseRingMID->SetScalarParameterValue(TEXT("OuterRadius"), 0.49f);
			}
		}
	}

	if (IconMesh)
	{
		UStaticMesh* ChosenMesh = AJumperVFXActor::GetSphereMesh();
		FVector ChosenScale(0.55f);
		switch (PowerUpType)
		{
		case EJumpPowerUpType::TurboOrb:
			ChosenMesh = AJumperVFXActor::GetSphereMesh();
			ChosenScale = FVector(0.52f);
			break;
		case EJumpPowerUpType::Shield:
			ChosenMesh = AJumperVFXActor::GetSphereMesh();
			ChosenScale = FVector(0.62f);
			break;
		case EJumpPowerUpType::ShockwaveSlam:
			ChosenMesh = AJumperVFXActor::GetConeMesh();
			ChosenScale = FVector(0.58f, 0.58f, 0.68f);
			break;
		case EJumpPowerUpType::SuperSpring:
			ChosenMesh = AJumperVFXActor::GetCylinderMesh();
			ChosenScale = FVector(0.38f, 0.38f, 0.72f);
			break;
		}
		if (ChosenMesh)
		{
			IconMesh->SetStaticMesh(ChosenMesh);
		}
		IconMesh->SetRelativeScale3D(ChosenScale);

		UMaterialInterface* IconMat = (PowerUpType == EJumpPowerUpType::Shield)
			? AJumperVFXActor::GetShieldMaterial()
			: AJumperVFXActor::GetGlowMaterial();
		if (IconMat)
		{
			IconMID = IconMesh->CreateAndSetMaterialInstanceDynamicFromMaterial(0, IconMat);
			if (IconMID)
			{
				IconMID->SetVectorParameterValue(TEXT("Color"), Color);
				IconMID->SetScalarParameterValue(TEXT("EmissiveStrength"), 5.5f);
				IconMID->SetScalarParameterValue(TEXT("Opacity"), 0.92f);
			}
		}
	}

	if (AccentRingMesh)
	{
		if (UStaticMesh* Plane = AJumperVFXActor::GetPlaneMesh())
		{
			AccentRingMesh->SetStaticMesh(Plane);
		}
		if (UMaterialInterface* RingMat = AJumperVFXActor::GetRingMaterial())
		{
			AccentRingMID = AccentRingMesh->CreateAndSetMaterialInstanceDynamicFromMaterial(0, RingMat);
			if (AccentRingMID)
			{
				AccentRingMID->SetVectorParameterValue(TEXT("Color"), Color);
				AccentRingMID->SetScalarParameterValue(TEXT("EmissiveStrength"), 7.f);
				AccentRingMID->SetScalarParameterValue(TEXT("Opacity"), 0.85f);
				AccentRingMID->SetScalarParameterValue(TEXT("InnerRadius"), 0.39f);
				AccentRingMID->SetScalarParameterValue(TEXT("OuterRadius"), 0.49f);
			}
		}
	}
}

void APowerUpPad::UpdateAvailabilityVisuals()
{
	if (IconMesh)
	{
		IconMesh->SetVisibility(bIsAvailable, true);
	}
	if (BaseRingMID)
	{
		BaseRingMID->SetScalarParameterValue(TEXT("EmissiveStrength"), bIsAvailable ? 6.5f : 0.8f);
		BaseRingMID->SetScalarParameterValue(TEXT("Opacity"), bIsAvailable ? 0.9f : 0.25f);
	}
}

void APowerUpPad::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	BobTime += DeltaSeconds;
	if (bIsAvailable && IconMesh)
	{
		const float Z = BaseIconZ + FMath::Sin(BobTime * 2.8f) * 14.f;
		IconMesh->SetRelativeLocation(FVector(0.f, 0.f, Z));
		IconMesh->AddLocalRotation(FRotator(0.f, 95.f * DeltaSeconds, 0.f));
		if (AccentRingMesh)
		{
			AccentRingMesh->AddLocalRotation(FRotator(0.f, -150.f * DeltaSeconds, 0.f));
		}
	}
}

void APowerUpPad::OnTriggerOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!HasAuthority() || !bIsAvailable)
	{
		return;
	}

	AJumperCharacter* Jumper = Cast<AJumperCharacter>(OtherActor);
	if (!Jumper || Jumper->IsStompDead() || Jumper->IsArenaFrozen())
	{
		return;
	}

	// Only allow pickups during live play or warmup (not frozen PreRound/PostRound).
	if (const AArenaGameState* GS = GetWorld() ? GetWorld()->GetGameState<AArenaGameState>() : nullptr)
	{
		const EArenaRoundPhase Phase = GS->GetRoundPhase();
		if (Phase == EArenaRoundPhase::PreRound || Phase == EArenaRoundPhase::PostRound || Phase == EArenaRoundPhase::MatchOver)
		{
			return;
		}
	}

	if (!Jumper->GrantPowerUp(PowerUpType))
	{
		return;
	}

	bIsAvailable = false;
	UpdateAvailabilityVisuals();
	ForceNetUpdate();

	MulticastPickedUpFX(GetActorLocation() + FVector(0.f, 0.f, BaseIconZ));

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(RespawnTimerHandle, this, &APowerUpPad::HandleRespawnTimer, FMath::Max(1.f, RespawnSeconds), false);
	}
}

void APowerUpPad::HandleRespawnTimer()
{
	if (!HasAuthority())
	{
		return;
	}
	bIsAvailable = true;
	UpdateAvailabilityVisuals();
	ForceNetUpdate();
}

void APowerUpPad::ResetPad()
{
	if (!HasAuthority())
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RespawnTimerHandle);
	}
	bIsAvailable = true;
	UpdateAvailabilityVisuals();
	ForceNetUpdate();
}

void APowerUpPad::OnRep_IsAvailable()
{
	UpdateAvailabilityVisuals();
}

void APowerUpPad::MulticastPickedUpFX_Implementation(const FVector& Location)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	UWorld* World = GetWorld();
	const FLinearColor Color = GetColorForPowerUp(PowerUpType);
	AJumperVFXActor::SpawnRing(World, GetActorLocation() + FVector(0.f, 0.f, 8.f), FRotator::ZeroRotator, Color, 1.0f, 3.6f, 0.38f, 10.f);
	AJumperVFXActor::SpawnSparkBurst(World, Location, Color, 10, 360.f, 0.42f, 0.14f, -600.f);
	if (PickupSound)
	{
		UGameplayStatics::PlaySoundAtLocation(World, PickupSound, Location, 0.75f);
	}
}
