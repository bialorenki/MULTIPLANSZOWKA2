#include "Gameplay/ArenaGameMode.h"
#include "Gameplay/ArenaGameState.h"
#include "Gameplay/ArenaPlayerState.h"
#include "Gameplay/ArenaPlayerController.h"
#include "Gameplay/PowerUpPad.h"
#include "Character/JumperCharacter.h"
#include "MULTIPLANSZOWKA.h"

#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/PlayerStart.h"
#include "TimerManager.h"

AArenaGameMode::AArenaGameMode()
{
	GameStateClass = AArenaGameState::StaticClass();
	PlayerStateClass = AArenaPlayerState::StaticClass();
	PlayerControllerClass = AArenaPlayerController::StaticClass();
	DefaultPawnClass = AJumperCharacter::StaticClass();
	bUseSeamlessTravel = true;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;
}

void AArenaGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	// Seamless travel is unreliable in PIE; use it only in standalone/packaged builds.
	if (const UWorld* World = GetWorld())
	{
		if (World->IsPlayInEditor())
		{
			bUseSeamlessTravel = false;
		}
	}
}

AArenaGameState* AArenaGameMode::GetArenaGameState() const
{
	return GetGameState<AArenaGameState>();
}

EArenaRoundPhase AArenaGameMode::GetRoundPhase() const
{
	const AArenaGameState* GS = GetArenaGameState();
	return GS ? GS->GetRoundPhase() : EArenaRoundPhase::WaitingForPlayers;
}

bool AArenaGameMode::IsMovementFrozenPhase() const
{
	const EArenaRoundPhase Phase = GetRoundPhase();
	return Phase == EArenaRoundPhase::PreRound || Phase == EArenaRoundPhase::PostRound || Phase == EArenaRoundPhase::MatchOver;
}

void AArenaGameMode::StartPlay()
{
	Super::StartPlay();
	if (AArenaGameState* GS = GetArenaGameState())
	{
		GS->SetRoundInfo(0, RoundsPerMatch);
	}
	else
	{
		UE_LOG(LogJumper, Error, TEXT("ArenaGameMode: GameStateClass is not AArenaGameState - rounds disabled."));
	}
	EnterWaitingForPlayers();
}

void AArenaGameMode::EnterWaitingForPlayers()
{
	if (AArenaGameState* GS = GetArenaGameState())
	{
		GS->SetRoundPhase(EArenaRoundPhase::WaitingForPlayers, InitialGracePeriodSeconds);
	}
	GetWorldTimerManager().SetTimer(PhaseTimer, this, &AArenaGameMode::CheckStartConditions, FMath::Max(0.1f, InitialGracePeriodSeconds), false);
}

void AArenaGameMode::CheckStartConditions()
{
	if (GetRoundPhase() != EArenaRoundPhase::WaitingForPlayers)
	{
		return;
	}
	if (GetNumPlayers() >= MinPlayersToStart)
	{
		StartPreRound();
	}
	else
	{
		GetWorldTimerManager().SetTimer(PhaseTimer, this, &AArenaGameMode::CheckStartConditions, 1.f, false);
	}
}

void AArenaGameMode::StartPreRound()
{
	AArenaGameState* GS = GetArenaGameState();
	if (!GS)
	{
		return;
	}

	if (!bMatchStatsReset)
	{
		bMatchStatsReset = true;
		for (APlayerState* PS : GS->PlayerArray)
		{
			if (AArenaPlayerState* ArenaPS = Cast<AArenaPlayerState>(PS))
			{
				ArenaPS->ResetMatchStats();
			}
		}
		GS->SetMatchWinner(nullptr);
	}

	for (APlayerState* PS : GS->PlayerArray)
	{
		if (AArenaPlayerState* ArenaPS = Cast<AArenaPlayerState>(PS))
		{
			ArenaPS->ResetRoundPoints();
		}
	}

	GS->SetRoundInfo(GS->GetCurrentRound() + 1, RoundsPerMatch);
	GS->SetLastRoundWinner(nullptr);
	GS->SetRoundPhase(EArenaRoundPhase::PreRound, PreRoundSeconds);

	RespawnAllPlayers();
	ApplyFreezeToAll(true);

	for (TActorIterator<APowerUpPad> It(GetWorld()); It; ++It)
	{
		if (APowerUpPad* Pad = *It)
		{
			Pad->ResetPad();
		}
	}

	GetWorldTimerManager().SetTimer(PhaseTimer, this, &AArenaGameMode::StartRound, FMath::Max(0.05f, PreRoundSeconds), false);
	UE_LOG(LogJumper, Log, TEXT("Arena: PreRound %d/%d"), GS->GetCurrentRound(), RoundsPerMatch);
}

void AArenaGameMode::StartRound()
{
	if (AArenaGameState* GS = GetArenaGameState())
	{
		GS->SetRoundPhase(EArenaRoundPhase::InRound, RoundDurationSeconds);
	}
	ApplyFreezeToAll(false);
	GetWorldTimerManager().SetTimer(PhaseTimer, this, &AArenaGameMode::EndRound, RoundDurationSeconds, false);
}

