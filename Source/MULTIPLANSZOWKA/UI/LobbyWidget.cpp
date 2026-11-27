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
#include "Components/SizeBox.h"
#include "Components/Slider.h"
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

	// Music controls (top right)
	UBorder* MusicPanel = ArenaUI::MakePanel(WidgetTree, ArenaUI::ColorPanel, FMargin(12.f, 8.f));
	UHorizontalBox* MusicRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	MusicPanel->SetContent(MusicRow);

	auto AddMusicChild = [MusicRow](UWidget* W, float PadRight = 8.f)
	{
		if (UHorizontalBoxSlot* S = MusicRow->AddChildToHorizontalBox(W))
		{
			S->SetVerticalAlignment(VAlign_Center);
			S->SetPadding(FMargin(0.f, 0.f, PadRight, 0.f));
		}
	};

	UTextBlock* MuteLbl = nullptr;
	BTN_MusicMute = ArenaUI::MakeButton(WidgetTree, TEXT("Muzyka: WL"), MuteLbl, nullptr, 15.f);
	MusicMuteLabel = MuteLbl;
	AddMusicChild(BTN_MusicMute, 8.f);

	UTextBlock* DownLbl = nullptr;
	BTN_MusicDown = ArenaUI::MakeButton(WidgetTree, TEXT("-"), DownLbl, nullptr, 16.f);
	AddMusicChild(BTN_MusicDown, 6.f);

	USizeBox* SliderBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	SliderBox->SetWidthOverride(130.f);
	MusicVolumeSlider = WidgetTree->ConstructWidget<USlider>(USlider::StaticClass());
	MusicVolumeSlider->SetMinValue(0.f);
	MusicVolumeSlider->SetMaxValue(1.f);
	MusicVolumeSlider->SetStepSize(0.05f);
	SliderBox->AddChild(MusicVolumeSlider);
	AddMusicChild(SliderBox, 6.f);

	UTextBlock* UpLbl = nullptr;
	BTN_MusicUp = ArenaUI::MakeButton(WidgetTree, TEXT("+"), UpLbl, nullptr, 16.f);
	AddMusicChild(BTN_MusicUp, 8.f);

	MusicVolumeLabel = ArenaUI::MakeText(WidgetTree, TEXT("45%"), 16.f, ArenaUI::ColorText);
	AddMusicChild(MusicVolumeLabel, 0.f);

	ArenaUI::AddToCanvas(LobbyCanvas, MusicPanel, FAnchors(1.f, 0.f), FVector2D(1.f, 0.f), FVector2D(-30.f, 24.f));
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
	if (BTN_MusicMute)
	{
		BTN_MusicMute->OnClicked.AddUniqueDynamic(this, &ULobbyWidget::HandleMusicMuteClicked);
	}
	if (BTN_MusicDown)
	{
		BTN_MusicDown->OnClicked.AddUniqueDynamic(this, &ULobbyWidget::HandleMusicDownClicked);
	}
	if (BTN_MusicUp)
	{
		BTN_MusicUp->OnClicked.AddUniqueDynamic(this, &ULobbyWidget::HandleMusicUpClicked);
	}
	if (MusicVolumeSlider)
	{
		MusicVolumeSlider->OnValueChanged.AddUniqueDynamic(this, &ULobbyWidget::HandleMusicSliderChanged);
	}
	if (UJumperGameInstance* GI = Cast<UJumperGameInstance>(GetGameInstance()))
	{
		GI->OnMusicSettingsChanged.AddUniqueDynamic(this, &ULobbyWidget::HandleMusicSettingsChanged);
		GI->EnsureBackgroundMusicPlaying(GetWorld());
		BoundGameInstance = GI;
	}
	LastPlayerListSignature.Reset();
	RefreshLobby();
	RefreshMusicControls();
}

void ULobbyWidget::NativeDestruct()
{
	if (UJumperGameInstance* GI = BoundGameInstance.Get())
	{
		GI->OnMusicSettingsChanged.RemoveDynamic(this, &ULobbyWidget::HandleMusicSettingsChanged);
	}
	BoundGameInstance.Reset();
	Super::NativeDestruct();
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

void ULobbyWidget::HandleMusicMuteClicked()
{
	if (UJumperGameInstance* GI = Cast<UJumperGameInstance>(GetGameInstance()))
	{
		GI->ToggleMusicMute();
	}
}

void ULobbyWidget::HandleMusicDownClicked()
{
	if (UJumperGameInstance* GI = Cast<UJumperGameInstance>(GetGameInstance()))
	{
		GI->AdjustMusicVolume(-0.1f);
	}
}

void ULobbyWidget::HandleMusicUpClicked()
{
	if (UJumperGameInstance* GI = Cast<UJumperGameInstance>(GetGameInstance()))
	{
		GI->AdjustMusicVolume(0.1f);
	}
}

void ULobbyWidget::HandleMusicSliderChanged(float NewValue)
{
	if (bUpdatingMusicSlider)
	{
		return;
	}
	if (UJumperGameInstance* GI = Cast<UJumperGameInstance>(GetGameInstance()))
	{
		GI->SetMusicVolume(NewValue);
	}
}

void ULobbyWidget::HandleMusicSettingsChanged(float Volume, bool bMuted)
{
	RefreshMusicControls();
}

void ULobbyWidget::RefreshMusicControls()
{
	const UJumperGameInstance* GI = Cast<UJumperGameInstance>(GetGameInstance());
	if (!GI)
	{
		return;
	}
	const float Vol = GI->GetMusicVolume();
	const bool bMuted = GI->IsMusicMuted();
	if (MusicMuteLabel)
	{
		MusicMuteLabel->SetText(FText::FromString(bMuted ? TEXT("Muzyka: WYL") : TEXT("Muzyka: WL")));
	}
	if (BTN_MusicMute)
	{
		BTN_MusicMute->SetBackgroundColor(bMuted ? FLinearColor(0.55f, 0.2f, 0.2f, 1.f) : FLinearColor(0.18f, 0.55f, 0.28f, 1.f));
	}
	if (MusicVolumeLabel)
	{
		MusicVolumeLabel->SetText(FText::FromString(bMuted ? TEXT("0%") : FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Vol * 100.f))));
	}
	if (MusicVolumeSlider)
	{
		bUpdatingMusicSlider = true;
		MusicVolumeSlider->SetValue(bMuted ? 0.f : Vol);
		bUpdatingMusicSlider = false;
	}
}
