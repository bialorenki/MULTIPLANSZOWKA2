#include "Character/JumperCharacter.h"
#include "Character/JumperMovementComponent.h"
#include "Gameplay/ArenaGameMode.h"
#include "Gameplay/ArenaGameState.h"
#include "MULTIPLANSZOWKA.h"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

AJumperCharacter::AJumperCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UJumperMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	HeadStompZone = CreateDefaultSubobject<UBoxComponent>(TEXT("HeadStompZone"));
	HeadStompZone->SetupAttachment(GetCapsuleComponent());
	HeadStompZone->InitBoxExtent(FVector(30.f, 30.f, 18.f));
	HeadStompZone->SetRelativeLocation(FVector(0.f, 0.f, 110.f));
	HeadStompZone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HeadStompZone->SetCollisionObjectType(ECC_WorldDynamic);
	HeadStompZone->SetCollisionResponseToAllChannels(ECR_Ignore);
	HeadStompZone->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	HeadStompZone->SetGenerateOverlapEvents(true);
	HeadStompZone->SetCanEverAffectNavigation(false);
	HeadStompZone->SetHiddenInGame(true);

	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetGenerateOverlapEvents(true);
	}
}

void AJumperCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION(AJumperCharacter, TurboEnergy, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AJumperCharacter, bJetpackThrusting, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(AJumperCharacter, bDashDownActive, COND_SkipOwner);
	DOREPLIFETIME(AJumperCharacter, bStompDead);
	DOREPLIFETIME(AJumperCharacter, StompKiller);
	DOREPLIFETIME(AJumperCharacter, bSpawnProtected);
	DOREPLIFETIME(AJumperCharacter, bArenaFrozen);
}

void AJumperCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (USkeletalMeshComponent* MeshComp = GetMesh())
	{
		OriginalMeshScale = MeshComp->GetRelativeScale3D();
	}

	PositionHeadStompZone();

	if (HasAuthority() && HeadStompZone)
	{
		HeadStompZone->OnComponentBeginOverlap.AddUniqueDynamic(this, &AJumperCharacter::OnHeadStompZoneOverlap);
	}

	// Late joiners / initial replication.
	if (bSpawnProtected)
	{
		ApplySpawnProtectionVisuals();
	}
	if (bStompDead)
	{
		ApplyDeadState();
	}
}

void AJumperCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SpawnProtectionTimer);
		World->GetTimerManager().ClearTimer(SpawnProtectionBlinkTimer);
	}
	Super::EndPlay(EndPlayReason);
}

void AJumperCharacter::PositionHeadStompZone()
{
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (!Capsule || !HeadStompZone)
	{
		return;
	}
	const float HalfHeight = Capsule->GetUnscaledCapsuleHalfHeight();
	const float Radius = Capsule->GetUnscaledCapsuleRadius();
	const float ZoneHalfZ = 24.f;
	HeadStompZone->SetBoxExtent(FVector(Radius * 0.95f, Radius * 0.95f, ZoneHalfZ));
	// Sits just above the capsule top so the zone never overlaps its own capsule.
	HeadStompZone->SetRelativeLocation(FVector(0.f, 0.f, HalfHeight + ZoneHalfZ + 2.f));
}

// ------------------------------------------------------------------------------------------------
// Queries
// ------------------------------------------------------------------------------------------------

UJumperMovementComponent* AJumperCharacter::GetJumperMovement() const
{
	return Cast<UJumperMovementComponent>(GetCharacterMovement());
}

float AJumperCharacter::GetTurboEnergyPercent() const
{
	if (const UJumperMovementComponent* Move = GetJumperMovement())
	{
		return Move->GetTurboPercent();
	}
	return 0.f;
}

bool AJumperCharacter::IsJetpackThrusting() const
{
	if (IsLocallyControlled() || HasAuthority())
	{
		if (const UJumperMovementComponent* Move = GetJumperMovement())
		{
			return Move->IsJetpackThrusting();
		}
	}
	return bJetpackThrusting;
}

bool AJumperCharacter::IsDashDownActive() const
{
	if (IsLocallyControlled() || HasAuthority())
	{
		if (const UJumperMovementComponent* Move = GetJumperMovement())
		{
			return Move->IsDashDownActive();
		}
	}
	return bDashDownActive;
}

