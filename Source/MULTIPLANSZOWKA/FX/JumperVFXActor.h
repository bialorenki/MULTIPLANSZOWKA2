#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "JumperVFXActor.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Lightweight cosmetic VFX actor (local/client-only, non-replicated) providing crisp stylized
 * glowing shockwave rings, directional dash bursts, and radial spark/orb explosions without
 * external plugin dependencies.
 */
UCLASS()
class MULTIPLANSZOWKA_API AJumperVFXActor : public AActor
{
	GENERATED_BODY()

public:
	AJumperVFXActor();

	virtual void Tick(float DeltaSeconds) override;

	/** Expanding glowing shockwave ring (e.g. Dash-Down impact, Shockwave Slam, Dash ring). */
	static void SpawnRing(
		UWorld* World,
		const FVector& Location,
		const FRotator& Rotation,
		const FLinearColor& Color,
		float StartScale,
		float EndScale,
		float Duration = 0.35f,
		float EmissiveStrength = 10.f);

	/** Radial burst of glowing sparks/orbs flying outward with gravity (e.g. Stomp, Shield break, Pickup, Dash). */
	static void SpawnSparkBurst(
		UWorld* World,
		const FVector& Location,
		const FLinearColor& Color,
		int32 Count = 10,
		float Speed = 420.f,
		float Duration = 0.45f,
		float OrbScale = 0.16f,
		float GravityZ = -900.f);

	/** Shared asset helpers used by VFX actor, PowerUpPad, and JumperCharacter. */
	static UMaterialInterface* GetRingMaterial();
	static UMaterialInterface* GetGlowMaterial();
	static UMaterialInterface* GetShieldMaterial();
	static UStaticMesh* GetPlaneMesh();
	static UStaticMesh* GetSphereMesh();
	static UStaticMesh* GetConeMesh();
	static UStaticMesh* GetCylinderMesh();

private:
	enum class EVFXMode : uint8
	{
		Ring,
		SparkBurst
	};

	struct FSparkParticle
	{
		TObjectPtr<UStaticMeshComponent> Comp;
		FVector Velocity = FVector::ZeroVector;
		float BaseScale = 0.16f;
	};

	void InitRing(const FLinearColor& Color, float InStartScale, float InEndScale, float InDuration, float InEmissive);
	void InitSparkBurst(const FLinearColor& Color, int32 Count, float Speed, float InDuration, float OrbScale, float InGravityZ);

	EVFXMode Mode = EVFXMode::Ring;
	float Elapsed = 0.f;
	float Duration = 0.35f;
	float StartScale = 0.5f;
	float EndScale = 4.f;
	float EmissiveStrength = 10.f;
	float GravityZ = -900.f;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> RingMesh;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DynamicMat;

	TArray<FSparkParticle> Sparks;
};
