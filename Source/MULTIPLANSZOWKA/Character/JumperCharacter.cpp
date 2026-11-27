#include "Character/JumperCharacter.h"
#include "Character/JumperMovementComponent.h"
#include "FX/JumperVFXActor.h"
#include "Gameplay/ArenaGameMode.h"
#include "Gameplay/ArenaGameState.h"
#include "Gameplay/ArenaPlayerState.h"
#include "Gameplay/PowerUpPad.h"
#include "MULTIPLANSZOWKA.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

AJumperCharacter::AJumperCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UJumperMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;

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
	DOREPLIFETIME(AJumperCharacter, ShieldEndServerTime);
	DOREPLIFETIME(AJumperCharacter, bShockwaveArmed);
	DOREPLIFETIME(AJumperCharacter, SuperSpringEndServerTime);
}

void AJumperCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (USkeletalMeshComponent* MeshComp = GetMesh())
	{
		OriginalMeshScale = MeshComp->GetRelativeScale3D();
	}

	PositionHeadStompZone();

	if (GetNetMode() != NM_DedicatedServer)
	{
		SetupCosmeticComponents();

		if (UCameraComponent* Cam = FindComponentByClass<UCameraComponent>())
		{
			CachedCamera = Cam;
			BaseCameraFOV = Cam->FieldOfView;
			BaseCameraRelLoc = Cam->GetRelativeLocation();
		}

		SFXDash = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/SFX_Dash.SFX_Dash"));
		SFXDashDownStart = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/SFX_DashDownStart.SFX_DashDownStart"));
		SFXDashDownLand = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/SFX_DashDownLand.SFX_DashDownLand"));
		SFXShockwave = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/SFX_Shockwave.SFX_Shockwave"));
		SFXStomp = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/SFX_Stomp.SFX_Stomp"));
		SFXShieldBreak = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/SFX_ShieldBreak.SFX_ShieldBreak"));
		SFXSuperJump = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/SFX_SuperJump.SFX_SuperJump"));
	}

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
	else if (bDashDownActive)
	{
		UpdateDashDownAnimation(true);
	}

	ApplyPlayerColor();
	UpdatePowerUpVisuals(0.f);
}

void AJumperCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	UpdatePowerUpVisuals(DeltaSeconds);
	UpdateDropRing(DeltaSeconds);
	UpdateCameraEffects(DeltaSeconds);

	// Periodic trail sparks during Jetpack thrust or Dash-Down plunge
	if (!bStompDead)
	{
		TrailSpawnCooldown -= DeltaSeconds;
		const bool bThrust = IsJetpackThrusting();
		const bool bPlunge = IsDashDownActive();
		if ((bThrust || bPlunge) && TrailSpawnCooldown <= 0.f)
		{
			TrailSpawnCooldown = bPlunge ? 0.055f : 0.08f;
			const FLinearColor Color = bPlunge && HasShockwaveArmed()
				? APowerUpPad::GetColorForPowerUp(EJumpPowerUpType::ShockwaveSlam)
				: GetAssignedPlayerColor();
			if (bPlunge)
			{
				AJumperVFXActor::SpawnRing(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 20.f), FRotator::ZeroRotator, Color, 0.65f, 1.55f, 0.22f, 9.f);
			}
			else
			{
				const FVector BackOffset = -GetActorForwardVector() * 24.f - FVector(0.f, 0.f, 12.f);
				AJumperVFXActor::SpawnSparkBurst(GetWorld(), GetActorLocation() + BackOffset, Color, 2, 130.f, 0.26f, 0.10f, -350.f);
			}
		}
	}
}

void AJumperCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	if (AArenaPlayerState* ArenaPS = GetPlayerState<AArenaPlayerState>())
	{
		ArenaPS->AssignUniqueColorIfNeeded();
	}
	ApplyPlayerColor();
}

void AJumperCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	ApplyPlayerColor();
}