// ------------------------------------------------------------------------------------------------
// Input
// ------------------------------------------------------------------------------------------------

void AJumperCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (!bUseNativeAbilityInput)
	{
		return;
	}

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EnhancedInput)
	{
		UE_LOG(LogJumper, Warning, TEXT("%s: PlayerInputComponent is not an EnhancedInputComponent; native Dash/Jetpack input disabled."), *GetName());
		return;
	}

	if (DashInputAction)
	{
		EnhancedInput->BindAction(DashInputAction, ETriggerEvent::Started, this, &AJumperCharacter::OnDashInput);
	}
	if (DashDownInputAction)
	{
		EnhancedInput->BindAction(DashDownInputAction, ETriggerEvent::Started, this, &AJumperCharacter::OnDashDownInput);
	}
	if (JetpackInputAction)
	{
		EnhancedInput->BindAction(JetpackInputAction, ETriggerEvent::Started, this, &AJumperCharacter::OnJetpackPressed);
		EnhancedInput->BindAction(JetpackInputAction, ETriggerEvent::Completed, this, &AJumperCharacter::OnJetpackReleased);
		EnhancedInput->BindAction(JetpackInputAction, ETriggerEvent::Canceled, this, &AJumperCharacter::OnJetpackReleased);
	}
}

void AJumperCharacter::OnDashInput(const FInputActionValue& Value)
{
	if (bStompDead)
	{
		return;
	}
	if (UJumperMovementComponent* Move = GetJumperMovement())
	{
		Move->RequestDash();
	}
}

void AJumperCharacter::OnDashDownInput(const FInputActionValue& Value)
{
	if (bStompDead)
	{
		return;
	}
	if (UJumperMovementComponent* Move = GetJumperMovement())
	{
		Move->RequestDashDown();
	}
}

void AJumperCharacter::OnJetpackPressed(const FInputActionValue& Value)
{
	if (UJumperMovementComponent* Move = GetJumperMovement())
	{
		Move->SetJetpackThrustInput(!bStompDead);
	}
}

void AJumperCharacter::OnJetpackReleased(const FInputActionValue& Value)
{
	if (UJumperMovementComponent* Move = GetJumperMovement())
	{
		Move->SetJetpackThrustInput(false);
	}
}

// ------------------------------------------------------------------------------------------------
// Movement component callbacks
// ------------------------------------------------------------------------------------------------

void AJumperCharacter::ServerPublishTurboEnergy(float NewValue)
{
	if (!HasAuthority())
	{
		return;
	}
	// Quantize to avoid replicating every tiny regen step.
	const float Quantized = FMath::RoundToFloat(NewValue * 2.f) * 0.5f;
	if (!FMath::IsNearlyEqual(Quantized, TurboEnergy))
	{
		TurboEnergy = Quantized;
	}
}

void AJumperCharacter::OnRep_TurboEnergy()
{
	if (UJumperMovementComponent* Move = GetJumperMovement())
	{
		Move->ReconcileTurboFromServer(TurboEnergy);
	}
}

void AJumperCharacter::NotifyJetpackThrustChanged(bool bThrusting)
{
	if (HasAuthority())
	{
		bJetpackThrusting = bThrusting;
	}
	ReceiveJetpackThrustChanged(bThrusting);
}

void AJumperCharacter::OnRep_JetpackThrusting()
{
	ReceiveJetpackThrustChanged(bJetpackThrusting);
}

void AJumperCharacter::NotifyDashPerformed()
{
	ReceiveDashed();
}

void AJumperCharacter::NotifyDashDownChanged(bool bActive)
{
	if (HasAuthority())
	{
		bDashDownActive = bActive;
	}
	ReceiveDashDownChanged(bActive);
}

void AJumperCharacter::OnRep_DashDownActive()
{
	ReceiveDashDownChanged(bDashDownActive);
}

// ------------------------------------------------------------------------------------------------
// Stomp
// ------------------------------------------------------------------------------------------------

void AJumperCharacter::OnHeadStompZoneOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!HasAuthority())
	{
		return;
	}
	AJumperCharacter* Attacker = Cast<AJumperCharacter>(OtherActor);
	if (!Attacker || Attacker == this || OtherComp != Attacker->GetCapsuleComponent())
	{
		return;
	}
	TryExecuteStomp(Attacker, this);
}

