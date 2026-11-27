#include "LobbyGameMode.h"

#include "Gameplay/ArenaPlayerState.h"
#include "JumperGameInstance.h"
#include "GameFramework/GameStateBase.h"

ALobbyGameMode::ALobbyGameMode()
{
	PlayerStateClass = AArenaPlayerState::StaticClass();
	bUseSeamlessTravel = true;
}

bool ALobbyGameMode::AreAllPlayersReady() const
{
	if (!GameState || GameState->PlayerArray.IsEmpty())
	{
		return false;
	}

	for (const APlayerState* PlayerState : GameState->PlayerArray)
	{
		const AArenaPlayerState* ArenaPlayerState = Cast<AArenaPlayerState>(PlayerState);
		if (!ArenaPlayerState || !ArenaPlayerState->IsLobbyReady())
		{
			return false;
		}
	}

	return true;
}

void ALobbyGameMode::HostStartMatch()
{
	if (bMatchStarting || (bRequireAllReady && !AreAllPlayersReady()))
	{
		return;
	}
	bMatchStarting = true;

	if (UWorld* World = GetWorld())
	{
		if (UJumperGameInstance* GameInstance = World->GetGameInstance<UJumperGameInstance>())
		{
			GameInstance->StartMatchFromLobby();
		}
	}
}
