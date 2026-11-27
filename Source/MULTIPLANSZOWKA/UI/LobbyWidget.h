#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LobbyWidget.generated.h"

class UButton;
class UCanvasPanel;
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
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UFUNCTION()
	void HandleReadyClicked();

	UFUNCTION()
	void HandleStartClicked();

	UFUNCTION()
	void HandleLeaveClicked();

	void BuildDynamicWidgets();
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

	FString LastPlayerListSignature;
	float TimeSinceRefresh = 0.f;
};