void AJumperCharacter::ApplyPlayerColor()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	USkeletalMeshComponent* MeshComp = GetMesh();
	const AArenaPlayerState* ArenaPS = GetPlayerState<AArenaPlayerState>();
	if (!MeshComp || !ArenaPS)
	{
		return;
	}

	const int32 ColorIdx = ArenaPS->GetPlayerColorIndex();
	const FLinearColor PlayerColor = ArenaPS->GetPlayerColor();
	const int32 NumMats = MeshComp->GetNumMaterials();
	if (NumMats <= 0)
	{
		return;
	}

	// Optional explicit per-player material override list (e.g. MI_SciFiSoldier_1..5 or Fab color variants).
	if (ColorIdx >= 0 && PlayerColorMaterials.Num() > 0)
	{
		if (UMaterialInterface* ChosenMat = PlayerColorMaterials[ColorIdx % PlayerColorMaterials.Num()])
		{
			for (int32 Slot = 0; Slot < NumMats; ++Slot)
			{
				MeshComp->SetMaterial(Slot, ChosenMat);
			}
			return;
		}
	}

	// Dynamic tinting works across Mannequin (Paint Tint / Tint), SciFiSoldier (Color), and standard PBR/Fab materials.
	static const FName ColorParamNames[] = {
		TEXT("Paint Tint"),
		TEXT("Tint"),
		TEXT("Color"),
		TEXT("BaseColor"),
		TEXT("Base Color"),
		TEXT("MainColor"),
		TEXT("PrimaryColor"),
		TEXT("BodyColor"),
		TEXT("LogoTint")
	};

	if (DynamicColorMaterials.Num() != NumMats)
	{
		DynamicColorMaterials.SetNum(NumMats);
	}

	for (int32 Slot = 0; Slot < NumMats; ++Slot)
	{
		UMaterialInstanceDynamic* MID = DynamicColorMaterials[Slot];
		if (!MID)
		{
			MID = MeshComp->CreateAndSetMaterialInstanceDynamic(Slot);
			DynamicColorMaterials[Slot] = MID;
		}
		if (MID)
		{
			for (const FName& ParamName : ColorParamNames)
			{
				MID->SetVectorParameterValue(ParamName, PlayerColor);
			}
		}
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
	const FVector Loc = GetActorLocation();
	FVector Dir = GetVelocity().GetSafeNormal2D();
	if (Dir.IsNearlyZero())
	{
		Dir = GetActorForwardVector().GetSafeNormal2D();
	}

	if (IsLocallyControlled())
	{
		KickCameraFOV(11.f);
		PlayDashFX(Loc, Dir);
	}
	if (HasAuthority())
	{
		MulticastDashFX(Loc, Dir);
	}
	ReceiveDashed();
}

void AJumperCharacter::NotifyDashDownChanged(bool bActive)
{
	const bool bWasActive = bDashDownActive;
	if (HasAuthority())
	{
		bDashDownActive = bActive;
	}
	if (bActive && !bWasActive)
	{
		PlayDashDownStartFX();
	}
	UpdateDashDownAnimation(bActive);
	ReceiveDashDownChanged(bActive);
}

void AJumperCharacter::OnRep_DashDownActive()
{
	if (bDashDownActive)
	{
		PlayDashDownStartFX();
	}
	UpdateDashDownAnimation(bDashDownActive);
	ReceiveDashDownChanged(bDashDownActive);
}

void AJumperCharacter::NotifyDashDownLanded()
{
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const float HalfH = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 90.f;
	const FVector ImpactLoc = GetActorLocation() - FVector(0.f, 0.f, HalfH - 6.f);

	if (HasAuthority())
	{
		const bool bShockwave = bShockwaveArmed && !bStompDead;
		if (bShockwave)
		{
			bShockwaveArmed = false;
			OnRep_PowerUpState();
			ForceNetUpdate();

			int32 HitEnemies = 0;
			if (UWorld* World = GetWorld())
			{
				for (TActorIterator<AJumperCharacter> It(World); It; ++It)
				{
					AJumperCharacter* Enemy = *It;
					if (!Enemy || Enemy == this || Enemy->IsStompDead() || Enemy->IsSpawnProtected())
					{
						continue;
					}
					const FVector Delta = Enemy->GetActorLocation() - ImpactLoc;
					const float Dist = Delta.Size();
					if (Dist > ShockwaveRadius)
					{
						continue;
					}
					FVector Away2D = FVector(Delta.X, Delta.Y, 0.f).GetSafeNormal();
					if (Away2D.IsNearlyZero())
					{
						Away2D = FVector::ForwardVector;
					}
					const float Falloff = FMath::Lerp(1.f, 0.55f, FMath::Clamp(Dist / ShockwaveRadius, 0.f, 1.f));
					const FVector Impulse = Away2D * (ShockwaveKnockbackXY * Falloff) + FVector(0.f, 0.f, ShockwaveKnockbackZ * Falloff);

					if (UJumperMovementComponent* EnemyMove = Enemy->GetJumperMovement())
					{
						EnemyMove->CancelDashDown();
					}
					Enemy->LaunchCharacter(Impulse, true, true);
					if (!Enemy->IsLocallyControlled())
					{
						Enemy->ClientApplyKnockback(Impulse);
					}
					++HitEnemies;
				}
			}
			if (HitEnemies > 0)
			{
				if (AArenaGameState* GS = GetWorld() ? GetWorld()->GetGameState<AArenaGameState>() : nullptr)
				{
					const FString Name = GetPlayerState() ? GetPlayerState()->GetPlayerName() : GetName();
					GS->MulticastArenaFeedMessage(
						FString::Printf(TEXT("%s odpalil SHOCKWAVE!"), *Name),
						APowerUpPad::GetColorForPowerUp(EJumpPowerUpType::ShockwaveSlam));
				}
			}
		}

		MulticastDashDownLandFX(ImpactLoc, bShockwave);
	}
}

void AJumperCharacter::NotifySuperSpringJumped()
{
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const float HalfH = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 90.f;
	const FVector FeetLoc = GetActorLocation() - FVector(0.f, 0.f, HalfH - 8.f);

	if (HasAuthority())
	{
		MulticastSuperSpringJumpFX(FeetLoc);
	}
	else if (IsLocallyControlled())
	{
		const FLinearColor Green = APowerUpPad::GetColorForPowerUp(EJumpPowerUpType::SuperSpring);
		AJumperVFXActor::SpawnRing(GetWorld(), FeetLoc, FRotator::ZeroRotator, Green, 0.6f, 2.3f, 0.30f, 9.f);
		if (SFXSuperJump)
		{
			UGameplayStatics::PlaySoundAtLocation(GetWorld(), SFXSuperJump, FeetLoc, 0.7f);
		}
	}
}

