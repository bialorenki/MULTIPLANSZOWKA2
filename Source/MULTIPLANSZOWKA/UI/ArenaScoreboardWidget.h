#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ArenaScoreboardWidget.generated.h"

class AArenaGameState;
class UBorder;
class UTextBlock;
class UVerticalBox;

/** Fully code-built scoreboard (no widget asset needed). Compact = name + points; full = all stats. */
UCLASS()
class MULTIPLANSZOWKA_API UArenaScoreboardWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="Arena|UI")
	void SetCompact(bool bInCompact);

	UFUNCTION(BlueprintCallable, Category="Arena|UI")
	void RefreshScoreboard();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|UI")
	bool bCompact = true;

	/** Compact mode shows at most this many rows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena|UI")
	int32 CompactMaxRows = 6;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UFUNCTION()
	void HandleScoreboardChanged();

	void TryBindGameState();
	void UnbindGameState();

	UPROPERTY(Transient)
	TObjectPtr<UBorder> ScoreboardRootPanel;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> ScoreboardRowsBox;

	TWeakObjectPtr<AArenaGameState> BoundGameState;
	float TimeSinceRefresh = 0.f;
	bool bDirty = true;
};
