#include "Gameplay/ArenaGameState.h"
#include "Gameplay/ArenaPlayerState.h"
#include "Net/UnrealNetwork.h"

void AArenaGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AArenaGameState, RoundPhase);
	DOREPLIFETIME(AArenaGameState, CurrentRound);
	DOREPLIFETIME(AArenaGameState, TotalRounds);
	DOREPLIFETIME(AArenaGameState, PhaseEndServerTime);
	DOREPLIFETIME(AArenaGameState, LastRoundWinner);
	DOREPLIFETIME(AArenaGameState, MatchWinner);
}

float AArenaGameState::GetPhaseTimeRemaining() const
{
	return static_cast<float>(FMath::Max(0.0, PhaseEndServerTime - GetServerWorldTimeSeconds()));
}

FText AArenaGameState::GetPhaseTimeRemainingText() const
{
	const int32 Total = FMath::CeilToInt(GetPhaseTimeRemaining());
	const int32 Minutes = Total / 60;
	const int32 Seconds = Total % 60;
	return FText::FromString(FString::Printf(TEXT("%d:%02d"), Minutes, Seconds));
}

TArray<AArenaPlayerState*> AArenaGameState::GetPlayersByScore() const
{
	TArray<AArenaPlayerState*> Result;
	for (APlayerState* PS : PlayerArray)
	{
		if (AArenaPlayerState* ArenaPS = Cast<AArenaPlayerState>(PS))
		{
			if (!ArenaPS->IsOnlyASpectator())
			{
				Result.Add(ArenaPS);
			}
		}
	}
	Result.Sort([](const AArenaPlayerState& A, const AArenaPlayerState& B)
	{
		if (A.RoundPoints != B.RoundPoints) { return A.RoundPoints > B.RoundPoints; }
		if (A.RoundWins != B.RoundWins) { return A.RoundWins > B.RoundWins; }
		if (A.StompKills != B.StompKills) { return A.StompKills > B.StompKills; }
		return A.StompDeaths < B.StompDeaths;
	});
	return Result;
}

void AArenaGameState::NotifyScoreboardChanged()
{
	OnScoreboardChanged.Broadcast();
}

void AArenaGameState::SetRoundPhase(EArenaRoundPhase NewPhase, float DurationSeconds)
{
	RoundPhase = NewPhase;
	PhaseEndServerTime = GetServerWorldTimeSeconds() + FMath::Max(0.f, DurationSeconds);
	ForceNetUpdate();
	OnRep_RoundPhase();
}

void AArenaGameState::SetRoundInfo(int32 InCurrentRound, int32 InTotalRounds)
{
	CurrentRound = InCurrentRound;
	TotalRounds = InTotalRounds;
	ForceNetUpdate();
	OnRep_RoundInfo();
}

void AArenaGameState::SetLastRoundWinner(APlayerState* Winner)
{
	LastRoundWinner = Winner;
	ForceNetUpdate();
	OnRep_RoundInfo();
}

void AArenaGameState::SetMatchWinner(APlayerState* Winner)
{
	MatchWinner = Winner;
	ForceNetUpdate();
	OnRep_RoundInfo();
}

void AArenaGameState::OnRep_RoundPhase()
{
	OnRoundPhaseChanged.Broadcast(RoundPhase);
}

void AArenaGameState::OnRep_RoundInfo()
{
	NotifyScoreboardChanged();
}

void AArenaGameState::MulticastStompKillFeed_Implementation(APlayerState* Killer, APlayerState* Victim)
{
	OnStompKillFeed.Broadcast(Killer, Victim);
}

void AArenaGameState::MulticastArenaFeedMessage_Implementation(const FString& Message, FLinearColor Color)
{
	OnArenaFeedMessage.Broadcast(Message, Color);
}

void AArenaGameState::AddPlayerState(APlayerState* PlayerState)
{
	Super::AddPlayerState(PlayerState);
	NotifyScoreboardChanged();
}

void AArenaGameState::RemovePlayerState(APlayerState* PlayerState)
{
	Super::RemovePlayerState(PlayerState);
	NotifyScoreboardChanged();
}