void AJumperCharacter::UpdateDashDownAnimation(bool bActive)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	USkeletalMeshComponent* MeshComp = GetMesh();
	UAnimInstance* AnimInst = MeshComp ? MeshComp->GetAnimInstance() : nullptr;
	if (!AnimInst)
	{
		return;
	}

	if (bActive && !bStompDead && DashDownAnimation)
	{
		if (!ActiveDashDownMontage || !AnimInst->Montage_IsPlaying(ActiveDashDownMontage))
		{
			ActiveDashDownMontage = AnimInst->PlaySlotAnimationAsDynamicMontage(
				DashDownAnimation,
				DashDownAnimSlotName,
				DashDownAnimBlendIn,
				DashDownAnimBlendOut,
				1.f,
				999);
		}
	}
	else if (ActiveDashDownMontage)
	{
		AnimInst->Montage_Stop(DashDownAnimBlendOut, ActiveDashDownMontage);
		ActiveDashDownMontage = nullptr;
	}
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

	// Shield power-up blocks one stomp, breaks with energy VFX, and bounces the attacker away!
	if (Victim->HasActiveShield())
	{
		Victim->ConsumeShield(Attacker);

		if (UJumperMovementComponent* AttackerMove = Attacker->GetJumperMovement())
		{
			AttackerMove->CancelDashDown();
		}
		FVector Away = (Attacker->GetActorLocation() - Victim->GetActorLocation()).GetSafeNormal2D();
		if (Away.IsNearlyZero())
		{
			Away = FVector::ForwardVector;
		}
		const FVector DeflectImpulse = Away * 650.f + FVector(0.f, 0.f, 780.f);
		Attacker->LaunchCharacter(DeflectImpulse, true, true);
		if (!Attacker->IsLocallyControlled())
		{
			Attacker->ClientApplyKnockback(DeflectImpulse);
		}
		if (AArenaGameState* GS = Attacker->GetWorld() ? Attacker->GetWorld()->GetGameState<AArenaGameState>() : nullptr)
		{
			const FString AttackerName = Attacker->GetPlayerState() ? Attacker->GetPlayerState()->GetPlayerName() : Attacker->GetName();
			const FString VictimName = Victim->GetPlayerState() ? Victim->GetPlayerState()->GetPlayerName() : Victim->GetName();
			GS->MulticastArenaFeedMessage(
				FString::Printf(TEXT("%s rozbil tarcze %s!"), *AttackerName, *VictimName),
				APowerUpPad::GetColorForPowerUp(EJumpPowerUpType::Shield));
		}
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

void AJumperCharacter::ClientApplyKnockback_Implementation(const FVector& Impulse)
{
	if (UJumperMovementComponent* Move = GetJumperMovement())
	{
		Move->CancelDashDown();
	}
	LaunchCharacter(Impulse, true, true);
	TriggerCameraPunch(8.f);
}

void AJumperCharacter::ClientRefillTurboFull_Implementation()
{
	if (UJumperMovementComponent* Move = GetJumperMovement())
	{
		Move->RefillTurboFull();
	}
}

void AJumperCharacter::MulticastStompedEnemyFX_Implementation(AJumperCharacter* Victim)
{
	if (GetNetMode() != NM_DedicatedServer)
	{
		const FVector FxLoc = Victim ? (Victim->GetActorLocation() + FVector(0.f, 0.f, 55.f)) : GetActorLocation();
		const FLinearColor Color = GetAssignedPlayerColor();
		AJumperVFXActor::SpawnRing(GetWorld(), FxLoc, FRotator::ZeroRotator, Color, 0.6f, 3.8f, 0.35f, 12.f);
		AJumperVFXActor::SpawnSparkBurst(GetWorld(), FxLoc, Color, 14, 520.f, 0.50f, 0.17f, -950.f);
		if (SFXStomp)
		{
			UGameplayStatics::PlaySoundAtLocation(GetWorld(), SFXStomp, FxLoc, 0.85f);
		}
		if (IsLocallyControlled())
		{
			TriggerCameraPunch(9.f);
		}
		if (Victim && Victim->IsLocallyControlled())
		{
			Victim->TriggerCameraPunch(12.f);
		}
	}
	ReceiveStompedEnemy(Victim);
}

void AJumperCharacter::MulticastDashFX_Implementation(const FVector& Location, const FVector& DashDir)
{
	if (!IsLocallyControlled())
	{
		PlayDashFX(Location, DashDir);
	}
}

void AJumperCharacter::MulticastDashDownLandFX_Implementation(const FVector& ImpactLocation, bool bShockwaveSlam)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	UWorld* World = GetWorld();
	const FLinearColor Color = bShockwaveSlam
		? APowerUpPad::GetColorForPowerUp(EJumpPowerUpType::ShockwaveSlam)
		: GetAssignedPlayerColor();

	if (bShockwaveSlam)
	{
		AJumperVFXActor::SpawnRing(World, ImpactLocation, FRotator::ZeroRotator, Color, 1.0f, 12.5f, 0.50f, 16.f);
		AJumperVFXActor::SpawnRing(World, ImpactLocation + FVector(0.f, 0.f, 18.f), FRotator::ZeroRotator, FLinearColor(1.f, 0.85f, 0.2f, 1.f), 0.7f, 9.5f, 0.38f, 14.f);
		AJumperVFXActor::SpawnSparkBurst(World, ImpactLocation + FVector(0.f, 0.f, 20.f), Color, 18, 650.f, 0.55f, 0.19f, -1000.f);
		if (SFXShockwave)
		{
			UGameplayStatics::PlaySoundAtLocation(World, SFXShockwave, ImpactLocation, 0.95f);
		}
	}
	else
	{
		AJumperVFXActor::SpawnRing(World, ImpactLocation, FRotator::ZeroRotator, Color, 0.7f, 3.6f, 0.32f, 10.f);
		AJumperVFXActor::SpawnSparkBurst(World, ImpactLocation + FVector(0.f, 0.f, 12.f), Color, 8, 340.f, 0.36f, 0.13f, -850.f);
		if (SFXDashDownLand)
		{
			UGameplayStatics::PlaySoundAtLocation(World, SFXDashDownLand, ImpactLocation, 0.8f);
		}
	}

	// Local impact camera punch (stronger for attacker or anyone caught near a Shockwave Slam)
	if (IsLocallyControlled())
	{
		TriggerCameraPunch(bShockwaveSlam ? 13.f : 6.f);
	}
	else if (bShockwaveSlam && World)
	{
		if (APlayerController* LocalPC = World->GetFirstPlayerController())
		{
			if (AJumperCharacter* LocalJumper = Cast<AJumperCharacter>(LocalPC->GetPawn()))
			{
				const float Dist = FVector::Dist(LocalJumper->GetActorLocation(), ImpactLocation);
				if (Dist < ShockwaveRadius * 1.4f)
				{
					LocalJumper->TriggerCameraPunch(10.f * FMath::Clamp(1.f - Dist / (ShockwaveRadius * 1.4f), 0.25f, 1.f));
				}
			}
		}
	}
}

