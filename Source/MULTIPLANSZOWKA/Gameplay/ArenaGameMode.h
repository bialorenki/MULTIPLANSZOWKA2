#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Gameplay/ArenaTypes.h"
#include "ArenaGameMode.generated.h"

class AArenaGameState;
class AArenaPlayerState;
class AJumperCharacter;

/**
 * Native base for BP_GM_Arena.
 * Flow: WaitingForPlayers (grace) -> [PreRound -> InRound -> PostRound] x RoundsPerMatch -> MatchOver -> ServerTravel(Lobby).
 */
UCLASS()
class MULTIPLANSZOWKA_API AArenaGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AArenaGameMode();

	// ---- Rules ----
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arena|Rules", meta=(ClampMin="1"))
	int32 RoundsPerMatch = 3;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arena|Rules", meta=(ClampMin="1"))
	float RoundDurationSeconds = 90.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arena|Rules", meta=(ClampMin="0"))
	float PreRoundSeconds = 3.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arena|Rules", meta=(ClampMin="0"))
	float PostRoundSeconds = 6.f;

	/** How long the final results stay up before travelling back to the lobby. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arena|Rules", meta=(ClampMin="0"))
	float MatchOverSeconds = 10.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arena|Rules")
	int32 PointsPerStomp = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arena|Rules")
	int32 PointsPerFallDeath = -1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arena|Rules", meta=(ClampMin="0"))
	float RespawnDelaySeconds = 2.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arena|Rules", meta=(ClampMin="0"))
	float SpawnProtectionSeconds = 1.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arena|Rules", meta=(ClampMin="1"))
	int32 MinPlayersToStart = 1;

	/** Wait before the first PreRound so all clients travelling from the lobby arrive. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arena|Rules", meta=(ClampMin="0"))
	float InitialGracePeriodSeconds = 3.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arena|Rules")
	FString LobbyMapURL = TEXT("/Game/Maps/L_Lobby");

	/** Optional extra kill plane (the map's KillZ may be far away). Pawns below this Z die as a fall. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arena|Rules")
	bool bUseCustomFallKillZ = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arena|Rules", meta=(EditCondition="bUseCustomFallKillZ"))
	float CustomFallKillZ = -2000.f;

	// ---- Events / API ----
	UFUNCTION(BlueprintNativeEvent, BlueprintAuthorityOnly, Category="Arena")
	void HandleStompKill(AController* Killer, AController* Victim);

	UFUNCTION(BlueprintNativeEvent, BlueprintAuthorityOnly, Category="Arena")
	void HandleFallDeath(AController* Victim);

	/** Travel back to the lobby immediately (host button / end of match). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Arena")
	void ReturnToLobby();

	UFUNCTION(BlueprintPure, Category="Arena")
	EArenaRoundPhase GetRoundPhase() const;

	UFUNCTION(BlueprintPure, Category="Arena")
	bool IsMovementFrozenPhase() const;

	// AGameModeBase
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void StartPlay() override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual bool ShouldSpawnAtStartSpot(AController* Player) override { return false; }
	virtual void RestartPlayer(AController* NewPlayer) override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	AArenaGameState* GetArenaGameState() const;

	void EnterWaitingForPlayers();
	void CheckStartConditions();
	void StartPreRound();
	void StartRound();
	void EndRound();
	void EndMatch();

	void ScheduleRespawn(AController* Controller);
	void RespawnNow(AController* Controller);
	void RespawnAllPlayers();
	void ApplyFreezeToAll(bool bFrozen);
	void ClearAllRespawnTimers();

	AArenaPlayerState* FindRoundWinner() const;
	AArenaPlayerState* FindMatchWinner() const;

	FTimerHandle PhaseTimer;
	TMap<TWeakObjectPtr<AController>, FTimerHandle> RespawnTimers;
	bool bMatchStatsReset = false;
	bool bTravelling = false;
};
