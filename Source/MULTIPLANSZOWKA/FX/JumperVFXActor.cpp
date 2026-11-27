#include "FX/JumperVFXActor.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

AJumperVFXActor::AJumperVFXActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
	SetCanBeDamaged(false);

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

UMaterialInterface* AJumperVFXActor::GetRingMaterial()
{
	static TWeakObjectPtr<UMaterialInterface> Cached;
	if (!Cached.IsValid())
	{
		Cached = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/VFX/M_JumperVFX_Ring.M_JumperVFX_Ring"));
		if (!Cached.IsValid())
		{
			Cached = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		}
	}
	return Cached.Get();
}

UMaterialInterface* AJumperVFXActor::GetGlowMaterial()
{
	static TWeakObjectPtr<UMaterialInterface> Cached;
	if (!Cached.IsValid())
	{
		Cached = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/VFX/M_JumperVFX_Glow.M_JumperVFX_Glow"));
		if (!Cached.IsValid())
		{
			Cached = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		}
	}
	return Cached.Get();
}

UMaterialInterface* AJumperVFXActor::GetShieldMaterial()
{
	static TWeakObjectPtr<UMaterialInterface> Cached;
	if (!Cached.IsValid())
	{
		Cached = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/VFX/M_JumperVFX_Shield.M_JumperVFX_Shield"));
		if (!Cached.IsValid())
		{
			Cached = GetGlowMaterial();
		}
	}
	return Cached.Get();
}

UStaticMesh* AJumperVFXActor::GetPlaneMesh()
{
	static TWeakObjectPtr<UStaticMesh> Cached;
	if (!Cached.IsValid())
	{
		Cached = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	}
	return Cached.Get();
}

UStaticMesh* AJumperVFXActor::GetSphereMesh()
{
	static TWeakObjectPtr<UStaticMesh> Cached;
	if (!Cached.IsValid())
	{
		Cached = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	}
	return Cached.Get();
}

UStaticMesh* AJumperVFXActor::GetConeMesh()
{
	static TWeakObjectPtr<UStaticMesh> Cached;
	if (!Cached.IsValid())
	{
		Cached = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	}
	return Cached.Get();
}

UStaticMesh* AJumperVFXActor::GetCylinderMesh()
{
	static TWeakObjectPtr<UStaticMesh> Cached;
	if (!Cached.IsValid())
	{
		Cached = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	}
	return Cached.Get();
}

void AJumperVFXActor::SpawnRing(
	UWorld* World,
	const FVector& Location,
	const FRotator& Rotation,
	const FLinearColor& Color,
	float StartScale,
	float EndScale,
	float Duration,
	float EmissiveStrength)
{
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AJumperVFXActor* Actor = World->SpawnActor<AJumperVFXActor>(AJumperVFXActor::StaticClass(), Location, Rotation, Params))
	{
		Actor->InitRing(Color, StartScale, EndScale, Duration, EmissiveStrength);
	}
}

void AJumperVFXActor::SpawnSparkBurst(
	UWorld* World,
	const FVector& Location,
	const FLinearColor& Color,
	int32 Count,
	float Speed,
	float Duration,
	float OrbScale,
	float GravityZ)
{
	if (!World || World->GetNetMode() == NM_DedicatedServer || Count <= 0)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AJumperVFXActor* Actor = World->SpawnActor<AJumperVFXActor>(AJumperVFXActor::StaticClass(), Location, FRotator::ZeroRotator, Params))
	{
		Actor->InitSparkBurst(Color, Count, Speed, Duration, OrbScale, GravityZ);
	}
}

void AJumperVFXActor::InitRing(const FLinearColor& Color, float InStartScale, float InEndScale, float InDuration, float InEmissive)
{
	Mode = EVFXMode::Ring;
	Elapsed = 0.f;
	Duration = FMath::Max(0.05f, InDuration);
	StartScale = InStartScale;
	EndScale = InEndScale;
	EmissiveStrength = InEmissive;

	UStaticMesh* PlaneMesh = GetPlaneMesh();
	UMaterialInterface* RingMat = GetRingMaterial();
	if (!PlaneMesh || !RingMat)
	{
		Destroy();
		return;
	}

	RingMesh = NewObject<UStaticMeshComponent>(this);
	RingMesh->SetStaticMesh(PlaneMesh);
	RingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RingMesh->SetCastShadow(false);
	RingMesh->SetupAttachment(RootComponent);
	RingMesh->RegisterComponent();
	RingMesh->SetWorldScale3D(FVector(StartScale, StartScale, 1.f));

	DynamicMat = RingMesh->CreateAndSetMaterialInstanceDynamicFromMaterial(0, RingMat);
	if (DynamicMat)
	{
		DynamicMat->SetVectorParameterValue(TEXT("Color"), Color);
		DynamicMat->SetScalarParameterValue(TEXT("EmissiveStrength"), EmissiveStrength);
		DynamicMat->SetScalarParameterValue(TEXT("Opacity"), 0.95f);
		DynamicMat->SetScalarParameterValue(TEXT("InnerRadius"), 0.34f);
		DynamicMat->SetScalarParameterValue(TEXT("OuterRadius"), 0.49f);
	}
}