void AJumperCharacter::MulticastShieldBrokenFX_Implementation(const FVector& Location)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	UWorld* World = GetWorld();
	const FLinearColor ShieldColor = APowerUpPad::GetColorForPowerUp(EJumpPowerUpType::Shield);
	AJumperVFXActor::SpawnRing(World, Location, FRotator::ZeroRotator, ShieldColor, 1.0f, 4.5f, 0.40f, 14.f);
	AJumperVFXActor::SpawnRing(World, Location, FRotator(90.f, 0.f, 0.f), ShieldColor, 1.0f, 4.0f, 0.36f, 12.f);
	AJumperVFXActor::SpawnSparkBurst(World, Location, ShieldColor, 16, 480.f, 0.48f, 0.16f, -750.f);
	if (SFXShieldBreak)
	{
		UGameplayStatics::PlaySoundAtLocation(World, SFXShieldBreak, Location, 0.9f);
	}
	if (IsLocallyControlled())
	{
		TriggerCameraPunch(10.f);
	}
}

void AJumperCharacter::MulticastSuperSpringJumpFX_Implementation(const FVector& Location)
{
	if (GetNetMode() == NM_DedicatedServer || (!HasAuthority() && IsLocallyControlled()))
	{
		return;
	}
	const FLinearColor Green = APowerUpPad::GetColorForPowerUp(EJumpPowerUpType::SuperSpring);
	AJumperVFXActor::SpawnRing(GetWorld(), Location, FRotator::ZeroRotator, Green, 0.6f, 2.3f, 0.30f, 9.f);
	if (SFXSuperJump)
	{
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), SFXSuperJump, Location, 0.7f);
	}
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
	UpdateDashDownAnimation(false);
	ShieldEndServerTime = 0.0;
	bShockwaveArmed = false;
	SuperSpringEndServerTime = 0.0;
	bDropRingTargetLocked = false;
	if (ShieldBubbleMesh) { ShieldBubbleMesh->SetVisibility(false); }
	if (ShockwaveAuraMesh) { ShockwaveAuraMesh->SetVisibility(false); }
	if (SuperSpringAuraMesh) { SuperSpringAuraMesh->SetVisibility(false); }
	if (JetpackFlameMesh) { JetpackFlameMesh->SetVisibility(false); }
	if (DropRingMesh) { DropRingMesh->SetVisibility(false); }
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

// ------------------------------------------------------------------------------------------------
// Power-Ups, VFX, Drop Ring & Camera Polish
// ------------------------------------------------------------------------------------------------

double AJumperCharacter::GetServerWorldTime() const
{
	if (const UWorld* World = GetWorld())
	{
		if (const AGameStateBase* GS = World->GetGameState())
		{
			return GS->GetServerWorldTimeSeconds();
		}
		return World->GetTimeSeconds();
	}
	return 0.0;
}

