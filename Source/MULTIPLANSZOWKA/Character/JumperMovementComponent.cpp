#include "Character/JumperMovementComponent.h"
#include "Character/JumperCharacter.h"
#include "GameFramework/Character.h"

UJumperMovementComponent::UJumperMovementComponent()
{
	CurrentTurboEnergy = MaxTurboEnergy;
}

void UJumperMovementComponent::BeginPlay()
{
	Super::BeginPlay();
	BaseJumpZVelocity = JumpZVelocity;
	BaseGravityScale = GravityScale;
	bBaseMovementCaptured = true;
	ResetTurbo();
}

void UJumperMovementComponent::RefillTurboFull()
{
	CurrentTurboEnergy = MaxTurboEnergy;
	TimeSinceTurboUse = TurboRegenDelay;
	DashCooldownRemaining = 0.f;
	if (AJumperCharacter* Jumper = Cast<AJumperCharacter>(CharacterOwner))
	{
		if (Jumper->HasAuthority())
		{
			Jumper->ServerPublishTurboEnergy(CurrentTurboEnergy);
		}
	}
}

void UJumperMovementComponent::ResetTurbo()
{
	CurrentTurboEnergy = MaxTurboEnergy;
	TimeSinceTurboUse = TurboRegenDelay;
	DashCooldownRemaining = 0.f;
	DashDownCooldownRemaining = 0.f;
	bWantsDash = false;
	bWantsDashDown = false;
	SetDashDownState(false);
	if (AJumperCharacter* Jumper = Cast<AJumperCharacter>(CharacterOwner))
	{
		if (Jumper->HasAuthority())
		{
			Jumper->ServerPublishTurboEnergy(CurrentTurboEnergy);
		}
	}
}

void UJumperMovementComponent::ReconcileTurboFromServer(float ServerTurbo)
{
	// Owning client predicts turbo itself; only snap when clearly diverged.
	if (FMath::Abs(ServerTurbo - CurrentTurboEnergy) > 15.f)
	{
		CurrentTurboEnergy = FMath::Clamp(ServerTurbo, 0.f, MaxTurboEnergy);
	}
}

void UJumperMovementComponent::SetJetpackThrustInput(bool bPressed)
{
	bWantsJetpackThrust = bPressed;
}

bool UJumperMovementComponent::RequestDash()
{
	// Validate locally first so a saved move never carries an unaffordable dash.
	if (!CanDash())
	{
		return false;
	}
	bWantsDash = true;
	return true;
}

bool UJumperMovementComponent::RequestDashDown()
{
	if (!CanDashDown())
	{
		return false;
	}
	bWantsDashDown = true;
	return true;
}

void UJumperMovementComponent::CancelDashDown()
{
	bWantsDashDown = false;
	SetDashDownState(false);
}

bool UJumperMovementComponent::CanDash() const
{
	if (!CharacterOwner || IsOwnerArenaFrozen() || bDashDownActive)
	{
		return false;
	}
	if (CurrentTurboEnergy < DashTurboCost || DashCooldownRemaining > 0.f)
	{
		return false;
	}
	if (IsFalling())
	{
		return true;
	}
	return bAllowGroundDash && IsMovingOnGround();
}

bool UJumperMovementComponent::CanDashDown() const
{
	if (!CharacterOwner || IsOwnerArenaFrozen() || bDashDownActive)
	{
		return false;
	}
	if (!IsFalling())
	{
		return false;
	}
	if (DashDownCooldownRemaining > 0.f || CurrentTurboEnergy < DashDownTurboCost)
	{
		return false;
	}
	return true;
}

bool UJumperMovementComponent::IsOwnerArenaFrozen() const
{
	const AJumperCharacter* Jumper = Cast<AJumperCharacter>(CharacterOwner);
	return Jumper && Jumper->IsArenaFrozen();
}

float UJumperMovementComponent::GetMaxSpeed() const
{
	if (IsOwnerArenaFrozen())
	{
		return 0.f;
	}
	return Super::GetMaxSpeed();
}

bool UJumperMovementComponent::CanAttemptJump() const
{
	if (IsOwnerArenaFrozen() || bDashDownActive)
	{
		return false;
	}
	return Super::CanAttemptJump();
}

void UJumperMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);
	bWantsJetpackThrust = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
	bWantsDash = (Flags & FSavedMove_Character::FLAG_Custom_1) != 0;
	bWantsDashDown = (Flags & FSavedMove_Character::FLAG_Custom_2) != 0;
}

void UJumperMovementComponent::ApplyDashVelocity()
{
	FVector Dir = Acceleration.GetSafeNormal2D();
	if (Dir.IsNearlyZero() && UpdatedComponent)
	{
		Dir = UpdatedComponent->GetForwardVector().GetSafeNormal2D();
	}
	const float NewZ = FMath::Max(Velocity.Z, DashVerticalSpeed);
	Velocity = Dir * DashHorizontalSpeed;
	Velocity.Z = NewZ;
	if (IsMovingOnGround() && NewZ > 0.f)
	{
		SetMovementMode(MOVE_Falling);
	}
}

void UJumperMovementComponent::ApplyDashDownVelocity()
{
	Acceleration = FVector::ZeroVector;
	Velocity.X = 0.f;
	Velocity.Y = 0.f;
	Velocity.Z = FMath::Min(Velocity.Z, -DashDownSpeed);
}

void UJumperMovementComponent::SetThrustingState(bool bNewThrusting)
{
	if (bJetpackThrustingNow == bNewThrusting)
	{
		return;
	}
	bJetpackThrustingNow = bNewThrusting;
	if (AJumperCharacter* Jumper = Cast<AJumperCharacter>(CharacterOwner))
	{
		Jumper->NotifyJetpackThrustChanged(bNewThrusting);
	}
}

void UJumperMovementComponent::SetDashDownState(bool bNewActive)
{
	if (bDashDownActive == bNewActive)
	{
		return;
	}
	bDashDownActive = bNewActive;
	if (AJumperCharacter* Jumper = Cast<AJumperCharacter>(CharacterOwner))
	{
		Jumper->NotifyDashDownChanged(bNewActive);
	}
}

void UJumperMovementComponent::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
	if (bDashDownActive && IsFalling())
	{
		Acceleration = FVector::ZeroVector;
		Velocity.X = 0.f;
		Velocity.Y = 0.f;
		Velocity.Z = FMath::Min(Velocity.Z, -DashDownSpeed);
		return;
	}
	Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
}

void UJumperMovementComponent::OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PreviousMovementMode, PreviousCustomMode);
	AJumperCharacter* Jumper = Cast<AJumperCharacter>(CharacterOwner);
	if (MovementMode != MOVE_Falling && bDashDownActive)
	{
		const bool bLandedOnSurface = (PreviousMovementMode == MOVE_Falling)
			&& (MovementMode == MOVE_Walking || MovementMode == MOVE_NavWalking);
		SetDashDownState(false);
		if (!CharacterOwner || !CharacterOwner->bClientUpdating)
		{
			DashDownCooldownRemaining = DashDownCooldown;
			if (bLandedOnSurface && Jumper)
			{
				Jumper->NotifyDashDownLanded();
			}
		}
	}
	else if (PreviousMovementMode == MOVE_Walking && MovementMode == MOVE_Falling && Velocity.Z > 350.f)
	{
		if (Jumper && !Jumper->bClientUpdating && Jumper->HasSuperSpring())
		{
			Jumper->NotifySuperSpringJumped();
		}
	}
}

void UJumperMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

	AJumperCharacter* Jumper = Cast<AJumperCharacter>(CharacterOwner);
	if (!Jumper)
	{
		return;
	}

	PreMoveVelocityZ = Velocity.Z;

	// While replaying saved moves after a correction, re-apply the physical effect only;
	// resources (turbo / cooldown) were already paid when the move first ran.
	const bool bReplaying = CharacterOwner->bClientUpdating;
	const bool bFrozen = Jumper->IsArenaFrozen() || MovementMode == MOVE_None;

	if (bFrozen)
	{
		Velocity.X = 0.f;
		Velocity.Y = 0.f;
		bWantsDash = false;
		bWantsDashDown = false;
		SetDashDownState(false);
	}

	if (bDashDownActive && !IsFalling())
	{
		SetDashDownState(false);
	}

	// ---- Dash-Down (committed vertical slam until surface / stomp / KillZ) ----
	if (bWantsDashDown)
	{
		bWantsDashDown = false;
		if (bReplaying)
		{
			if (IsFalling() && !bFrozen)
			{
				bDashDownActive = true;
				ApplyDashDownVelocity();
			}
		}
		else if (CanDashDown())
		{
			SetDashDownState(true);
			ApplyDashDownVelocity();
			if (DashDownTurboCost > 0.f)
			{
				CurrentTurboEnergy = FMath::Max(0.f, CurrentTurboEnergy - DashDownTurboCost);
				TimeSinceTurboUse = 0.f;
			}
		}
	}

	if (bDashDownActive && IsFalling() && !bFrozen)
	{
		// Lock pure vertical plunge and block horizontal dash / jetpack escape.
		ApplyDashDownVelocity();
		bWantsDash = false;
	}

	// ---- Dash (one-shot) ----
	if (bWantsDash)
	{
		bWantsDash = false;
		if (bReplaying)
		{
			if (!bDashDownActive)
			{
				ApplyDashVelocity();
			}
		}
		else if (CanDash())
		{
			ApplyDashVelocity();
			CurrentTurboEnergy = FMath::Max(0.f, CurrentTurboEnergy - DashTurboCost);
			TimeSinceTurboUse = 0.f;
			DashCooldownRemaining = DashCooldown;
			Jumper->NotifyDashPerformed();
		}
	}

	// Apply Super Spring power-up modifiers deterministically on server & owning client.
	const bool bSuperSpring = Jumper->HasSuperSpring();
	if (bBaseMovementCaptured)
	{
		JumpZVelocity = bSuperSpring ? (BaseJumpZVelocity * SuperSpringJumpMultiplier) : BaseJumpZVelocity;
		GravityScale = bSuperSpring ? (BaseGravityScale * SuperSpringGravityScale) : BaseGravityScale;
	}

	// ---- Jetpack (held) ----
	const float ActiveJetpackAccel = bSuperSpring ? (JetpackThrustAccel * SuperSpringJetpackMultiplier) : JetpackThrustAccel;
	const float ActiveJetpackMaxRise = bSuperSpring ? (JetpackMaxRiseSpeed * SuperSpringJetpackMultiplier) : JetpackMaxRiseSpeed;
	const bool bCanMoveMode = IsFalling() || IsMovingOnGround();
	const bool bThrustNow = bWantsJetpackThrust && !bFrozen && !bDashDownActive && bCanMoveMode && (bReplaying || CurrentTurboEnergy > 0.f);
	if (bThrustNow)
	{
		if (IsMovingOnGround())
		{
			Velocity.Z = FMath::Max(Velocity.Z, 150.f);
			SetMovementMode(MOVE_Falling);
		}
		if (Velocity.Z < ActiveJetpackMaxRise)
		{
			Velocity.Z = FMath::Min(Velocity.Z + ActiveJetpackAccel * DeltaSeconds, ActiveJetpackMaxRise);
		}
		if (!bReplaying)
		{
			CurrentTurboEnergy = FMath::Max(0.f, CurrentTurboEnergy - JetpackThrustTurboPerSecond * DeltaSeconds);
			TimeSinceTurboUse = 0.f;
		}
	}

	if (bReplaying)
	{
		return;
	}

	// ---- Regen / cooldown ----
	if (!bThrustNow)
	{
		TimeSinceTurboUse += DeltaSeconds;
		if (TimeSinceTurboUse >= TurboRegenDelay)
		{
			CurrentTurboEnergy = FMath::Min(MaxTurboEnergy, CurrentTurboEnergy + TurboRegenPerSecond * DeltaSeconds);
		}
	}
	DashCooldownRemaining = FMath::Max(0.f, DashCooldownRemaining - DeltaSeconds);
	DashDownCooldownRemaining = FMath::Max(0.f, DashDownCooldownRemaining - DeltaSeconds);

	SetThrustingState(bThrustNow);

	if (Jumper->HasAuthority())
	{
		Jumper->ServerPublishTurboEnergy(CurrentTurboEnergy);
	}
}

