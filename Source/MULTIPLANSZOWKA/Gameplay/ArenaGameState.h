#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "Gameplay/ArenaTypes.h"
#include "ArenaGameState.generated.h"

class AArenaPlayerState;
class APlayerState;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnArenaRoundPhaseChanged, EArenaRoundPhase, NewPhase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnArenaScoreboardChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnArenaStompKillFeed, APlayerState*, Killer, APlayerState*, Victim);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnArenaFeedMessage, const FString&, Message, FLinearColor, Color);

/**
 * Replicated round state. The timer is server-authoritative: clients compute
 * remaining time from PhaseEndServerTime - GetServerWorldTimeSeconds().
 */
UCLASS()
class MULTIPLANSZOWKA_API AArenaGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category="Arena|Round")
	EArenaRoundPhase GetRoundPhase() const { return RoundPhase; }

	UFUNCTION(BlueprintPure, Category="Arena|Round")
	int32 GetCurrentRound() const { return CurrentRound; }

	UFUNCTION(BlueprintPure, Category="Arena|Round")
	int32 GetTotalRounds() const { return TotalRounds; }

	UFUNCTION(BlueprintPure, Category="Arena|Round")
	APlayerState* GetLastRoundWinner() const { return LastRoundWinner; }

	UFUNCTION(BlueprintPure, Category="Arena|Round")
	APlayerState* GetMatchWinner() const { return MatchWinner; }

	/** Seconds left in the current phase (>= 0). */
	UFUNCTION(BlueprintPure, Category="Arena|Round")
	float GetPhaseTimeRemaining() const;

	/** "M:SS". */
	UFUNCTION(BlueprintPure, Category="Arena|Round")
	FText GetPhaseTimeRemainingText() const;

	/** Players sorted by round points, then round wins, kills, fewest deaths. */
	UFUNCTION(BlueprintPure, Category="Arena|Score")
	TArray<AArenaPlayerState*> GetPlayersByScore() const;

	UPROPERTY(BlueprintAssignable, Category="Arena|Round")
	FOnArenaRoundPhaseChanged OnRoundPhaseChanged;

	UPROPERTY(BlueprintAssignable, Category="Arena|Score")
	FOnArenaScoreboardChanged OnScoreboardChanged;

	UPROPERTY(BlueprintAssignable, Category="Arena|Score")
	FOnArenaStompKillFeed OnStompKillFeed;

	UPROPERTY(BlueprintAssignable, Category="Arena|Score")
	FOnArenaFeedMessage OnArenaFeedMessage;

	/** Local broadcast; called by AArenaPlayerState OnReps and the server. */
	void NotifyScoreboardChanged();

	// ---- Server (AArenaGameMode) ----
	void SetRoundPhase(EArenaRoundPhase NewPhase, float DurationSeconds);
	void SetRoundInfo(int32 InCurrentRound, int32 InTotalRounds);
	void SetLastRoundWinner(APlayerState* Winner);
	void SetMatchWinner(APlayerState* Winner);

	/** Killer == nullptr means the victim fell off the arena. */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastStompKillFeed(APlayerState* Killer, APlayerState* Victim);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastArenaFeedMessage(const FString& Message, FLinearColor Color);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void AddPlayerState(APlayerState* PlayerState) override;
	virtual void RemovePlayerState(APlayerState* PlayerState) override;

protected:
	UFUNCTION()
	void OnRep_RoundPhase();

	UFUNCTION()
	void OnRep_RoundInfo();

	UPROPERTY(ReplicatedUsing=OnRep_RoundPhase)
	EArenaRoundPhase RoundPhase = EArenaRoundPhase::WaitingForPlayers;

	UPROPERTY(ReplicatedUsing=OnRep_RoundInfo)
	int32 CurrentRound = 0;

	UPROPERTY(ReplicatedUsing=OnRep_RoundInfo)
	int32 TotalRounds = 3;

	UPROPERTY(Replicated)
	double PhaseEndServerTime = 0.0;

	UPROPERTY(ReplicatedUsing=OnRep_RoundInfo)
	TObjectPtr<APlayerState> LastRoundWinner;

	UPROPERTY(ReplicatedUsing=OnRep_RoundInfo)
	TObjectPtr<APlayerState> MatchWinner;
};