FLinearColor AJumperCharacter::GetAssignedPlayerColor() const
{
	if (const AArenaPlayerState* ArenaPS = GetPlayerState<AArenaPlayerState>())
	{
		return ArenaPS->GetPlayerColor();
	}
	return FLinearColor(0.2f, 0.85f, 1.f, 1.f);
}

bool AJumperCharacter::HasActiveShield() const
{
	return !bStompDead && ShieldEndServerTime > 0.0 && GetServerWorldTime() < ShieldEndServerTime;
}

float AJumperCharacter::GetShieldTimeRemaining() const
{
	return HasActiveShield() ? static_cast<float>(FMath::Max(0.0, ShieldEndServerTime - GetServerWorldTime())) : 0.f;
}

bool AJumperCharacter::HasSuperSpring() const
{
	return !bStompDead && SuperSpringEndServerTime > 0.0 && GetServerWorldTime() < SuperSpringEndServerTime;
}

float AJumperCharacter::GetSuperSpringTimeRemaining() const
{
	return HasSuperSpring() ? static_cast<float>(FMath::Max(0.0, SuperSpringEndServerTime - GetServerWorldTime())) : 0.f;
}

bool AJumperCharacter::GrantPowerUp(EJumpPowerUpType Type)
{
	if (!HasAuthority() || bStompDead)
	{
		return false;
	}

	const double Now = GetServerWorldTime();
	switch (Type)
	{
	case EJumpPowerUpType::TurboOrb:
		if (UJumperMovementComponent* Move = GetJumperMovement())
		{
			if (Move->GetTurboPercent() >= 0.995f)
			{
				return false;
			}
			Move->RefillTurboFull();
			if (!IsLocallyControlled())
			{
				ClientRefillTurboFull();
			}
			return true;
		}
		return false;

	case EJumpPowerUpType::Shield:
		ShieldEndServerTime = Now + FMath::Max(1.f, ShieldDuration);
		OnRep_PowerUpState();
		ForceNetUpdate();
		return true;

	case EJumpPowerUpType::ShockwaveSlam:
		if (bShockwaveArmed)
		{
			return false;
		}
		bShockwaveArmed = true;
		OnRep_PowerUpState();
		ForceNetUpdate();
		return true;

	case EJumpPowerUpType::SuperSpring:
		SuperSpringEndServerTime = Now + FMath::Max(1.f, SuperSpringDuration);
		OnRep_PowerUpState();
		ForceNetUpdate();
		return true;

	default:
		return false;
	}
}

void AJumperCharacter::ConsumeShield(AJumperCharacter* Attacker)
{
	if (!HasAuthority())
	{
		return;
	}
	ShieldEndServerTime = 0.0;
	OnRep_PowerUpState();
	ForceNetUpdate();
	MulticastShieldBrokenFX(GetActorLocation() + FVector(0.f, 0.f, 45.f));
}

void AJumperCharacter::OnRep_PowerUpState()
{
	UpdatePowerUpVisuals(0.f);
}

