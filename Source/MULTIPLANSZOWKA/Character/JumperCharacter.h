#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "JumperCharacter.generated.h"

class UAnimMontage;
class UAnimSequenceBase;
class UBoxComponent;
class UInputAction;
class UJumperMovementComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPrimitiveComponent;
struct FInputActionValue;

/**
 * Native base for BP_Character_Jumper.
 * Server-authoritative head-stomp, death/respawn state, spawn protection, round freeze,
 * plus native Dash/Jetpack input bound to the client-predicted UJumperMovementComponent.
 *
 * Blueprint collision safety: does NOT declare TurboCurrent, TurboMax, TurboRegenRate, TurboJumpCost, TurboJumpSpeed,
 * JetpackAcceleration, JetpackTurboCostPerSecond, bJetpackHeld, UpdateJetpack, Server_SetJetpackHeld, Server_TurboJump,
 * Move, Aim, MyCharacter, CharMoveComp, CameraBoom, FollowCamera.
 */
UCLASS()
class MULTIPLANSZOWKA_API AJumperCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AJumperCharacter(const FObjectInitializer& ObjectInitializer);

	// ---- Components ----
	/** Overlap-only sensor above the capsule; another Jumper falling into it stomps this one. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Jumper|Stomp")
	TObjectPtr<UBoxComponent> HeadStompZone;

	// ---- Input ----
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Jumper|Input")
	TObjectPtr<UInputAction> DashInputAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Jumper|Input")
	TObjectPtr<UInputAction> JetpackInputAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Jumper|Input")
	TObjectPtr<UInputAction> DashDownInputAction;

	/** When false, Dash/Jetpack/DashDown input is left to Blueprint (call the movement component API yourself). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Jumper|Input")
	bool bUseNativeAbilityInput = true;

	// ---- Stomp tuning ----
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Jumper|Stomp")
	float StompMinDownSpeed = 120.f;

	/** Attacker feet must be above VictimCenterZ + VictimHalfHeight * this ("upper torso"). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Jumper|Stomp")
	float StompHeadHeightFraction = 0.4f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Jumper|Stomp")
	float StompBounceVelocity = 900.f;

	/** Mesh Z scale multiplier applied to a stomped victim. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Jumper|Stomp")
	float StompSquashScaleZ = 0.2f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Jumper|Stomp")
	float SpawnProtectionBlinkInterval = 0.12f;

	// ---- Animation / FX ----
	/** Looping pose/animation played on DefaultSlot while Dash-Down is active. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Jumper|FX")
	TObjectPtr<UAnimSequenceBase> DashDownAnimation;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Jumper|FX")
	FName DashDownAnimSlotName = TEXT("DefaultSlot");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Jumper|FX", meta=(ClampMin="0"))
	float DashDownAnimBlendIn = 0.08f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Jumper|FX", meta=(ClampMin="0"))
	float DashDownAnimBlendOut = 0.12f;

	/** Optional explicit material overrides indexed by PlayerColorIndex (otherwise dynamic tinting is applied). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Jumper|FX")
	TArray<TObjectPtr<UMaterialInterface>> PlayerColorMaterials;

	/** Applies this player's assigned PlayerState color to the character mesh materials. */
	UFUNCTION(BlueprintCallable, Category="Jumper|FX")
	void ApplyPlayerColor();

	// ---- Queries ----
	UFUNCTION(BlueprintPure, Category="Jumper")
	UJumperMovementComponent* GetJumperMovement() const;

	UFUNCTION(BlueprintPure, Category="Jumper|Turbo")
	float GetTurboEnergyPercent() const;

	UFUNCTION(BlueprintPure, Category="Jumper|Turbo")
	float GetReplicatedTurboEnergy() const { return TurboEnergy; }

	UFUNCTION(BlueprintPure, Category="Jumper|Stomp")
	bool IsStompDead() const { return bStompDead; }

	UFUNCTION(BlueprintPure, Category="Jumper|Stomp")
	bool IsSpawnProtected() const { return bSpawnProtected; }

	UFUNCTION(BlueprintPure, Category="Jumper|Abilities")
	bool IsJetpackThrusting() const;

	UFUNCTION(BlueprintPure, Category="Jumper|Abilities")
	bool IsDashDownActive() const;

	UFUNCTION(BlueprintPure, Category="Jumper|Round")
	bool IsArenaFrozen() const { return bArenaFrozen; }

	// ---- Server-side control (called by AArenaGameMode) ----
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Jumper|Round")
	void SetArenaFrozen(bool bNewFrozen);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Jumper|Stomp")
	void GrantSpawnProtection(float DurationSeconds);

	/** Server: kill this character by stomp. */
	void HandleStompedBy(AJumperCharacter* Attacker);

	/** Server: validates and executes Attacker stomping Victim. Returns true on kill. */
	static bool TryExecuteStomp(AJumperCharacter* Attacker, AJumperCharacter* Victim);

	// ---- Called by UJumperMovementComponent ----
	void ServerPublishTurboEnergy(float NewValue);
	void NotifyJetpackThrustChanged(bool bThrusting);
	void NotifyDashPerformed();
	void NotifyDashDownChanged(bool bActive);

	// ---- Blueprint cosmetic hooks ----
	UFUNCTION(BlueprintImplementableEvent, Category="Jumper|FX")
	void ReceiveStomped(AJumperCharacter* Killer);

	UFUNCTION(BlueprintImplementableEvent, Category="Jumper|FX")
	void ReceiveStompedEnemy(AJumperCharacter* Victim);

	UFUNCTION(BlueprintImplementableEvent, Category="Jumper|FX")
	void ReceiveDashed();

	UFUNCTION(BlueprintImplementableEvent, Category="Jumper|FX")
	void ReceiveDashDownChanged(bool bActive);

	UFUNCTION(BlueprintImplementableEvent, Category="Jumper|FX")
	void ReceiveJetpackThrustChanged(bool bActive);

	UFUNCTION(BlueprintImplementableEvent, Category="Jumper|FX")
	void ReceiveSpawnProtectionChanged(bool bActive);

	// AActor / ACharacter
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved,
		FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit) override;
	virtual void FellOutOfWorld(const UDamageType& DmgType) override;

