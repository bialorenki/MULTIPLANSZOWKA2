#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "JumperMovementComponent.generated.h"

class AJumperCharacter;

/**
 * Client-predicted Dash (FLAG_Custom_1, one-shot), Jetpack thrust (FLAG_Custom_0, held),
 * and vertical Dash-Down / Ground Pound (FLAG_Custom_2 one-shot, FLAG_Custom_3 active state).
 * Simulation runs identically on the owning client and on the server.
 * NOTE: intentionally avoids every BP_Character_Jumper member name (TurboCurrent, TurboMax, JetpackAcceleration, ...).
 */
UCLASS(ClassGroup=(Jumper), meta=(BlueprintSpawnableComponent))
class MULTIPLANSZOWKA_API UJumperMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

	friend class FSavedMove_Jumper;

public:
	UJumperMovementComponent();

	// ---- Turbo ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jumper|Turbo", meta=(ClampMin="1"))
	float MaxTurboEnergy = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jumper|Turbo", meta=(ClampMin="0"))
	float TurboRegenPerSecond = 25.f;

	/** Seconds without spending turbo before regeneration starts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jumper|Turbo", meta=(ClampMin="0"))
	float TurboRegenDelay = 0.6f;

	// ---- Dash ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jumper|Dash", meta=(ClampMin="0"))
	float DashTurboCost = 35.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jumper|Dash", meta=(ClampMin="0"))
	float DashHorizontalSpeed = 1600.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jumper|Dash", meta=(ClampMin="0"))
	float DashVerticalSpeed = 200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jumper|Dash", meta=(ClampMin="0"))
	float DashCooldown = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jumper|Dash")
	bool bAllowGroundDash = true;

	// ---- Jetpack ----
	/** Upward acceleration in cm/s^2 while thrusting (must exceed gravity, ~980). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jumper|Jetpack", meta=(ClampMin="0"))
	float JetpackThrustAccel = 2600.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jumper|Jetpack", meta=(ClampMin="0"))
	float JetpackThrustTurboPerSecond = 35.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jumper|Jetpack", meta=(ClampMin="0"))
	float JetpackMaxRiseSpeed = 650.f;

	// ---- Dash-Down (Ground Pound) ----
	/** Vertical plunge speed in cm/s straight down until landing, stomping an enemy, or hitting KillZ. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jumper|DashDown", meta=(ClampMin="100"))
	float DashDownSpeed = 2200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jumper|DashDown", meta=(ClampMin="0"))
	float DashDownTurboCost = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jumper|DashDown", meta=(ClampMin="0"))
	float DashDownCooldown = 0.2f;

	// ---- Super Spring Power-Up ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jumper|PowerUp", meta=(ClampMin="1.0"))
	float SuperSpringJumpMultiplier = 1.42f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jumper|PowerUp", meta=(ClampMin="1.0"))
	float SuperSpringJetpackMultiplier = 1.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jumper|PowerUp", meta=(ClampMin="0.2", ClampMax="1.0"))
	float SuperSpringGravityScale = 0.78f;

	// ---- API ----
	UFUNCTION(BlueprintCallable, Category="Jumper|Abilities")
	void SetJetpackThrustInput(bool bPressed);

	/** Dash along current movement input (or facing direction when there is no input). */
	UFUNCTION(BlueprintCallable, Category="Jumper|Abilities")
	bool RequestDash();

	/** Trigger a committed vertical Dash-Down while airborne (cancels horizontal speed and blocks jetpack/dash until landing). */
	UFUNCTION(BlueprintCallable, Category="Jumper|Abilities")
	bool RequestDashDown();

	/** Cancels an active Dash-Down (e.g. on stomp bounce, death, or round freeze). */
	UFUNCTION(BlueprintCallable, Category="Jumper|Abilities")
	void CancelDashDown();

	UFUNCTION(BlueprintPure, Category="Jumper|Turbo")
	float GetTurboEnergy() const { return CurrentTurboEnergy; }

	UFUNCTION(BlueprintPure, Category="Jumper|Turbo")
	float GetTurboPercent() const { return MaxTurboEnergy > 0.f ? FMath::Clamp(CurrentTurboEnergy / MaxTurboEnergy, 0.f, 1.f) : 0.f; }

	UFUNCTION(BlueprintPure, Category="Jumper|Abilities")
	bool IsJetpackThrusting() const { return bJetpackThrustingNow; }

	UFUNCTION(BlueprintPure, Category="Jumper|Abilities")
	bool IsDashDownActive() const { return bDashDownActive; }

	UFUNCTION(BlueprintPure, Category="Jumper|Abilities")
	bool CanDash() const;

	UFUNCTION(BlueprintPure, Category="Jumper|Abilities")
	bool CanDashDown() const;

	/** Restores full turbo and clears cooldowns (server on spawn; also runs locally on BeginPlay). */
	void ResetTurbo();

	/** Instant 100% turbo refill (Turbo Orb power-up) without cancelling active moves. */
	void RefillTurboFull();

	/** Owning client reconciliation with the server-replicated turbo value. */
	void ReconcileTurboFromServer(float ServerTurbo);

	/** Fall speed recorded before the last movement step (stomp validation uses it after landing zeroes Velocity). */
	float GetPreMoveVelocityZ() const { return PreMoveVelocityZ; }

	// UCharacterMovementComponent
	virtual void BeginPlay() override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
	virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;
	virtual void OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode) override;
	virtual float GetMaxSpeed() const override;
	virtual bool CanAttemptJump() const override;

protected:
	bool IsOwnerArenaFrozen() const;
	void ApplyDashVelocity();
	void ApplyDashDownVelocity();
	void SetThrustingState(bool bNewThrusting);
	void SetDashDownState(bool bNewActive);

	/** Input state (captured into saved moves / compressed flags). */
	bool bWantsJetpackThrust = false;
	bool bWantsDash = false;
	bool bWantsDashDown = false;
	bool bDashDownActive = false;

	float CurrentTurboEnergy = 100.f;
	float TimeSinceTurboUse = 0.f;
	float DashCooldownRemaining = 0.f;
	float DashDownCooldownRemaining = 0.f;
	float PreMoveVelocityZ = 0.f;
	float BaseJumpZVelocity = 0.f;
	float BaseGravityScale = 1.f;
	bool bBaseMovementCaptured = false;
	bool bJetpackThrustingNow = false;
};

/** Saved move carrying the Jumper ability inputs. */
class MULTIPLANSZOWKA_API FSavedMove_Jumper : public FSavedMove_Character
{
public:
	typedef FSavedMove_Character Super;

	uint8 bSavedWantsJetpack : 1;
	uint8 bSavedWantsDash : 1;
	uint8 bSavedWantsDashDown : 1;
	uint8 bSavedDashDownActive : 1;

	FSavedMove_Jumper() : bSavedWantsJetpack(0), bSavedWantsDash(0), bSavedWantsDashDown(0), bSavedDashDownActive(0) {}

	virtual void Clear() override;
	virtual uint8 GetCompressedFlags() const override;
	virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override;
	virtual void SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override;
	virtual void PrepMoveFor(ACharacter* C) override;
	virtual bool IsImportantMove(const FSavedMovePtr& LastAckedMove) const override;
};

class MULTIPLANSZOWKA_API FNetworkPredictionData_Client_Jumper : public FNetworkPredictionData_Client_Character
{
public:
	typedef FNetworkPredictionData_Client_Character Super;

	explicit FNetworkPredictionData_Client_Jumper(const UCharacterMovementComponent& ClientMovement);

	virtual FSavedMovePtr AllocateNewMove() override;
};