void AJumperCharacter::SetupCosmeticComponents()
{
	USceneComponent* Root = GetRootComponent();
	if (!Root)
	{
		return;
	}

	UStaticMesh* SphereMesh = AJumperVFXActor::GetSphereMesh();
	UStaticMesh* PlaneMesh = AJumperVFXActor::GetPlaneMesh();
	UStaticMesh* ConeMesh = AJumperVFXActor::GetConeMesh();
	UMaterialInterface* RingMat = AJumperVFXActor::GetRingMaterial();
	UMaterialInterface* GlowMat = AJumperVFXActor::GetGlowMaterial();
	UMaterialInterface* ShieldMat = AJumperVFXActor::GetShieldMaterial();

	auto MakeCosmeticMesh = [this, Root](const TCHAR* Name, UStaticMesh* StaticMeshAsset) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this, Name);
		if (StaticMeshAsset)
		{
			Comp->SetStaticMesh(StaticMeshAsset);
		}
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCastShadow(false);
		Comp->SetVisibility(false);
		Comp->SetupAttachment(Root);
		Comp->RegisterComponent();
		return Comp;
	};

	// Shield translucent Fresnel bubble around player
	ShieldBubbleMesh = MakeCosmeticMesh(TEXT("ShieldBubbleMesh"), SphereMesh);
	ShieldBubbleMesh->SetRelativeLocation(FVector(0.f, 0.f, 10.f));
	ShieldBubbleMesh->SetRelativeScale3D(FVector(2.25f));
	if (ShieldMat)
	{
		ShieldBubbleMID = ShieldBubbleMesh->CreateAndSetMaterialInstanceDynamicFromMaterial(0, ShieldMat);
		if (ShieldBubbleMID)
		{
			ShieldBubbleMID->SetVectorParameterValue(TEXT("Color"), APowerUpPad::GetColorForPowerUp(EJumpPowerUpType::Shield));
			ShieldBubbleMID->SetScalarParameterValue(TEXT("EmissiveStrength"), 5.5f);
			ShieldBubbleMID->SetScalarParameterValue(TEXT("Opacity"), 0.55f);
		}
	}

	// Shockwave armed orange aura ring around hips/feet
	ShockwaveAuraMesh = MakeCosmeticMesh(TEXT("ShockwaveAuraMesh"), PlaneMesh);
	ShockwaveAuraMesh->SetRelativeLocation(FVector(0.f, 0.f, -55.f));
	ShockwaveAuraMesh->SetRelativeScale3D(FVector(1.45f, 1.45f, 1.f));
	if (RingMat)
	{
		ShockwaveAuraMID = ShockwaveAuraMesh->CreateAndSetMaterialInstanceDynamicFromMaterial(0, RingMat);
		if (ShockwaveAuraMID)
		{
			ShockwaveAuraMID->SetVectorParameterValue(TEXT("Color"), APowerUpPad::GetColorForPowerUp(EJumpPowerUpType::ShockwaveSlam));
			ShockwaveAuraMID->SetScalarParameterValue(TEXT("EmissiveStrength"), 9.f);
			ShockwaveAuraMID->SetScalarParameterValue(TEXT("Opacity"), 0.9f);
			ShockwaveAuraMID->SetScalarParameterValue(TEXT("InnerRadius"), 0.36f);
			ShockwaveAuraMID->SetScalarParameterValue(TEXT("OuterRadius"), 0.49f);
		}
	}

	// Super Spring neon green ring under feet
	SuperSpringAuraMesh = MakeCosmeticMesh(TEXT("SuperSpringAuraMesh"), PlaneMesh);
	SuperSpringAuraMesh->SetRelativeLocation(FVector(0.f, 0.f, -80.f));
	SuperSpringAuraMesh->SetRelativeScale3D(FVector(1.25f, 1.25f, 1.f));
	if (RingMat)
	{
		SuperSpringAuraMID = SuperSpringAuraMesh->CreateAndSetMaterialInstanceDynamicFromMaterial(0, RingMat);
		if (SuperSpringAuraMID)
		{
			SuperSpringAuraMID->SetVectorParameterValue(TEXT("Color"), APowerUpPad::GetColorForPowerUp(EJumpPowerUpType::SuperSpring));
			SuperSpringAuraMID->SetScalarParameterValue(TEXT("EmissiveStrength"), 8.5f);
			SuperSpringAuraMID->SetScalarParameterValue(TEXT("Opacity"), 0.85f);
			SuperSpringAuraMID->SetScalarParameterValue(TEXT("InnerRadius"), 0.34f);
			SuperSpringAuraMID->SetScalarParameterValue(TEXT("OuterRadius"), 0.49f);
		}
	}

	// Jetpack exhaust flame cone behind back
	JetpackFlameMesh = MakeCosmeticMesh(TEXT("JetpackFlameMesh"), ConeMesh);
	JetpackFlameMesh->SetRelativeLocation(FVector(-26.f, 0.f, -15.f));
	JetpackFlameMesh->SetRelativeRotation(FRotator(180.f, 0.f, 0.f));
	JetpackFlameMesh->SetRelativeScale3D(FVector(0.24f, 0.24f, 0.65f));
	if (GlowMat)
	{
		JetpackFlameMID = JetpackFlameMesh->CreateAndSetMaterialInstanceDynamicFromMaterial(0, GlowMat);
		if (JetpackFlameMID)
		{
			JetpackFlameMID->SetVectorParameterValue(TEXT("Color"), GetAssignedPlayerColor());
			JetpackFlameMID->SetScalarParameterValue(TEXT("EmissiveStrength"), 11.f);
			JetpackFlameMID->SetScalarParameterValue(TEXT("Opacity"), 0.88f);
		}
	}

	// Local-only Drop Ring aiming reticle projected onto platforms / enemy heads below
	DropRingMesh = MakeCosmeticMesh(TEXT("DropRingMesh"), PlaneMesh);
	DropRingMesh->SetUsingAbsoluteLocation(true);
	DropRingMesh->SetUsingAbsoluteRotation(true);
	if (RingMat)
	{
		DropRingMID = DropRingMesh->CreateAndSetMaterialInstanceDynamicFromMaterial(0, RingMat);
		if (DropRingMID)
		{
			DropRingMID->SetScalarParameterValue(TEXT("InnerRadius"), 0.36f);
			DropRingMID->SetScalarParameterValue(TEXT("OuterRadius"), 0.49f);
			DropRingMID->SetScalarParameterValue(TEXT("Opacity"), 0.92f);
		}
	}
}

