#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "ArenaPlayerState.generated.h"

/**
 * Shared by Lobby (ready flag) and Arena (round points, kills, deaths, round wins).
 * Round points also mirror into APlayerState::Score.
 */
UCLASS()
class MULTIPLANSZOWKA_API AArenaPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	// ---- Lobby ----
	UPROPERTY(ReplicatedUsing=OnRep_LobbyReady, BlueprintReadOnly, Category="Arena|Lobby")
	bool bLobbyReady = false;

	UFUNCTION(Server, Reliable, BlueprintCallable, Category="Arena|Lobby")
	void ServerSetLobbyReady(bool bNewReady);

	UFUNCTION(BlueprintPure, Category="Arena|Lobby")
	bool IsLobbyReady() const { return bLobbyReady; }

	// ---- Arena stats ----
	/** Points in the current round (+1 stomp, -1 fall). Reset every round. */
	UPROPERTY(ReplicatedUsing=OnRep_ArenaStats, BlueprintReadOnly, Category="Arena|Score")
	int32 RoundPoints = 0;

	/** Stomp kills over the whole match. */
	UPROPERTY(ReplicatedUsing=OnRep_ArenaStats, BlueprintReadOnly, Category="Arena|Score")
	int32 StompKills = 0;

	/** Deaths (stomped or fallen) over the whole match. */
	UPROPERTY(ReplicatedUsing=OnRep_ArenaStats, BlueprintReadOnly, Category="Arena|Score")
	int32 StompDeaths = 0;

	/** Rounds won in this match. */
	UPROPERTY(ReplicatedUsing=OnRep_ArenaStats, BlueprintReadOnly, Category="Arena|Score")
	int32 RoundWins = 0;

	UFUNCTION(BlueprintPure, Category="Arena|Score")
	int32 GetArenaScore() const { return RoundPoints; }

	// ---- Player color ----
	/** Unique per-player palette index assigned by the server and preserved across seamless travel. */
	UPROPERTY(ReplicatedUsing=OnRep_PlayerColorIndex, BlueprintReadOnly, Category="Arena|Player")
	int32 PlayerColorIndex = INDEX_NONE;

	UFUNCTION(BlueprintPure, Category="Arena|Player")
	int32 GetPlayerColorIndex() const { return PlayerColorIndex; }

	UFUNCTION(BlueprintPure, Category="Arena|Player")
	FLinearColor GetPlayerColor() const;

	UFUNCTION(BlueprintPure, Category="Arena|Player")
	static FLinearColor GetPaletteColor(int32 Index);

	void AssignUniqueColorIfNeeded();

	// ---- Server mutators (AArenaGameMode) ----
	void AddRoundPoints(int32 Delta);
	void AddStompKill();
	void AddDeath();
	void AddRoundWin();
	void ResetRoundPoints();
	void ResetMatchStats();

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void CopyProperties(APlayerState* PlayerState) override;
	virtual void OverrideWith(APlayerState* PlayerState) override;
	virtual void OnRep_PlayerName() override;

protected:
	UFUNCTION()
	void OnRep_LobbyReady();

	UFUNCTION()
	void OnRep_ArenaStats();

	UFUNCTION()
	void OnRep_PlayerColorIndex();

	void NotifyStatsChanged();
};
