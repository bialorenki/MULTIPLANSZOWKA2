#include "Gameplay/ArenaPlayerState.h"
#include "Gameplay/ArenaGameState.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

void AArenaPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AArenaPlayerState, bLobbyReady);
	DOREPLIFETIME(AArenaPlayerState, RoundPoints);
	DOREPLIFETIME(AArenaPlayerState, StompKills);
	DOREPLIFETIME(AArenaPlayerState, StompDeaths);
	DOREPLIFETIME(AArenaPlayerState, RoundWins);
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