void AJumperCharacter::UpdatePowerUpVisuals(float DeltaSeconds)
{
	AuraSpinTime += DeltaSeconds;

	const bool bShield = HasActiveShield();
	if (ShieldBubbleMesh)
	{
		ShieldBubbleMesh->SetVisibility(bShield);
		if (bShield)
		{
			const float Pulse = 1.f + 0.04f * FMath::Sin(AuraSpinTime * 5.f);
			ShieldBubbleMesh->SetRelativeScale3D(FVector(2.25f * Pulse));
		}
	}

	const bool bShockwave = HasShockwaveArmed();
	if (ShockwaveAuraMesh)
	{
		ShockwaveAuraMesh->SetVisibility(bShockwave);
		if (bShockwave)
		{
			const float Pulse = 1.f + 0.10f * FMath::Sin(AuraSpinTime * 7.f);
			ShockwaveAuraMesh->SetRelativeScale3D(FVector(1.45f * Pulse, 1.45f * Pulse, 1.f));
		}
	}

	const bool bSpring = HasSuperSpring();
	if (SuperSpringAuraMesh)
	{
		SuperSpringAuraMesh->SetVisibility(bSpring);
		if (bSpring)
		{
			const float Pulse = 1.f + 0.08f * FMath::Sin(AuraSpinTime * 6.f);
			SuperSpringAuraMesh->SetRelativeScale3D(FVector(1.25f * Pulse, 1.25f * Pulse, 1.f));
		}
	}

	const bool bThrust = !bStompDead && IsJetpackThrusting();
	if (JetpackFlameMesh)
	{
		JetpackFlameMesh->SetVisibility(bThrust);
		if (bThrust)
		{
			const float Flicker = FMath::FRandRange(0.75f, 1.25f);
			JetpackFlameMesh->SetRelativeScale3D(FVector(0.24f, 0.24f, 0.65f * Flicker));
			if (JetpackFlameMID)
			{
				JetpackFlameMID->SetVectorParameterValue(TEXT("Color"), GetAssignedPlayerColor());
			}
		}
	}
}

void AJumperCharacter::UpdateDropRing(float DeltaSeconds)
{
	if (!DropRingMesh)
	{
		return;
	}

	const UCharacterMovementComponent* Move = GetCharacterMovement();
	const bool bShowTrace = IsLocallyControlled() && !bStompDead && Move && Move->IsFalling();
	if (!bShowTrace)
	{
		DropRingMesh->SetVisibility(false);
		bDropRingTargetLocked = false;
		return;
	}

	UWorld* World = GetWorld();
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (!World || !Capsule)
	{
		DropRingMesh->SetVisibility(false);
		bDropRingTargetLocked = false;
		return;
	}

	const FVector Start = GetActorLocation() - FVector(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight() * 0.5f);
	const FVector End = Start - FVector(0.f, 0.f, 3200.f);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(JumperDropRing), false, this);
	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_Pawn);
	ObjParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjParams.AddObjectTypesToQuery(ECC_WorldDynamic);

	TArray<FHitResult> Hits;
	const bool bAnyHit = World->SweepMultiByObjectType(
		Hits,
		Start,
		End,
		FQuat::Identity,
		ObjParams,
		FCollisionShape::MakeSphere(26.f),
		QueryParams);

	AJumperCharacter* TargetEnemy = nullptr;
	FHitResult GroundHit;
	bool bHasGroundHit = false;

	if (bAnyHit)
	{
		for (const FHitResult& Hit : Hits)
		{
			AActor* HitActor = Hit.GetActor();
			if (!HitActor || HitActor == this)
			{
				continue;
			}
			if (AJumperCharacter* OtherJumper = Cast<AJumperCharacter>(HitActor))
			{
				if (!OtherJumper->IsStompDead() && !OtherJumper->IsSpawnProtected())
				{
					TargetEnemy = OtherJumper;
					break;
				}
				continue;
			}
			if (!bHasGroundHit && Hit.ImpactNormal.Z > 0.5f && !HitActor->IsA<APowerUpPad>())
			{
				GroundHit = Hit;
				bHasGroundHit = true;
				break;
			}
		}
	}

	if (TargetEnemy)
	{
		bDropRingTargetLocked = true;
		const UCapsuleComponent* EnemyCap = TargetEnemy->GetCapsuleComponent();
		const float EnemyTopZ = EnemyCap ? EnemyCap->GetScaledCapsuleHalfHeight() + 14.f : 104.f;
		const FVector RingPos = TargetEnemy->GetActorLocation() + FVector(0.f, 0.f, EnemyTopZ);
		const float Pulse = 1.35f + 0.18f * FMath::Sin(AuraSpinTime * 16.f);

		DropRingMesh->SetVisibility(true);
		DropRingMesh->SetWorldLocation(RingPos);
		DropRingMesh->SetWorldRotation(FRotator::ZeroRotator);
		DropRingMesh->SetWorldScale3D(FVector(Pulse, Pulse, 1.f));
		if (DropRingMID)
		{
			DropRingMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.18f, 0.05f, 1.f));
			DropRingMID->SetScalarParameterValue(TEXT("EmissiveStrength"), 16.f);
			DropRingMID->SetScalarParameterValue(TEXT("Opacity"), 0.98f);
		}
	}
	else if (bHasGroundHit)
	{
		bDropRingTargetLocked = false;
		const float Height = FMath::Clamp(Start.Z - GroundHit.ImpactPoint.Z, 0.f, 1400.f);
		const float Scale = FMath::Lerp(0.85f, 1.35f, Height / 1400.f);
		const FLinearColor RingColor = HasShockwaveArmed()
			? APowerUpPad::GetColorForPowerUp(EJumpPowerUpType::ShockwaveSlam)
			: GetAssignedPlayerColor();

		DropRingMesh->SetVisibility(true);
		DropRingMesh->SetWorldLocation(GroundHit.ImpactPoint + GroundHit.ImpactNormal * 5.f);
		DropRingMesh->SetWorldRotation(FRotationMatrix::MakeFromZ(GroundHit.ImpactNormal).Rotator());
		DropRingMesh->SetWorldScale3D(FVector(Scale, Scale, 1.f));
		if (DropRingMID)
		{
			DropRingMID->SetVectorParameterValue(TEXT("Color"), RingColor);
			DropRingMID->SetScalarParameterValue(TEXT("EmissiveStrength"), HasShockwaveArmed() ? 11.f : 6.5f);
			DropRingMID->SetScalarParameterValue(TEXT("Opacity"), 0.82f);
		}
	}
	else
	{
		bDropRingTargetLocked = false;
		DropRingMesh->SetVisibility(false);
	}
}

