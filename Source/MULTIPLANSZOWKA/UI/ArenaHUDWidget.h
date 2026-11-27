#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Gameplay/ArenaTypes.h"
#include "ArenaHUDWidget.generated.h"

class AArenaGameState;
class APlayerState;
class UArenaScoreboardWidget;
class UBorder;
class UButton;
class UCanvasPanel;
class UJumperGameInstance;
class UProgressBar;
class UTextBlock;
class UVerticalBox;

/**
 * Native base for WBP_GameHUD. Binds the existing designer widgets PB_Turbo / TimerText (optional)
 * and builds everything else in code: round/phase banner, kill feed, live scoreboard and the
 * end-of-round / end-of-match overlay with the host "Powrot do lobby" button.
 * Does NOT declare CountdownTick, TotalSeconds or Get_PB_Turbo_Percent (existing BP members).
 */
UCLASS()
class MULTIPLANSZOWKA_API UArenaHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional), Category="Arena|HUD")
	TObjectPtr<UProgressBar> PB_Turbo;

	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional), Category="Arena|HUD")
	TObjectPtr<UTextBlock> TimerText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|HUD")
	float KillFeedEntrySeconds = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|HUD")
	int32 KillFeedMaxEntries = 5;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UFUNCTION()
	void HandleStompKillFeed(APlayerState* Killer, APlayerState* Victim);

	UFUNCTION()
	void HandleArenaFeedMessage(const FString& Message, FLinearColor Color);

	UFUNCTION()
	void HandleRoundPhaseChanged(EArenaRoundPhase NewPhase);

	UFUNCTION()
	void HandleReturnToLobbyClicked();

	UFUNCTION()
	void HandleMusicSettingsChanged(float Volume, bool bMuted);

	void BuildDynamicWidgets();
	void RefreshMusicHint();
	void PushFeedLine(const FString& Message, const FLinearColor& Color);
	void TryBindGameState();
	void UnbindGameState();
	void UpdateTurbo();
	void UpdatePowerUpBadges();
	void UpdateRoundInfo(const AArenaGameState* GS);
	void UpdateOverlay(const AArenaGameState* GS);
	void UpdateKillFeed();

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> HUDCanvas;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RoundInfoText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> OwnPointsText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PhaseBannerText;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> KillFeedBox;

	UPROPERTY(Transient)
	TObjectPtr<UArenaScoreboardWidget> CompactScoreboard;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> ResultsOverlay;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ResultsTitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ResultsWinnerText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ResultsFooterText;

	UPROPERTY(Transient)
	TObjectPtr<UArenaScoreboardWidget> FullScoreboard;

	UPROPERTY(Transient)
	TObjectPtr<UButton> ReturnToLobbyButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MusicHintText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> ShieldBadgePanel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ShieldBadgeText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> ShockwaveBadgePanel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ShockwaveBadgeText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> SpringBadgePanel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SpringBadgeText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TargetLockHintText;

	TWeakObjectPtr<UJumperGameInstance> BoundGameInstance;

	struct FKillFeedEntry
	{
		TWeakObjectPtr<UTextBlock> Text;
		double ExpireTime = 0.0;
	};
	TArray<FKillFeedEntry> KillFeedEntries;

	TWeakObjectPtr<AArenaGameState> BoundGameState;
	double LocalInRoundStartTime = -100.0;
	bool bOverlayVisible = false;
};
