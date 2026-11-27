#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "ArenaPlayerController.generated.h"

class UInputMappingContext;
class UUserWidget;

/**
 * Native base for BP_PC_Arena (replaces the template BP_ThirdPersonPlayerController parent).
 * Adds ArenaInputContexts (IMC_Default, IMC_MouseLook, IMC_JumperAbilities) for the local player.
 */
UCLASS()
class MULTIPLANSZOWKA_API AArenaPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	/** Added on local BeginPlay in array order (index = priority). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arena|Input")
	TArray<TObjectPtr<UInputMappingContext>> ArenaInputContexts;

	/** Optional: HUD created natively. Leave empty when the Blueprint already creates WBP_GameHUD. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arena|UI")
	TSubclassOf<UUserWidget> ArenaHUDClass;

	UPROPERTY(BlueprintReadOnly, Category="Arena|UI")
	TObjectPtr<UUserWidget> ArenaHUDInstance;

	/** Host only (listen server local player): go back to lobby now. */
	UFUNCTION(Server, Reliable, BlueprintCallable, Category="Arena")
	void ServerRequestReturnToLobby();

	/** True on the listen-server host's own controller. */
	UFUNCTION(BlueprintPure, Category="Arena")
	bool IsArenaHost() const;

	/** Switch between game-only input and game+UI (cursor visible) for result overlays. */
	UFUNCTION(BlueprintCallable, Category="Arena|UI")
	void SetArenaUIMode(bool bShowCursor);

	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

protected:
	void AddArenaInputContexts();
	void HandleToggleMusicMute();
	void HandleMusicVolumeDown();
	void HandleMusicVolumeUp();

	bool bArenaUIModeActive = false;
};
