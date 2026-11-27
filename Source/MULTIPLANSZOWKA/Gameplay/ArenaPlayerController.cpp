#include "Gameplay/ArenaPlayerController.h"
#include "Gameplay/ArenaGameMode.h"
#include "Network/JumperGameInstance.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/InputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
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

	if (UJumperGameInstance* GI = GetGameInstance<UJumperGameInstance>())
	{
		GI->EnsureBackgroundMusicPlaying(GetWorld());
	}

	FInputModeGameOnly InputMode;
	SetInputMode(InputMode);
	SetShowMouseCursor(false);
}

void AArenaPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (!InputComponent)
	{
		return;
	}
	InputComponent->BindKey(EKeys::M, IE_Pressed, this, &AArenaPlayerController::HandleToggleMusicMute);
	InputComponent->BindKey(EKeys::Hyphen, IE_Pressed, this, &AArenaPlayerController::HandleMusicVolumeDown);
	InputComponent->BindKey(EKeys::Subtract, IE_Pressed, this, &AArenaPlayerController::HandleMusicVolumeDown);
	InputComponent->BindKey(EKeys::LeftBracket, IE_Pressed, this, &AArenaPlayerController::HandleMusicVolumeDown);
	InputComponent->BindKey(EKeys::Equals, IE_Pressed, this, &AArenaPlayerController::HandleMusicVolumeUp);
	InputComponent->BindKey(EKeys::Add, IE_Pressed, this, &AArenaPlayerController::HandleMusicVolumeUp);
	InputComponent->BindKey(EKeys::RightBracket, IE_Pressed, this, &AArenaPlayerController::HandleMusicVolumeUp);
}

void AArenaPlayerController::HandleToggleMusicMute()
{
	if (UJumperGameInstance* GI = GetGameInstance<UJumperGameInstance>())
	{
		GI->ToggleMusicMute();
	}
}

void AArenaPlayerController::HandleMusicVolumeDown()
{
	if (UJumperGameInstance* GI = GetGameInstance<UJumperGameInstance>())
	{
		GI->AdjustMusicVolume(-0.1f);
	}
}

void AArenaPlayerController::HandleMusicVolumeUp()
{
	if (UJumperGameInstance* GI = GetGameInstance<UJumperGameInstance>())
	{
		GI->AdjustMusicVolume(0.1f);
	}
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
