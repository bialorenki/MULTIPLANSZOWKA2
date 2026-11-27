#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LobbyWidget.generated.h"

class UButton;
class UCanvasPanel;
class UJumperGameInstance;
class USlider;
class UTextBlock;
class UVerticalBox;

/**
 * Native base for WBP_Lobby. Builds everything in code: player list (name + Gotowy/Oczekuje),
 * BTN_Ready, BTN_StartMatch (host only), BTN_Leave and StatusText.
 */
UCLASS()
class MULTIPLANSZOWKA_API ULobbyWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Collapse the placeholder designer content (static "waiting" text) so the generated layout is clean. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lobby")
	bool bHideDesignerWidgets = true;

	UFUNCTION(BlueprintCallable, Category="Lobby")
	void RefreshLobby();

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UFUNCTION()
	void HandleReadyClicked();

	UFUNCTION()
	void HandleStartClicked();

	UFUNCTION()
	void HandleLeaveClicked();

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

	void BuildDynamicWidgets();
	void RefreshMusicControls();
	bool IsLocalPlayerHost() const;

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> LobbyCanvas;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> PlayerListBox;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY(Transient)
	TObjectPtr<UButton> BTN_Ready;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ReadyButtonLabel;

	UPROPERTY(Transient)
	TObjectPtr<UButton> BTN_StartMatch;

	UPROPERTY(Transient)
	TObjectPtr<UButton> BTN_Leave;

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

	TWeakObjectPtr<UJumperGameInstance> BoundGameInstance;
	bool bUpdatingMusicSlider = false;

	FString LastPlayerListSignature;
	float TimeSinceRefresh = 0.f;
};
