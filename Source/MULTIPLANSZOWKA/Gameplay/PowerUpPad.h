#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Gameplay/ArenaTypes.h"
#include "PowerUpPad.generated.h"

class UMaterialInstanceDynamic;
class USoundBase;
class USphereComponent;
class UStaticMeshComponent;

/**
 * Rocket-League-style replicated arena power-up pad.
 * Displays a glowing floor ring + hovering rotating icon when ready, dims while recharging,
 * and grants one of the 4 arena power-ups on server-authoritative overlap.
 */
UCLASS()
class MULTIPLANSZOWKA_API APowerUpPad : public AActor
{
	GENERATED_BODY()

public:
	APowerUpPad();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="PowerUp")
	EJumpPowerUpType PowerUpType = EJumpPowerUpType::TurboOrb;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="PowerUp", meta=(ClampMin="1.0"))
	float RespawnSeconds = 9.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="PowerUp")
	TObjectPtr<USphereComponent> TriggerSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="PowerUp")
	TObjectPtr<UStaticMeshComponent> BaseRingMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="PowerUp")
	TObjectPtr<UStaticMeshComponent> IconMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="PowerUp")
	TObjectPtr<UStaticMeshComponent> AccentRingMesh;

	/** Server: immediately makes the pad available again (called at the start of each round). */
	void ResetPad();

	UFUNCTION(BlueprintPure, Category="PowerUp")
	bool IsAvailable() const { return bIsAvailable; }

	static FLinearColor GetColorForPowerUp(EJumpPowerUpType Type);
	static FString GetDisplayNameForPowerUp(EJumpPowerUpType Type);

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UFUNCTION()
	void OnTriggerOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnRep_IsAvailable();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPickedUpFX(const FVector& Location);

	void HandleRespawnTimer();
	void ConfigureVisualsForType();
	void UpdateAvailabilityVisuals();

	UPROPERTY(ReplicatedUsing=OnRep_IsAvailable)
	bool bIsAvailable = true;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BaseRingMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> IconMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> AccentRingMID;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> PickupSound;

	FTimerHandle RespawnTimerHandle;
	float BobTime = 0.f;
	float BaseIconZ = 75.f;
};