void AJumperVFXActor::InitSparkBurst(const FLinearColor& Color, int32 Count, float Speed, float InDuration, float OrbScale, float InGravityZ)
{
	Mode = EVFXMode::SparkBurst;
	Elapsed = 0.f;
	Duration = FMath::Max(0.05f, InDuration);
	GravityZ = InGravityZ;

	UStaticMesh* SphereMesh = GetSphereMesh();
	UMaterialInterface* GlowMat = GetGlowMaterial();
	if (!SphereMesh || !GlowMat)
	{
		Destroy();
		return;
	}

	DynamicMat = UMaterialInstanceDynamic::Create(GlowMat, this);
	if (DynamicMat)
	{
		DynamicMat->SetVectorParameterValue(TEXT("Color"), Color);
		DynamicMat->SetScalarParameterValue(TEXT("EmissiveStrength"), 9.f);
		DynamicMat->SetScalarParameterValue(TEXT("Opacity"), 0.95f);
	}

	const int32 ClampedCount = FMath::Clamp(Count, 1, 24);
	Sparks.Reserve(ClampedCount);
	for (int32 i = 0; i < ClampedCount; ++i)
	{
		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this);
		Comp->SetStaticMesh(SphereMesh);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCastShadow(false);
		if (DynamicMat)
		{
			Comp->SetMaterial(0, DynamicMat);
		}
		Comp->SetupAttachment(RootComponent);
		Comp->RegisterComponent();

		const float Angle = (2.f * PI * i) / ClampedCount + FMath::FRandRange(-0.25f, 0.25f);
		const float Elev = FMath::FRandRange(0.15f, 0.85f);
		const FVector Dir(FMath::Cos(Angle) * FMath::Cos(Elev), FMath::Sin(Angle) * FMath::Cos(Elev), FMath::Sin(Elev));
		const float ThisSpeed = Speed * FMath::FRandRange(0.65f, 1.25f);
		const float ThisScale = OrbScale * FMath::FRandRange(0.7f, 1.3f);

		Comp->SetRelativeScale3D(FVector(ThisScale));

		FSparkParticle P;
		P.Comp = Comp;
		P.Velocity = Dir * ThisSpeed;
		P.BaseScale = ThisScale;
		Sparks.Add(P);
	}
}

void AJumperVFXActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Elapsed += DeltaSeconds;
	const float Alpha = FMath::Clamp(Elapsed / Duration, 0.f, 1.f);
	if (Alpha >= 1.f)
	{
		Destroy();
		return;
	}

	if (Mode == EVFXMode::Ring)
	{
		const float Eased = 1.f - FMath::Pow(1.f - Alpha, 2.5f);
		const float CurScale = FMath::Lerp(StartScale, EndScale, Eased);
		if (RingMesh)
		{
			RingMesh->SetWorldScale3D(FVector(CurScale, CurScale, 1.f));
		}
		if (DynamicMat)
		{
			const float Fade = 1.f - Alpha;
			DynamicMat->SetScalarParameterValue(TEXT("Opacity"), Fade * 0.95f);
			DynamicMat->SetScalarParameterValue(TEXT("EmissiveStrength"), EmissiveStrength * Fade);
			// Ring gets slightly thinner as it expands
			DynamicMat->SetScalarParameterValue(TEXT("InnerRadius"), FMath::Lerp(0.30f, 0.44f, Alpha));
		}
	}
	else if (Mode == EVFXMode::SparkBurst)
	{
		const float Fade = 1.f - Alpha;
		if (DynamicMat)
		{
			DynamicMat->SetScalarParameterValue(TEXT("Opacity"), Fade);
			DynamicMat->SetScalarParameterValue(TEXT("EmissiveStrength"), 9.f * Fade);
		}
		for (FSparkParticle& P : Sparks)
		{
			if (!P.Comp)
			{
				continue;
			}
			P.Velocity.Z += GravityZ * DeltaSeconds;
			P.Comp->AddWorldOffset(P.Velocity * DeltaSeconds);
			const float S = FMath::Max(0.01f, P.BaseScale * Fade);
			P.Comp->SetRelativeScale3D(FVector(S));
		}
	}
}