protected:
	UFUNCTION()
	void OnHeadStompZoneOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	void OnDashInput(const FInputActionValue& Value);
	void OnDashDownInput(const FInputActionValue& Value);
	void OnJetpackPressed(const FInputActionValue& Value);
	void OnJetpackReleased(const FInputActionValue& Value);

	UFUNCTION(Client, Reliable)
	void ClientStompBounce(float BounceVelocityZ);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastStompedEnemyFX(AJumperCharacter* Victim);

	UFUNCTION()
	void OnRep_TurboEnergy();

	UFUNCTION()
	void OnRep_JetpackThrusting();

	UFUNCTION()
	void OnRep_DashDownActive();

	UFUNCTION()
	void OnRep_StompDead();

	UFUNCTION()
	void OnRep_SpawnProtected();

	UFUNCTION()
	void OnRep_ArenaFrozen();

	void ApplyDeadState();
	void ApplySpawnProtectionVisuals();
	void UpdateDashDownAnimation(bool bActive);
	void TickSpawnProtectionBlink();
	void ClearSpawnProtection();
	void PositionHeadStompZone();

	/** Server-authoritative turbo, replicated to the owner for HUD reconciliation. */
	UPROPERTY(ReplicatedUsing=OnRep_TurboEnergy)
	float TurboEnergy = 100.f;

	/** For jetpack FX on other clients (owner/server already know). */
	UPROPERTY(ReplicatedUsing=OnRep_JetpackThrusting)
	bool bJetpackThrusting = false;

	/** For Dash-Down FX on other clients (owner/server already know). */
	UPROPERTY(ReplicatedUsing=OnRep_DashDownActive)
	bool bDashDownActive = false;

	UPROPERTY(ReplicatedUsing=OnRep_StompDead)
	bool bStompDead = false;

	UPROPERTY(Replicated)
	TObjectPtr<AJumperCharacter> StompKiller;

	UPROPERTY(ReplicatedUsing=OnRep_SpawnProtected)
	bool bSpawnProtected = false;

	UPROPERTY(ReplicatedUsing=OnRep_ArenaFrozen)
	bool bArenaFrozen = false;

	FTimerHandle SpawnProtectionTimer;
	FTimerHandle SpawnProtectionBlinkTimer;
	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveDashDownMontage;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> DynamicColorMaterials;
	FVector OriginalMeshScale = FVector::OneVector;
	bool bDeadStateApplied = false;
	bool bBlinkVisible = true;
};
