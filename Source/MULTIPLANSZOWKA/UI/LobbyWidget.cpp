#include "UI/LobbyWidget.h"
#include "UI/ArenaUIHelpers.h"
#include "Gameplay/ArenaPlayerState.h"
#include "Network/JumperGameInstance.h"
#include "Network/LobbyPlayerController.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"

void ULobbyWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (IsDesignTime())
	{
		return;
	}
	BuildDynamicWidgets();
}

void ULobbyWidget::BuildDynamicWidgets()
{
	if (!WidgetTree)
	{
		return;
	}
	LobbyCanvas = ArenaUI::EnsureRootCanvas(WidgetTree);
	if (!LobbyCanvas)
	{
		return;
	}

	if (bHideDesignerWidgets)
	{
		for (UWidget* Child : LobbyCanvas->GetAllChildren())
		{
			if (Child)
			{
				Child->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
	}

	UBorder* Panel = ArenaUI::MakePanel(WidgetTree, ArenaUI::ColorPanel, FMargin(30.f, 22.f));
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Panel->SetContent(Column);

	auto AddToColumn = [Column](UWidget* Widget, float BottomPadding, EHorizontalAlignment HAlign)
	{
		if (UVerticalBoxSlot* BoxSlot = Column->AddChildToVerticalBox(Widget))
		{
			BoxSlot->SetHorizontalAlignment(HAlign);
			BoxSlot->SetPadding(FMargin(0.f, 0.f, 0.f, BottomPadding));
		}
	};

	AddToColumn(ArenaUI::MakeText(WidgetTree, TEXT("LOBBY"), 44.f, ArenaUI::ColorAccent, true), 4.f, HAlign_Center);
	AddToColumn(ArenaUI::MakeText(WidgetTree, TEXT("Zdepcz przeciwnikow skaczac im na glowy!"), 18.f, ArenaUI::ColorMuted, true), 16.f, HAlign_Center);
	AddToColumn(ArenaUI::MakeText(WidgetTree, TEXT("Gracze:"), 22.f, ArenaUI::ColorText), 6.f, HAlign_Left);

	PlayerListBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	AddToColumn(PlayerListBox, 16.f, HAlign_Fill);

	StatusText = ArenaUI::MakeText(WidgetTree, TEXT(""), 18.f, ArenaUI::ColorText, true);
	AddToColumn(StatusText, 14.f, HAlign_Center);

	UHorizontalBox* ButtonRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	auto AddButton = [ButtonRow](UButton* Button)
	{
		if (UHorizontalBoxSlot* ButtonSlot = ButtonRow->AddChildToHorizontalBox(Button))
		{
			ButtonSlot->SetPadding(FMargin(8.f, 0.f));
		}
	};

	UTextBlock* ReadyLabel = nullptr;
	BTN_Ready = ArenaUI::MakeButton(WidgetTree, TEXT("Gotowy"), ReadyLabel, nullptr, 22.f);
	ReadyButtonLabel = ReadyLabel;
	BTN_Ready->SetBackgroundColor(FLinearColor(0.15f, 0.6f, 0.25f, 1.f));
	AddButton(BTN_Ready);

	UTextBlock* StartLabel = nullptr;
	BTN_StartMatch = ArenaUI::MakeButton(WidgetTree, TEXT("Start meczu"), StartLabel, nullptr, 22.f);
	BTN_StartMatch->SetBackgroundColor(FLinearColor(0.85f, 0.55f, 0.1f, 1.f));
	BTN_StartMatch->SetVisibility(ESlateVisibility::Collapsed);
	AddButton(BTN_StartMatch);

	UTextBlock* LeaveLabel = nullptr;
	BTN_Leave = ArenaUI::MakeButton(WidgetTree, TEXT("Wroc do menu"), LeaveLabel, nullptr, 22.f);
	BTN_Leave->SetBackgroundColor(FLinearColor(0.6f, 0.12f, 0.12f, 1.f));
	AddButton(BTN_Leave);

	AddToColumn(ButtonRow, 0.f, HAlign_Center);

	ArenaUI::AddToCanvas(LobbyCanvas, Panel, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector, FVector2D(640.f, 520.f));
}

void ULobbyWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (BTN_Ready)
	{
		BTN_Ready->OnClicked.AddUniqueDynamic(this, &ULobbyWidget::HandleReadyClicked);
	}
	if (BTN_StartMatch)
	{
		BTN_StartMatch->OnClicked.AddUniqueDynamic(this, &ULobbyWidget::HandleStartClicked);
	}
	if (BTN_Leave)
	{
		BTN_Leave->OnClicked.AddUniqueDynamic(this, &ULobbyWidget::HandleLeaveClicked);
	}
	LastPlayerListSignature.Reset();
	RefreshLobby();
}

void ULobbyWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	TimeSinceRefresh += InDeltaTime;
	if (TimeSinceRefresh >= 0.25f)
	{
		RefreshLobby();
	}
}

