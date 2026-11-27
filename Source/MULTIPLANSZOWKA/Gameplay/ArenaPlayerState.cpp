#include "Gameplay/ArenaPlayerState.h"
#include "Gameplay/ArenaGameState.h"
#include "Character/JumperCharacter.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"

namespace
{
	const FLinearColor GPlayerPalette[] = {
		FLinearColor(0.95f, 0.14f, 0.14f, 1.f), // Red
		FLinearColor(0.14f, 0.45f, 1.00f, 1.f), // Blue
		FLinearColor(0.14f, 0.85f, 0.25f, 1.f), // Green
		FLinearColor(1.00f, 0.82f, 0.10f, 1.f), // Yellow
		FLinearColor(0.72f, 0.20f, 0.96f, 1.f), // Purple
		FLinearColor(1.00f, 0.46f, 0.08f, 1.f), // Orange
		FLinearColor(0.10f, 0.88f, 0.92f, 1.f), // Cyan
		FLinearColor(1.00f, 0.25f, 0.65f, 1.f), // Pink
	};
	constexpr int32 GPlayerPaletteCount = UE_ARRAY_COUNT(GPlayerPalette);
}

void AArenaPlayerState::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		AssignUniqueColorIfNeeded();
	}
}

void AArenaPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AArenaPlayerState, bLobbyReady);
	DOREPLIFETIME(AArenaPlayerState, RoundPoints);
	DOREPLIFETIME(AArenaPlayerState, StompKills);
	DOREPLIFETIME(AArenaPlayerState, StompDeaths);
	DOREPLIFETIME(AArenaPlayerState, RoundWins);
	DOREPLIFETIME(AArenaPlayerState, PlayerColorIndex);
}

void AArenaPlayerState::CopyProperties(APlayerState* PlayerState)
{
	Super::CopyProperties(PlayerState);
	if (AArenaPlayerState* TargetPS = Cast<AArenaPlayerState>(PlayerState))
	{
		TargetPS->PlayerColorIndex = PlayerColorIndex;
	}
}

void AArenaPlayerState::OverrideWith(APlayerState* PlayerState)
{
	Super::OverrideWith(PlayerState);
	if (const AArenaPlayerState* SourcePS = Cast<AArenaPlayerState>(PlayerState))
	{
		if (SourcePS->PlayerColorIndex != INDEX_NONE)
		{
			PlayerColorIndex = SourcePS->PlayerColorIndex;
		}
	}
}

FLinearColor AArenaPlayerState::GetPaletteColor(int32 Index)
{
	if (Index < 0)
	{
		return FLinearColor::White;
	}
	return GPlayerPalette[Index % GPlayerPaletteCount];
}

FLinearColor AArenaPlayerState::GetPlayerColor() const
{
	const int32 EffectiveIndex = PlayerColorIndex >= 0 ? PlayerColorIndex : FMath::Abs(GetPlayerId());
	return GetPaletteColor(EffectiveIndex);
}

void AArenaPlayerState::AssignUniqueColorIfNeeded()
{
	if (!HasAuthority() || PlayerColorIndex >= 0)
	{
		return;
	}

	TSet<int32> UsedIndices;
	if (const UWorld* World = GetWorld())
	{
		if (const AGameStateBase* GS = World->GetGameState())
		{
			for (const APlayerState* PS : GS->PlayerArray)
			{
				if (PS && PS != this)
				{
					if (const AArenaPlayerState* Other = Cast<AArenaPlayerState>(PS))
					{
						if (Other->PlayerColorIndex >= 0)
						{
							UsedIndices.Add(Other->PlayerColorIndex % GPlayerPaletteCount);
						}
					}
				}
			}
		}
	}

	int32 Chosen = INDEX_NONE;
	for (int32 i = 0; i < GPlayerPaletteCount; ++i)
	{
		if (!UsedIndices.Contains(i))
		{
			Chosen = i;
			break;
		}
	}
	if (Chosen == INDEX_NONE)
	{
		Chosen = FMath::Abs(GetPlayerId()) % GPlayerPaletteCount;
	}

	PlayerColorIndex = Chosen;
	OnRep_PlayerColorIndex();
	ForceNetUpdate();
}

void AArenaPlayerState::OnRep_PlayerColorIndex()
{
	if (AJumperCharacter* Jumper = Cast<AJumperCharacter>(GetPawn()))
	{
		Jumper->ApplyPlayerColor();
	}
	NotifyStatsChanged();
}

void AArenaPlayerState::ServerSetLobbyReady_Implementation(bool bNewReady)
{
	bLobbyReady = bNewReady;
	OnRep_LobbyReady();
	ForceNetUpdate();
}

void AArenaPlayerState::OnRep_LobbyReady()
{
	NotifyStatsChanged();
}

void AArenaPlayerState::OnRep_ArenaStats()
{
	NotifyStatsChanged();
}

void AArenaPlayerState::OnRep_PlayerName()
{
	Super::OnRep_PlayerName();
	NotifyStatsChanged();
}

void AArenaPlayerState::NotifyStatsChanged()
{
	if (UWorld* World = GetWorld())
	{
		if (AArenaGameState* ArenaGS = World->GetGameState<AArenaGameState>())
		{
			ArenaGS->NotifyScoreboardChanged();
		}
	}
}

void AArenaPlayerState::AddRoundPoints(int32 Delta)
{
	RoundPoints += Delta;
	SetScore(static_cast<float>(RoundPoints));
	OnRep_ArenaStats();
	ForceNetUpdate();
}

void AArenaPlayerState::AddStompKill()
{
	++StompKills;
	OnRep_ArenaStats();
	ForceNetUpdate();
}

void AArenaPlayerState::AddDeath()
{
	++StompDeaths;
	OnRep_ArenaStats();
	ForceNetUpdate();
}

void AArenaPlayerState::AddRoundWin()
{
	++RoundWins;
	OnRep_ArenaStats();
	ForceNetUpdate();
}

void AArenaPlayerState::ResetRoundPoints()
{
	RoundPoints = 0;
	SetScore(0.f);
	OnRep_ArenaStats();
	ForceNetUpdate();
}

void AArenaPlayerState::ResetMatchStats()
{
	RoundPoints = 0;
	StompKills = 0;
	StompDeaths = 0;
	RoundWins = 0;
	SetScore(0.f);
	OnRep_ArenaStats();
	ForceNetUpdate();
}