void AJumperCharacter::PlayDashFX(const FVector& Location, const FVector& DashDir)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	UWorld* World = GetWorld();
	const FLinearColor Color = GetAssignedPlayerColor();
	// Orient the dash burst ring perpendicular to movement direction
	const FVector SafeDir = DashDir.IsNearlyZero() ? GetActorForwardVector() : DashDir.GetSafeNormal();
	const FRotator RingRot = FRotationMatrix::MakeFromZ(SafeDir).Rotator();

	AJumperVFXActor::SpawnRing(World, Location, RingRot, Color, 0.55f, 2.8f, 0.28f, 12.f);
	AJumperVFXActor::SpawnSparkBurst(World, Location - SafeDir * 20.f, Color, 8, 320.f, 0.34f, 0.12f, -400.f);
	if (SFXDash)
	{
		UGameplayStatics::PlaySoundAtLocation(World, SFXDash, Location, 0.78f);
	}
}

void AJumperCharacter::PlayDashDownStartFX()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	UWorld* World = GetWorld();
	const FVector Loc = GetActorLocation();
	const FLinearColor Color = HasShockwaveArmed()
		? APowerUpPad::GetColorForPowerUp(EJumpPowerUpType::ShockwaveSlam)
		: GetAssignedPlayerColor();

	AJumperVFXActor::SpawnRing(World, Loc, FRotator::ZeroRotator, Color, 0.65f, 2.6f, 0.28f, 12.f);
	if (SFXDashDownStart)
	{
		UGameplayStatics::PlaySoundAtLocation(World, SFXDashDownStart, Loc, 0.8f);
	}
	if (IsLocallyControlled())
	{
		KickCameraFOV(8.f);
	}
}

void AJumperCharacter::KickCameraFOV(float DeltaFOV)
{
	TargetFOVOffset = FMath::Max(TargetFOVOffset, DeltaFOV);
}

void AJumperCharacter::TriggerCameraPunch(float Strength)
{
	if (!IsLocallyControlled())
	{
		return;
	}
	CameraPunchStrength = FMath::Max(CameraPunchStrength, Strength);
	CameraPunchTime = 0.22f;
}

void AJumperCharacter::UpdateCameraEffects(float DeltaSeconds)
{
	if (!IsLocallyControlled())
	{
		return;
	}
	UCameraComponent* Cam = CachedCamera.Get();
	if (!Cam)
	{
		Cam = FindComponentByClass<UCameraComponent>();
		if (Cam)
		{
			CachedCamera = Cam;
			BaseCameraFOV = Cam->FieldOfView;
			BaseCameraRelLoc = Cam->GetRelativeLocation();
		}
		else
		{
			return;
		}
	}

	// Keep slight FOV boost while actively plunging in Dash-Down, decay otherwise
	if (IsDashDownActive())
	{
		TargetFOVOffset = FMath::Max(TargetFOVOffset, 7.5f);
	}
	else
	{
		TargetFOVOffset = FMath::FInterpTo(TargetFOVOffset, 0.f, DeltaSeconds, 5.5f);
	}
	CurrentFOVOffset = FMath::FInterpTo(CurrentFOVOffset, TargetFOVOffset, DeltaSeconds, 14.f);
	Cam->SetFieldOfView(BaseCameraFOV + CurrentFOVOffset);

	// Short damped camera impact punch (never alters controller rotation!)
	if (CameraPunchTime > 0.f)
	{
		CameraPunchTime = FMath::Max(0.f, CameraPunchTime - DeltaSeconds);
		const float Alpha = CameraPunchTime / 0.22f;
		const float Amp = CameraPunchStrength * Alpha;
		const FVector ShakeOffset(
			FMath::Sin(AuraSpinTime * 95.f) * Amp * 0.4f,
			FMath::Cos(AuraSpinTime * 115.f) * Amp,
			FMath::Sin(AuraSpinTime * 130.f) * Amp);
		Cam->SetRelativeLocation(BaseCameraRelLoc + ShakeOffset);
	}
	else if (CameraPunchStrength > 0.f)
	{
		CameraPunchStrength = 0.f;
		Cam->SetRelativeLocation(BaseCameraRelLoc);
	}
}
