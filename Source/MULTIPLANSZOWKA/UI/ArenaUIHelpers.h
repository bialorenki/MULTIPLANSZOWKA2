#pragma once

#include "CoreMinimal.h"
#include "Components/Button.h"
#include "Widgets/Layout/Anchors.h"
#include "ArenaUIHelpers.generated.h"

class UBorder;
class UCanvasPanel;
class UCanvasPanelSlot;
class UHorizontalBox;
class UTextBlock;
class UWidget;
class UWidgetTree;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FArenaOnIndexedButtonClicked, int32, ButtonIndex);

/** Button that reports its index (used for dynamic list rows, e.g. "Dolacz" per session). */
UCLASS()
class MULTIPLANSZOWKA_API UArenaIndexedButton : public UButton
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable, Category="Arena|UI")
	FArenaOnIndexedButtonClicked OnIndexedClicked;

	UPROPERTY(BlueprintReadOnly, Category="Arena|UI")
	int32 ButtonIndex = INDEX_NONE;

	void InitIndex(int32 InIndex);

protected:
	UFUNCTION()
	void HandleIndexedClicked();
};

/** Small helpers to build UMG trees in code (so no UMG Designer edits are required). */
namespace ArenaUI
{
	extern const FLinearColor ColorText;
	extern const FLinearColor ColorAccent;
	extern const FLinearColor ColorGood;
	extern const FLinearColor ColorBad;
	extern const FLinearColor ColorMuted;
	extern const FLinearColor ColorPanel;
	extern const FLinearColor ColorButton;

	/** Returns the root canvas, creating one (or a nested one) if the root is missing or not a canvas. */
	MULTIPLANSZOWKA_API UCanvasPanel* EnsureRootCanvas(UWidgetTree* Tree);

	MULTIPLANSZOWKA_API UTextBlock* MakeText(UWidgetTree* Tree, const FString& Text, float FontSize, const FLinearColor& Color, bool bCentered = false);

	MULTIPLANSZOWKA_API void SetTextColor(UTextBlock* TextBlock, const FLinearColor& Color);

	/** Creates a button (of ButtonClass) with a centered text label. */
	MULTIPLANSZOWKA_API UButton* MakeButton(UWidgetTree* Tree, const FString& Label, UTextBlock*& OutLabel,
		TSubclassOf<UButton> ButtonClass = nullptr, float FontSize = 20.f);

	MULTIPLANSZOWKA_API UBorder* MakePanel(UWidgetTree* Tree, const FLinearColor& Color, const FMargin& Padding);

	/** Size of zero = auto size. */
	MULTIPLANSZOWKA_API UCanvasPanelSlot* AddToCanvas(UCanvasPanel* Canvas, UWidget* Widget, const FAnchors& Anchors,
		const FVector2D& Alignment, const FVector2D& Position, const FVector2D& Size = FVector2D::ZeroVector);

	/** Adds a fixed-width text cell to a horizontal box row. */
	MULTIPLANSZOWKA_API UTextBlock* AddCell(UWidgetTree* Tree, UHorizontalBox* Row, const FString& Text, float Width,
		float FontSize, const FLinearColor& Color, bool bCentered = false);

	MULTIPLANSZOWKA_API FString SafePlayerName(const class APlayerState* PlayerState);
}