void AArenaGameMode::EndRound()
{
	AArenaGameState* GS = GetArenaGameState();
	if (!GS)
	{
		return;
	}

	AArenaPlayerState* Winner = FindRoundWinner();
	if (Winner)
	{
		Winner->AddRoundWin();
	}
	GS->SetLastRoundWinner(Winner);
	ApplyFreezeToAll(true);

	if (GS->GetCurrentRound() >= RoundsPerMatch)
	{
		EndMatch();
		return;
	}

	GS->SetRoundPhase(EArenaRoundPhase::PostRound, PostRoundSeconds);
	GetWorldTimerManager().SetTimer(PhaseTimer, this, &AArenaGameMode::StartPreRound, FMath::Max(0.05f, PostRoundSeconds), false);
}

void AArenaGameMode::EndMatch()
{
	AArenaGameState* GS = GetArenaGameState();
	if (!GS)
	{
		return;
	}
	GS->SetMatchWinner(FindMatchWinner());
	GS->SetRoundPhase(EArenaRoundPhase::MatchOver, MatchOverSeconds);
	ApplyFreezeToAll(true);
	GetWorldTimerManager().SetTimer(PhaseTimer, this, &AArenaGameMode::ReturnToLobby, FMath::Max(0.05f, MatchOverSeconds), false);
}

void AArenaGameMode::ReturnToLobby()
{
	if (bTravelling)
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	bTravelling = true;
	GetWorldTimerManager().ClearTimer(PhaseTimer);
	ClearAllRespawnTimers();
	UE_LOG(LogJumper, Log, TEXT("Arena: returning to lobby %s"), *LobbyMapURL);
	World->ServerTravel(LobbyMapURL + TEXT("?listen"));
}

AArenaPlayerState* AArenaGameMode::FindRoundWinner() const
{
	const AArenaGameState* GS = GetArenaGameState();
	if (!GS)
	{
		return nullptr;
	}
	AArenaPlayerState* Best = nullptr;
	bool bTie = false;
	for (APlayerState* PS : GS->PlayerArray)
	{
		AArenaPlayerState* ArenaPS = Cast<AArenaPlayerState>(PS);
		if (!ArenaPS || ArenaPS->IsOnlyASpectator())
		{
			continue;
		}
		if (!Best || ArenaPS->RoundPoints > Best->RoundPoints)
		{
			Best = ArenaPS;
			bTie = false;
		}
		else if (ArenaPS->RoundPoints == Best->RoundPoints)
		{
			bTie = true;
		}
	}
	return bTie ? nullptr : Best;
}

AArenaPlayerState* AArenaGameMode::FindMatchWinner() const
{
	const AArenaGameState* GS = GetArenaGameState();
	if (!GS)
	{
		return nullptr;
	}
	AArenaPlayerState* Best = nullptr;
	bool bTie = false;
	for (APlayerState* PS : GS->PlayerArray)
	{
		AArenaPlayerState* ArenaPS = Cast<AArenaPlayerState>(PS);
		if (!ArenaPS || ArenaPS->IsOnlyASpectator())
		{
			continue;
		}
		const bool bBetter = !Best
			|| ArenaPS->RoundWins > Best->RoundWins
			|| (ArenaPS->RoundWins == Best->RoundWins && ArenaPS->StompKills > Best->StompKills);
		const bool bEqual = Best && ArenaPS->RoundWins == Best->RoundWins && ArenaPS->StompKills == Best->StompKills;
		if (bBetter)
		{
			Best = ArenaPS;
			bTie = false;
		}
		else if (bEqual)
		{
			bTie = true;
		}
	}
	return bTie ? nullptr : Best;
}

// ------------------------------------------------------------------------------------------------
// Players
// ------------------------------------------------------------------------------------------------

void AArenaGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	Super::HandleStartingNewPlayer_Implementation(NewPlayer);
	if (AArenaGameState* GS = GetArenaGameState())
	{
		GS->NotifyScoreboardChanged();
	}
}

void AArenaGameMode::Logout(AController* Exiting)
{
	const TWeakObjectPtr<AController> Key(Exiting);
	if (FTimerHandle* Handle = RespawnTimers.Find(Key))
	{
		GetWorldTimerManager().ClearTimer(*Handle);
		RespawnTimers.Remove(Key);
	}
	Super::Logout(Exiting);
}

void AArenaGameMode::RestartPlayer(AController* NewPlayer)
{
	if (bTravelling)
	{
		return;
	}
	Super::RestartPlayer(NewPlayer);
	if (!NewPlayer)
	{
		return;
	}
	if (AJumperCharacter* Jumper = Cast<AJumperCharacter>(NewPlayer->GetPawn()))
	{
		Jumper->SetArenaFrozen(IsMovementFrozenPhase());
		Jumper->GrantSpawnProtection(SpawnProtectionSeconds);
	}
}