bool ULobbyWidget::IsLocalPlayerHost() const
{
	const APlayerController* PC = GetOwningPlayer();
	return PC && PC->IsLocalController() && PC->HasAuthority();
}

void ULobbyWidget::RefreshLobby()
{
	TimeSinceRefresh = 0.f;
	if (!WidgetTree)
	{
		return;
	}

	const UWorld* World = GetWorld();
	const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
	const APlayerController* PC = GetOwningPlayer();
	const AArenaPlayerState* LocalPS = PC ? PC->GetPlayerState<AArenaPlayerState>() : nullptr;

	int32 NumPlayers = 0;
	int32 NumReady = 0;
	FString Signature;
	TArray<const APlayerState*> Players;
	if (GS)
	{
		for (const APlayerState* PS : GS->PlayerArray)
		{
			if (!PS || PS->IsOnlyASpectator())
			{
				continue;
			}
			const AArenaPlayerState* ArenaPS = Cast<AArenaPlayerState>(PS);
			const bool bReady = ArenaPS && ArenaPS->IsLobbyReady();
			++NumPlayers;
			NumReady += bReady ? 1 : 0;
			Players.Add(PS);
			Signature += ArenaUI::SafePlayerName(PS);
			Signature += bReady ? TEXT("|1;") : TEXT("|0;");
		}
	}

	// Rebuild rows only when something changed.
	if (PlayerListBox && Signature != LastPlayerListSignature)
	{
		LastPlayerListSignature = Signature;
		PlayerListBox->ClearChildren();
		for (const APlayerState* PS : Players)
		{
			const AArenaPlayerState* ArenaPS = Cast<AArenaPlayerState>(PS);
			const bool bReady = ArenaPS && ArenaPS->IsLobbyReady();
			const bool bIsLocal = (PS == LocalPS);

			UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			const FString NameStr = bIsLocal ? FString::Printf(TEXT("%s (Ty)"), *ArenaUI::SafePlayerName(PS)) : ArenaUI::SafePlayerName(PS);
			ArenaUI::AddCell(WidgetTree, Row, NameStr, 380.f, 20.f, bIsLocal ? ArenaUI::ColorAccent : ArenaUI::ColorText);
			ArenaUI::AddCell(WidgetTree, Row, bReady ? TEXT("Gotowy") : TEXT("Oczekuje"), 160.f, 20.f,
				bReady ? ArenaUI::ColorGood : ArenaUI::ColorMuted, true);
			if (UVerticalBoxSlot* RowSlot = PlayerListBox->AddChildToVerticalBox(Row))
			{
				RowSlot->SetPadding(FMargin(0.f, 2.f));
			}
		}
	}

	const bool bLocalReady = LocalPS && LocalPS->IsLobbyReady();
	if (ReadyButtonLabel)
	{
		ReadyButtonLabel->SetText(FText::FromString(bLocalReady ? TEXT("Anuluj gotowosc") : TEXT("Gotowy")));
	}
	if (BTN_Ready)
	{
		BTN_Ready->SetBackgroundColor(bLocalReady ? FLinearColor(0.45f, 0.45f, 0.5f, 1.f) : FLinearColor(0.15f, 0.6f, 0.25f, 1.f));
	}

	const bool bHost = IsLocalPlayerHost();
	if (BTN_StartMatch)
	{
		BTN_StartMatch->SetVisibility(bHost ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}

	if (StatusText)
	{
		FString Status = FString::Printf(TEXT("Gotowi: %d/%d"), NumReady, NumPlayers);
		if (NumPlayers > 0 && NumReady == NumPlayers)
		{
			Status += bHost ? TEXT("  -  wszyscy gotowi, mozesz zaczac!") : TEXT("  -  czekamy na start hosta...");
		}
		StatusText->SetText(FText::FromString(Status));
	}
}

void ULobbyWidget::HandleReadyClicked()
{
	APlayerController* PC = GetOwningPlayer();
	if (ALobbyPlayerController* LobbyPC = Cast<ALobbyPlayerController>(PC))
	{
		LobbyPC->ServerToggleReady();
	}
	else if (AArenaPlayerState* PS = PC ? PC->GetPlayerState<AArenaPlayerState>() : nullptr)
	{
		PS->ServerSetLobbyReady(!PS->IsLobbyReady());
	}
}

void ULobbyWidget::HandleStartClicked()
{
	if (ALobbyPlayerController* LobbyPC = Cast<ALobbyPlayerController>(GetOwningPlayer()))
	{
		LobbyPC->ServerRequestStartMatch();
		if (StatusText)
		{
			StatusText->SetText(FText::FromString(TEXT("Uruchamianie meczu...")));
		}
	}
}

void ULobbyWidget::HandleLeaveClicked()
{
	if (UJumperGameInstance* GI = Cast<UJumperGameInstance>(GetGameInstance()))
	{
		GI->LeaveArenaSession();
	}
}