void AJumperCharacter::NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved,
	FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit)
{
	Super::NotifyHit(MyComp, Other, OtherComp, bSelfMoved, HitLocation, HitNormal, NormalImpulse, Hit);

	if (!HasAuthority())
	{
		return;
	}
	// Fallback: we landed on top of another Jumper's capsule.
	if (AJumperCharacter* Victim = Cast<AJumperCharacter>(Other))
	{
		if (HitNormal.Z > 0.7f)
		{
			TryExecuteStomp(this, Victim);
		}
	}
}

bool AJumperCharacter::TryExecuteStomp(AJumperCharacter* Attacker, AJumperCharacter* Victim)
{
	if (!Attacker || !Victim || Attacker == Victim || !Attacker->HasAuthority())
	{
		return false;
	}
	if (Attacker->bStompDead || Victim->bStompDead || Victim->bSpawnProtected)
	{
		return false;
	}

	if (const AArenaGameState* ArenaGS = Attacker->GetWorld() ? Attacker->GetWorld()->GetGameState<AArenaGameState>() : nullptr)
	{
		if (ArenaGS->GetRoundPhase() != EArenaRoundPhase::InRound)
		{
			return false;
		}
	}

	// Falling downwards (use the pre-move speed too, landing may have zeroed Velocity already).
	float DownSpeedZ = Attacker->GetVelocity().Z;
	if (const UJumperMovementComponent* Move = Attacker->GetJumperMovement())
	{
		DownSpeedZ = FMath::Min(DownSpeedZ, Move->GetPreMoveVelocityZ());
	}
	if (DownSpeedZ > -Attacker->StompMinDownSpeed)
	{
		return false;
	}

	// Attacker feet above victim upper torso.
	const UCapsuleComponent* AttackerCapsule = Attacker->GetCapsuleComponent();
	const UCapsuleComponent* VictimCapsule = Victim->GetCapsuleComponent();
	if (!AttackerCapsule || !VictimCapsule)
	{
		return false;
	}
	const float AttackerFeetZ = Attacker->GetActorLocation().Z - AttackerCapsule->GetScaledCapsuleHalfHeight();
	const float VictimTorsoZ = Victim->GetActorLocation().Z + VictimCapsule->GetScaledCapsuleHalfHeight() * Victim->StompHeadHeightFraction;
	if (AttackerFeetZ < VictimTorsoZ)
	{
		return false;
	}

	Victim->HandleStompedBy(Attacker);

	// Cancel Dash-Down before bouncing so the attacker rises cleanly instead of continuing to plunge.
	if (UJumperMovementComponent* AttackerMove = Attacker->GetJumperMovement())
	{
		AttackerMove->CancelDashDown();
	}

	// Bounce the attacker (server + owning client so prediction stays in sync).
	Attacker->LaunchCharacter(FVector(0.f, 0.f, Attacker->StompBounceVelocity), false, true);
	if (!Attacker->IsLocallyControlled())
	{
		Attacker->ClientStompBounce(Attacker->StompBounceVelocity);
	}
	Attacker->MulticastStompedEnemyFX(Victim);

	UE_LOG(LogJumper, Log, TEXT("Stomp: %s -> %s"), *Attacker->GetName(), *Victim->GetName());
	return true;
}

void AJumperCharacter::ClientStompBounce_Implementation(float BounceVelocityZ)
{
	if (UJumperMovementComponent* Move = GetJumperMovement())
	{
		Move->CancelDashDown();
	}
	LaunchCharacter(FVector(0.f, 0.f, BounceVelocityZ), false, true);
}

void AJumperCharacter::MulticastStompedEnemyFX_Implementation(AJumperCharacter* Victim)
{
	ReceiveStompedEnemy(Victim);
}

void AJumperCharacter::HandleStompedBy(AJumperCharacter* Attacker)
{
	if (!HasAuthority() || bStompDead)
	{
		return;
	}
	StompKiller = Attacker;
	bStompDead = true;
	ApplyDeadState();
	ForceNetUpdate();

	if (AArenaGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AArenaGameMode>() : nullptr)
	{
		GM->HandleStompKill(Attacker ? Attacker->GetController() : nullptr, GetController());
	}
}