AActor* AArenaGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return Super::ChoosePlayerStart_Implementation(Player);
	}

	TArray<FVector> LivingPawnLocations;
	for (TActorIterator<AJumperCharacter> It(World); It; ++It)
	{
		AJumperCharacter* Jumper = *It;
		if (Jumper && !Jumper->IsStompDead() && Jumper->GetController() != Player)
		{
			LivingPawnLocations.Add(Jumper->GetActorLocation());
		}
	}

	APlayerStart* BestStart = nullptr;
	double BestScore = -1.0;
	for (TActorIterator<APlayerStart> It(World); It; ++It)
	{
		APlayerStart* Start = *It;
		if (!Start)
		{
			continue;
		}
		double MinDistSq = 1.0e12;
		for (const FVector& Loc : LivingPawnLocations)
		{
			MinDistSq = FMath::Min(MinDistSq, FVector::DistSquared(Loc, Start->GetActorLocation()));
		}
		// Farthest from living players; random jitter so equal starts are picked fairly.
		const double Score = (LivingPawnLocations.Num() > 0 ? MinDistSq : 0.0) + FMath::FRandRange(0.0, 1000.0);
		if (Score > BestScore)
		{
			BestScore = Score;
			BestStart = Start;
		}
	}
	if (BestStart)
	{
		return BestStart;
	}
	return Super::ChoosePlayerStart_Implementation(Player);
}

// ------------------------------------------------------------------------------------------------
// Kills / respawn
// ------------------------------------------------------------------------------------------------

void AArenaGameMode::HandleStompKill_Implementation(AController* Killer, AController* Victim)
{
	AArenaPlayerState* KillerPS = Killer ? Killer->GetPlayerState<AArenaPlayerState>() : nullptr;
	AArenaPlayerState* VictimPS = Victim ? Victim->GetPlayerState<AArenaPlayerState>() : nullptr;

	if (GetRoundPhase() == EArenaRoundPhase::InRound)
	{
		if (KillerPS && KillerPS != VictimPS)
		{
			KillerPS->AddRoundPoints(PointsPerStomp);
			KillerPS->AddStompKill();
		}
		if (VictimPS)
		{
			VictimPS->AddDeath();
		}
	}
	if (AArenaGameState* GS = GetArenaGameState())
	{
		GS->MulticastStompKillFeed(KillerPS, VictimPS);
	}
	ScheduleRespawn(Victim);
}

void AArenaGameMode::HandleFallDeath_Implementation(AController* Victim)
{
	AArenaPlayerState* VictimPS = Victim ? Victim->GetPlayerState<AArenaPlayerState>() : nullptr;
	if (VictimPS && GetRoundPhase() == EArenaRoundPhase::InRound)
	{
		VictimPS->AddRoundPoints(PointsPerFallDeath);
		VictimPS->AddDeath();
	}
	if (AArenaGameState* GS = GetArenaGameState())
	{
		GS->MulticastStompKillFeed(nullptr, VictimPS);
	}
	ScheduleRespawn(Victim);
}

void AArenaGameMode::ScheduleRespawn(AController* Controller)
{
	if (!Controller || bTravelling)
	{
		return;
	}
	const TWeakObjectPtr<AController> WeakController(Controller);
	FTimerHandle& Handle = RespawnTimers.FindOrAdd(WeakController);
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, WeakController]()
	{
		RespawnTimers.Remove(WeakController);
		if (AController* C = WeakController.Get())
		{
			RespawnNow(C);
		}
	}), FMath::Max(0.05f, RespawnDelaySeconds), false);
}

void AArenaGameMode::RespawnNow(AController* Controller)
{
	if (!Controller || bTravelling)
	{
		return;
	}
	if (APawn* OldPawn = Controller->GetPawn())
	{
		Controller->UnPossess();
		OldPawn->Destroy();
	}
	RestartPlayer(Controller);
}

void AArenaGameMode::RespawnAllPlayers()
{
	ClearAllRespawnTimers();
	TArray<APlayerController*> Players;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (PC && PC->PlayerState && !PC->PlayerState->IsOnlyASpectator())
		{
			Players.Add(PC);
		}
	}
	for (APlayerController* PC : Players)
	{
		RespawnNow(PC);
	}
}

void AArenaGameMode::ApplyFreezeToAll(bool bFrozen)
{
	for (TActorIterator<AJumperCharacter> It(GetWorld()); It; ++It)
	{
		if (AJumperCharacter* Jumper = *It)
		{
			Jumper->SetArenaFrozen(bFrozen);
		}
	}
}

void AArenaGameMode::ClearAllRespawnTimers()
{
	for (TPair<TWeakObjectPtr<AController>, FTimerHandle>& Pair : RespawnTimers)
	{
		GetWorldTimerManager().ClearTimer(Pair.Value);
	}
	RespawnTimers.Reset();
}

void AArenaGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bUseCustomFallKillZ || bTravelling)
	{
		return;
	}
	TArray<AJumperCharacter*> Fallen;
	for (TActorIterator<AJumperCharacter> It(GetWorld()); It; ++It)
	{
		AJumperCharacter* Jumper = *It;
		if (Jumper && !Jumper->IsStompDead() && Jumper->GetActorLocation().Z < CustomFallKillZ)
		{
			Fallen.Add(Jumper);
		}
	}
	for (AJumperCharacter* Jumper : Fallen)
	{
		Jumper->FellOutOfWorld(*GetDefault<UDamageType>());
	}
}
