#include "LobbyPlayerController.h"

#include "Gameplay/ArenaPlayerState.h"
#include "LobbyGameMode.h"

void ALobbyPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (IsLocalController())
	{
		bShowMouseCursor = true;
		FInputModeUIOnly InputMode;
		SetInputMode(InputMode);
	}
}

void ALobbyPlayerController::ServerToggleReady_Implementation()
{
	if (AArenaPlayerState* ArenaPlayerState = GetPlayerState<AArenaPlayerState>())
	{
		ArenaPlayerState->ServerSetLobbyReady(!ArenaPlayerState->IsLobbyReady());
	}
}

void ALobbyPlayerController::ServerRequestStartMatch_Implementation()
{
	if (!HasAuthority() || !IsLocalController())
	{
		return;
	}

	if (ALobbyGameMode* LobbyGameMode = GetWorld()->GetAuthGameMode<ALobbyGameMode>())
	{
		LobbyGameMode->HostStartMatch();
	}
}