FNetworkPredictionData_Client* UJumperMovementComponent::GetPredictionData_Client() const
{
	if (ClientPredictionData == nullptr)
	{
		UJumperMovementComponent* MutableThis = const_cast<UJumperMovementComponent*>(this);
		MutableThis->ClientPredictionData = new FNetworkPredictionData_Client_Jumper(*this);
		MutableThis->ClientPredictionData->MaxSmoothNetUpdateDist = 92.f;
		MutableThis->ClientPredictionData->NoSmoothNetUpdateDist = 140.f;
	}
	return ClientPredictionData;
}

// ------------------------------------------------------------------------------------------------
// Saved move
// ------------------------------------------------------------------------------------------------

void FSavedMove_Jumper::Clear()
{
	Super::Clear();
	bSavedWantsJetpack = 0;
	bSavedWantsDash = 0;
	bSavedWantsDashDown = 0;
	bSavedDashDownActive = 0;
}

uint8 FSavedMove_Jumper::GetCompressedFlags() const
{
	uint8 Result = Super::GetCompressedFlags();
	if (bSavedWantsJetpack)
	{
		Result |= FLAG_Custom_0;
	}
	if (bSavedWantsDash)
	{
		Result |= FLAG_Custom_1;
	}
	if (bSavedWantsDashDown)
	{
		Result |= FLAG_Custom_2;
	}
	if (bSavedDashDownActive)
	{
		Result |= FLAG_Custom_3;
	}
	return Result;
}

bool FSavedMove_Jumper::CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const
{
	const FSavedMove_Jumper* Other = static_cast<const FSavedMove_Jumper*>(NewMove.Get());
	if (!Other)
	{
		return false;
	}
	if (bSavedWantsJetpack != Other->bSavedWantsJetpack)
	{
		return false;
	}
	if (bSavedWantsDash || Other->bSavedWantsDash)
	{
		return false;
	}
	if (bSavedWantsDashDown || Other->bSavedWantsDashDown)
	{
		return false;
	}
	if (bSavedDashDownActive != Other->bSavedDashDownActive)
	{
		return false;
	}
	return Super::CanCombineWith(NewMove, InCharacter, MaxDelta);
}

void FSavedMove_Jumper::SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData)
{
	Super::SetMoveFor(C, InDeltaTime, NewAccel, ClientData);
	if (const UJumperMovementComponent* Move = C ? Cast<UJumperMovementComponent>(C->GetCharacterMovement()) : nullptr)
	{
		bSavedWantsJetpack = Move->bWantsJetpackThrust ? 1 : 0;
		bSavedWantsDash = Move->bWantsDash ? 1 : 0;
		bSavedWantsDashDown = Move->bWantsDashDown ? 1 : 0;
		bSavedDashDownActive = Move->bDashDownActive ? 1 : 0;
	}
}

void FSavedMove_Jumper::PrepMoveFor(ACharacter* C)
{
	Super::PrepMoveFor(C);
	if (UJumperMovementComponent* Move = C ? Cast<UJumperMovementComponent>(C->GetCharacterMovement()) : nullptr)
	{
		Move->bWantsJetpackThrust = bSavedWantsJetpack != 0;
		Move->bWantsDash = bSavedWantsDash != 0;
		Move->bWantsDashDown = bSavedWantsDashDown != 0;
		Move->bDashDownActive = bSavedDashDownActive != 0;
	}
}

bool FSavedMove_Jumper::IsImportantMove(const FSavedMovePtr& LastAckedMove) const
{
	if (bSavedWantsDash || bSavedWantsDashDown)
	{
		return true;
	}
	if (const FSavedMove_Jumper* Acked = static_cast<const FSavedMove_Jumper*>(LastAckedMove.Get()))
	{
		if (Acked->bSavedWantsJetpack != bSavedWantsJetpack || Acked->bSavedDashDownActive != bSavedDashDownActive)
		{
			return true;
		}
	}
	return Super::IsImportantMove(LastAckedMove);
}

FNetworkPredictionData_Client_Jumper::FNetworkPredictionData_Client_Jumper(const UCharacterMovementComponent& ClientMovement)
	: Super(ClientMovement)
{
}

FSavedMovePtr FNetworkPredictionData_Client_Jumper::AllocateNewMove()
{
	return FSavedMovePtr(new FSavedMove_Jumper());
}
