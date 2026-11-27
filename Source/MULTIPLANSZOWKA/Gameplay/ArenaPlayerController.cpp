#include "Gameplay/ArenaPlayerController.h"
#include "Gameplay/ArenaGameMode.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "InputMappingContext.h"

void AArenaPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalController())
	{
		return;
	}

	AddArenaInputContexts();

	if (ArenaHUDClass && !ArenaHUDInstance)
	{
		ArenaHUDInstance = CreateWidget<UUserWidget>(this, ArenaHUDClass);
		if (ArenaHUDInstance)
		{
			ArenaHUDInstance->AddToViewport();
		}
	}

	FInputModeGameOnly InputMode;
	SetInputMode(InputMode);
	SetShowMouseCursor(false);
}

void AArenaPlayerController::AddArenaInputContexts()
{
	ULocalPlayer* LP = GetLocalPlayer();
	if (!LP)
	{
		return;
	}
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
	{
		for (int32 Index = 0; Index < ArenaInputContexts.Num(); ++Index)
		{
			if (const UInputMappingContext* Context = ArenaInputContexts[Index])
			{
				if (!Subsystem->HasMappingContext(Context))
				{
					Subsystem->AddMappingContext(Context, Index);
				}
			}
		}
	}
}

bool AArenaPlayerController::IsArenaHost() const
{
	return IsLocalController() && HasAuthority();
}

void AArenaPlayerController::ServerRequestReturnToLobby_Implementation()
{
	// Only the listen-server host's own controller is local on the server.
	if (!IsLocalController())
	{
		return;
	}
	if (AArenaGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AArenaGameMode>() : nullptr)
	{
		GM->ReturnToLobby();
	}
}

void AArenaPlayerController::SetArenaUIMode(bool bShowCursor)
{
	if (!IsLocalController() || bArenaUIModeActive == bShowCursor)
	{
		return;
	}
	bArenaUIModeActive = bShowCursor;
	if (bShowCursor)
	{
		FInputModeGameAndUI InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetHideCursorDuringCapture(false);
		SetInputMode(InputMode);
		SetShowMouseCursor(true);
	}
	else
	{
		FInputModeGameOnly InputMode;
		SetInputMode(InputMode);
		SetShowMouseCursor(false);
	}
}