void AJumperCharacter::FellOutOfWorld(const UDamageType& DmgType)
{
	if (!HasAuthority())
	{
		return;
	}
	AArenaGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AArenaGameMode>() : nullptr;
	if (!GM)
	{
		Super::FellOutOfWorld(DmgType);
		return;
	}
	if (bStompDead)
	{
		return;
	}
	StompKiller = nullptr;
	bStompDead = true;
	ApplyDeadState();
	ForceNetUpdate();
	GM->HandleFallDeath(GetController());
}

void AJumperCharacter::OnRep_StompDead()
{
	if (bStompDead)
	{
		ApplyDeadState();
	}
}

void AJumperCharacter::ApplyDeadState()
{
	if (bDeadStateApplied)
	{
		return;
	}
	bDeadStateApplied = true;

	if (UJumperMovementComponent* Move = GetJumperMovement())
	{
		Move->SetJetpackThrustInput(false);
		Move->CancelDashDown();
		Move->StopMovementImmediately();
		Move->DisableMovement();
	}
	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		// Others can walk through the corpse.
		Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	}
	if (HeadStompZone)
	{
		HeadStompZone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SpawnProtectionBlinkTimer);
	}
	if (USkeletalMeshComponent* MeshComp = GetMesh())
	{
		if (StompKiller)
		{
			MeshComp->SetVisibility(true, true);
			MeshComp->SetRelativeScale3D(FVector(OriginalMeshScale.X * 1.3f, OriginalMeshScale.Y * 1.3f, OriginalMeshScale.Z * StompSquashScaleZ));
		}
		else
		{
			// Fell off the arena.
			MeshComp->SetVisibility(false, true);
		}
	}
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (PC->IsLocalController())
		{
			DisableInput(PC);
		}
	}

	ReceiveStomped(StompKiller);
}

// ------------------------------------------------------------------------------------------------
// Round freeze / spawn protection
// ------------------------------------------------------------------------------------------------

void AJumperCharacter::SetArenaFrozen(bool bNewFrozen)
{
	if (!HasAuthority())
	{
		return;
	}
	bArenaFrozen = bNewFrozen;
	OnRep_ArenaFrozen();
	ForceNetUpdate();
}

void AJumperCharacter::OnRep_ArenaFrozen()
{
	if (bArenaFrozen)
	{
		if (UJumperMovementComponent* Move = GetJumperMovement())
		{
			Move->SetJetpackThrustInput(false);
			Move->CancelDashDown();
		}
	}
}

void AJumperCharacter::GrantSpawnProtection(float DurationSeconds)
{
	if (!HasAuthority())
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (DurationSeconds <= 0.f)
	{
		ClearSpawnProtection();
		return;
	}
	bSpawnProtected = true;
	ApplySpawnProtectionVisuals();
	ForceNetUpdate();
	World->GetTimerManager().SetTimer(SpawnProtectionTimer, this, &AJumperCharacter::ClearSpawnProtection, DurationSeconds, false);
}

void AJumperCharacter::ClearSpawnProtection()
{
	if (!HasAuthority())
	{
		return;
	}
	bSpawnProtected = false;
	ApplySpawnProtectionVisuals();
	ForceNetUpdate();
}

void AJumperCharacter::OnRep_SpawnProtected()
{
	ApplySpawnProtectionVisuals();
}

void AJumperCharacter::ApplySpawnProtectionVisuals()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (bSpawnProtected && !bStompDead && GetNetMode() != NM_DedicatedServer)
	{
		bBlinkVisible = true;
		World->GetTimerManager().SetTimer(SpawnProtectionBlinkTimer, this, &AJumperCharacter::TickSpawnProtectionBlink,
			FMath::Max(0.03f, SpawnProtectionBlinkInterval), true);
	}
	else
	{
		World->GetTimerManager().ClearTimer(SpawnProtectionBlinkTimer);
		if (!bStompDead)
		{
			if (USkeletalMeshComponent* MeshComp = GetMesh())
			{
				MeshComp->SetVisibility(true, true);
			}
		}
	}
	ReceiveSpawnProtectionChanged(bSpawnProtected);
}

void AJumperCharacter::TickSpawnProtectionBlink()
{
	bBlinkVisible = !bBlinkVisible;
	if (USkeletalMeshComponent* MeshComp = GetMesh())
	{
		MeshComp->SetVisibility(bBlinkVisible, true);
	}
}
