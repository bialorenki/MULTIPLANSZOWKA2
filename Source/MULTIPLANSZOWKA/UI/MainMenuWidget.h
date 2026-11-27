#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MainMenuWidget.generated.h"

class UButton;
class UCanvasPanel;
class UJumperGameInstance;
class USlider;
class UTextBlock;
class UVerticalBox;

/**
 * Native base for WBP_MainMenu (Steam-only).
 * Binds the existing BTN_Host / BTN_Find (optional) and builds StatusText, SessionListBox
 * (one "Dolacz" row per found session) and BTN_Quit in code.
 * Does NOT declare HostGame / FindGames (existing BP_GI_Game events).
 */
UCLASS()
class MULTIPLANSZOWKA_API UMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional), Category="Menu")
	TObjectPtr<UButton> BTN_Host;

	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional), Category="Menu")
	TObjectPtr<UButton> BTN_Find;

	/** Set false only if the Blueprint graph still handles the button clicks itself. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	bool bBindNativeButtonHandlers = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	int32 HostMaxPlayers = 4;

	UFUNCTION(BlueprintCallable, Category="Menu")
	void SetStatus(const FString& Message, bool bIsError = false);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UFUNCTION()
	void HandleHostClicked();

	UFUNCTION()
	void HandleFindClicked();

	UFUNCTION()
	void HandleQuitClicked();

	UFUNCTION()
	void HandleJoinIndexClicked(int32 SessionIndex);

	UFUNCTION()
	void HandleHostFinished(bool bSuccess, const FString& Message);

	UFUNCTION()
	void HandleFindFinished(bool bSuccess, const FString& Message);

	UFUNCTION()
	void HandleJoinFinished(bool bSuccess, const FString& Message);

	UFUNCTION()
	void HandleNetworkFailure(bool bSuccess, const FString& Message);

	UFUNCTION()
	void HandleMusicMuteClicked();

	UFUNCTION()
	void HandleMusicDownClicked();

	UFUNCTION()
	void HandleMusicUpClicked();

	UFUNCTION()
	void HandleMusicSliderChanged(float NewValue);

	UFUNCTION()
	void HandleMusicSettingsChanged(float Volume, bool bMuted);

	UJumperGameInstance* GetJumperGameInstance() const;
	void BuildDynamicWidgets();
	void RebuildSessionList();
	void RefreshMusicControls();
	void SetButtonsEnabled(bool bEnabled);

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> MenuCanvas;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> SessionListBox;

	UPROPERTY(Transient)
	TObjectPtr<UButton> BTN_Quit;

	UPROPERTY(Transient)
	TObjectPtr<UButton> BTN_MusicMute;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MusicMuteLabel;

	UPROPERTY(Transient)
	TObjectPtr<UButton> BTN_MusicDown;

	UPROPERTY(Transient)
	TObjectPtr<UButton> BTN_MusicUp;

	UPROPERTY(Transient)
	TObjectPtr<USlider> MusicVolumeSlider;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MusicVolumeLabel;

	bool bUpdatingMusicSlider = false;

	TWeakObjectPtr<UJumperGameInstance> BoundGameInstance;
};
