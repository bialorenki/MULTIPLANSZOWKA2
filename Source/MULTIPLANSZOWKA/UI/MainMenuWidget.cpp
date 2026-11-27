#include "UI/MainMenuWidget.h"
#include "UI/ArenaUIHelpers.h"
#include "Network/JumperGameInstance.h"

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
#include "Kismet/KismetSystemLibrary.h"

UJumperGameInstance* UMainMenuWidget::GetJumperGameInstance() const
{
	return Cast<UJumperGameInstance>(GetGameInstance());
}

void UMainMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (IsDesignTime())
	{
		return;
	}
	if (!BTN_Host)
	{
		BTN_Host = Cast<UButton>(GetWidgetFromName(TEXT("BTN_Host")));
	}
	if (!BTN_Find)
	{
		BTN_Find = Cast<UButton>(GetWidgetFromName(TEXT("BTN_Find")));
	}
	BuildDynamicWidgets();
}

void UMainMenuWidget::BuildDynamicWidgets()
{
	if (!WidgetTree)
	{
		return;
	}
	MenuCanvas = ArenaUI::EnsureRootCanvas(WidgetTree);
	if (!MenuCanvas)
	{
		return;
	}

	// Fallback host/find buttons if the designer ones are missing.
	if (!BTN_Host || !BTN_Find)
	{
		UVerticalBox* ButtonColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UTextBlock* Label = nullptr;
		if (!BTN_Host)
		{
			BTN_Host = ArenaUI::MakeButton(WidgetTree, TEXT("Stworz gre (Steam)"), Label, nullptr, 26.f);
			if (UVerticalBoxSlot* BoxSlot = ButtonColumn->AddChildToVerticalBox(BTN_Host))
			{
				BoxSlot->SetPadding(FMargin(0.f, 6.f));
			}
		}
		if (!BTN_Find)
		{
			BTN_Find = ArenaUI::MakeButton(WidgetTree, TEXT("Szukaj gier"), Label, nullptr, 26.f);
			if (UVerticalBoxSlot* BoxSlot = ButtonColumn->AddChildToVerticalBox(BTN_Find))
			{
				BoxSlot->SetPadding(FMargin(0.f, 6.f));
			}
		}
		ArenaUI::AddToCanvas(MenuCanvas, ButtonColumn, FAnchors(0.5f, 0.35f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);
	}

	// Session list panel (right side)
	UBorder* ListPanel = ArenaUI::MakePanel(WidgetTree, ArenaUI::ColorPanel, FMargin(14.f, 10.f));
	UVerticalBox* ListColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	ListPanel->SetContent(ListColumn);
	UTextBlock* ListTitle = ArenaUI::MakeText(WidgetTree, TEXT("Znalezione gry"), 22.f, ArenaUI::ColorAccent);
	if (UVerticalBoxSlot* TitleSlot = ListColumn->AddChildToVerticalBox(ListTitle))
	{
		TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
	}
	SessionListBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	ListColumn->AddChildToVerticalBox(SessionListBox);
	ArenaUI::AddToCanvas(MenuCanvas, ListPanel, FAnchors(1.f, 0.5f), FVector2D(1.f, 0.5f), FVector2D(-40.f, 0.f), FVector2D(520.f, 360.f));

	// Status (bottom center)
	StatusText = ArenaUI::MakeText(WidgetTree, TEXT(""), 20.f, ArenaUI::ColorText, true);
	StatusText->SetAutoWrapText(true);
	ArenaUI::AddToCanvas(MenuCanvas, StatusText, FAnchors(0.5f, 1.f), FVector2D(0.5f, 1.f), FVector2D(0.f, -40.f), FVector2D(900.f, 60.f));

	// Quit (bottom left)
	UTextBlock* QuitLabel = nullptr;
	BTN_Quit = ArenaUI::MakeButton(WidgetTree, TEXT("Wyjdz"), QuitLabel, nullptr, 22.f);
	BTN_Quit->SetBackgroundColor(FLinearColor(0.6f, 0.12f, 0.12f, 1.f));
	ArenaUI::AddToCanvas(MenuCanvas, BTN_Quit, FAnchors(0.f, 1.f), FVector2D(0.f, 1.f), FVector2D(40.f, -40.f), FVector2D(180.f, 50.f));

	// Music controls (bottom right)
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

	ArenaUI::AddToCanvas(MenuCanvas, MusicPanel, FAnchors(1.f, 1.f), FVector2D(1.f, 1.f), FVector2D(-40.f, -40.f));
}

void UMainMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (bBindNativeButtonHandlers)
	{
		// Drop legacy Blueprint ComponentDelegateBindings (old BP_GI_Game HostGame/FindGames)
		// so they can never fire alongside the native Steam session handlers.
		if (BTN_Host)
		{
			BTN_Host->OnClicked.Clear();
			BTN_Host->OnClicked.AddUniqueDynamic(this, &UMainMenuWidget::HandleHostClicked);
		}
		if (BTN_Find)
		{
			BTN_Find->OnClicked.Clear();
			BTN_Find->OnClicked.AddUniqueDynamic(this, &UMainMenuWidget::HandleFindClicked);
		}
	}
	if (BTN_Quit)
	{
		BTN_Quit->OnClicked.AddUniqueDynamic(this, &UMainMenuWidget::HandleQuitClicked);
	}
	if (BTN_MusicMute)
	{
		BTN_MusicMute->OnClicked.AddUniqueDynamic(this, &UMainMenuWidget::HandleMusicMuteClicked);
	}
	if (BTN_MusicDown)
	{
		BTN_MusicDown->OnClicked.AddUniqueDynamic(this, &UMainMenuWidget::HandleMusicDownClicked);
	}
	if (BTN_MusicUp)
	{
		BTN_MusicUp->OnClicked.AddUniqueDynamic(this, &UMainMenuWidget::HandleMusicUpClicked);
	}
	if (MusicVolumeSlider)
	{
		MusicVolumeSlider->OnValueChanged.AddUniqueDynamic(this, &UMainMenuWidget::HandleMusicSliderChanged);
	}

	if (UJumperGameInstance* GI = GetJumperGameInstance())
	{
		GI->OnHostFinished.AddUniqueDynamic(this, &UMainMenuWidget::HandleHostFinished);
		GI->OnFindFinished.AddUniqueDynamic(this, &UMainMenuWidget::HandleFindFinished);
		GI->OnJoinFinished.AddUniqueDynamic(this, &UMainMenuWidget::HandleJoinFinished);
		GI->OnNetworkFailure.AddUniqueDynamic(this, &UMainMenuWidget::HandleNetworkFailure);
		GI->OnMusicSettingsChanged.AddUniqueDynamic(this, &UMainMenuWidget::HandleMusicSettingsChanged);
		GI->EnsureBackgroundMusicPlaying(GetWorld());
		BoundGameInstance = GI;
		RefreshMusicControls();

		const FString LastError = GI->ConsumeLastNetworkError();
		if (!LastError.IsEmpty())
		{
			SetStatus(FString::Printf(TEXT("Blad polaczenia: %s"), *LastError), true);
		}
		else
		{
			SetStatus(TEXT("Stworz gre albo wyszukaj gry znajomych w Steam."));
		}
	}
	else
	{
		SetStatus(TEXT("Brak JumperGameInstance - ustaw GameInstanceClass na BP_GI_Game."), true);
	}
}

void UMainMenuWidget::NativeDestruct()
{
	if (UJumperGameInstance* GI = BoundGameInstance.Get())
	{
		GI->OnHostFinished.RemoveDynamic(this, &UMainMenuWidget::HandleHostFinished);
		GI->OnFindFinished.RemoveDynamic(this, &UMainMenuWidget::HandleFindFinished);
		GI->OnJoinFinished.RemoveDynamic(this, &UMainMenuWidget::HandleJoinFinished);
		GI->OnNetworkFailure.RemoveDynamic(this, &UMainMenuWidget::HandleNetworkFailure);
		GI->OnMusicSettingsChanged.RemoveDynamic(this, &UMainMenuWidget::HandleMusicSettingsChanged);
	}
	BoundGameInstance.Reset();
	Super::NativeDestruct();
}

void UMainMenuWidget::SetStatus(const FString& Message, bool bIsError)
{
	if (StatusText)
	{
		StatusText->SetText(FText::FromString(Message));
		ArenaUI::SetTextColor(StatusText, bIsError ? ArenaUI::ColorBad : ArenaUI::ColorText);
	}
}

void UMainMenuWidget::SetButtonsEnabled(bool bEnabled)
{
	if (BTN_Host)
	{
		BTN_Host->SetIsEnabled(bEnabled);
	}
	if (BTN_Find)
	{
		BTN_Find->SetIsEnabled(bEnabled);
	}
}

void UMainMenuWidget::HandleHostClicked()
{
	if (UJumperGameInstance* GI = GetJumperGameInstance())
	{
		SetStatus(TEXT("Tworzenie gry..."));
		SetButtonsEnabled(false);
		GI->HostArenaSession(HostMaxPlayers);
	}
}

void UMainMenuWidget::HandleFindClicked()
{
	if (UJumperGameInstance* GI = GetJumperGameInstance())
	{
		SetStatus(TEXT("Szukanie gier w Steam..."));
		if (SessionListBox)
		{
			SessionListBox->ClearChildren();
		}
		SetButtonsEnabled(false);
		GI->FindArenaSessions();
	}
}

void UMainMenuWidget::HandleQuitClicked()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UMainMenuWidget::HandleJoinIndexClicked(int32 SessionIndex)
{
	if (UJumperGameInstance* GI = GetJumperGameInstance())
	{
		SetStatus(TEXT("Dolaczanie do gry..."));
		SetButtonsEnabled(false);
		GI->JoinArenaSessionByIndex(SessionIndex);
	}
}

void UMainMenuWidget::HandleHostFinished(bool bSuccess, const FString& Message)
{
	SetButtonsEnabled(true);
	if (bSuccess)
	{
		SetStatus(TEXT("Gra utworzona - wczytywanie lobby..."));
	}
	else
	{
		SetStatus(FString::Printf(TEXT("Nie udalo sie utworzyc gry: %s"), *Message), true);
	}
}

void UMainMenuWidget::HandleFindFinished(bool bSuccess, const FString& Message)
{
	SetButtonsEnabled(true);
	RebuildSessionList();
	const UJumperGameInstance* GI = GetJumperGameInstance();
	const int32 Count = GI ? GI->GetFoundSessionLabels().Num() : 0;
	if (!bSuccess)
	{
		SetStatus(FString::Printf(TEXT("Blad wyszukiwania: %s"), *Message), true);
	}
	else if (Count == 0)
	{
		SetStatus(TEXT("Nie znaleziono gier. Sprobuj ponownie."));
	}
	else
	{
		SetStatus(FString::Printf(TEXT("Znaleziono gier: %d"), Count));
	}
}

void UMainMenuWidget::HandleJoinFinished(bool bSuccess, const FString& Message)
{
	SetButtonsEnabled(true);
	if (bSuccess)
	{
		SetStatus(TEXT("Dolaczono - wczytywanie lobby..."));
	}
	else
	{
		SetStatus(FString::Printf(TEXT("Nie udalo sie dolaczyc: %s"), *Message), true);
	}
}

void UMainMenuWidget::HandleNetworkFailure(bool bSuccess, const FString& Message)
{
	SetButtonsEnabled(true);
	SetStatus(FString::Printf(TEXT("Blad sieci: %s"), *Message), true);
}

void UMainMenuWidget::HandleMusicMuteClicked()
{
	if (UJumperGameInstance* GI = GetJumperGameInstance())
	{
		GI->ToggleMusicMute();
	}
}

void UMainMenuWidget::HandleMusicDownClicked()
{
	if (UJumperGameInstance* GI = GetJumperGameInstance())
	{
		GI->AdjustMusicVolume(-0.1f);
	}
}

void UMainMenuWidget::HandleMusicUpClicked()
{
	if (UJumperGameInstance* GI = GetJumperGameInstance())
	{
		GI->AdjustMusicVolume(0.1f);
	}
}

void UMainMenuWidget::HandleMusicSliderChanged(float NewValue)
{
	if (bUpdatingMusicSlider)
	{
		return;
	}
	if (UJumperGameInstance* GI = GetJumperGameInstance())
	{
		GI->SetMusicVolume(NewValue);
	}
}

void UMainMenuWidget::HandleMusicSettingsChanged(float Volume, bool bMuted)
{
	RefreshMusicControls();
}

void UMainMenuWidget::RefreshMusicControls()
{
	const UJumperGameInstance* GI = GetJumperGameInstance();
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

void UMainMenuWidget::RebuildSessionList()
{
	if (!SessionListBox || !WidgetTree)
	{
		return;
	}
	SessionListBox->ClearChildren();

	const UJumperGameInstance* GI = GetJumperGameInstance();
	if (!GI)
	{
		return;
	}
	const TArray<FString> Labels = GI->GetFoundSessionLabels();
	for (int32 Index = 0; Index < Labels.Num(); ++Index)
	{
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

		UTextBlock* Label = ArenaUI::MakeText(WidgetTree, Labels[Index], 18.f, ArenaUI::ColorText);
		if (UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(Label))
		{
			LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			LabelSlot->SetVerticalAlignment(VAlign_Center);
		}

		UTextBlock* JoinLabel = nullptr;
		UArenaIndexedButton* JoinButton = Cast<UArenaIndexedButton>(
			ArenaUI::MakeButton(WidgetTree, TEXT("Dolacz"), JoinLabel, UArenaIndexedButton::StaticClass(), 18.f));
		if (JoinButton)
		{
			JoinButton->SetBackgroundColor(FLinearColor(0.15f, 0.6f, 0.25f, 1.f));
			JoinButton->InitIndex(Index);
			JoinButton->OnIndexedClicked.AddUniqueDynamic(this, &UMainMenuWidget::HandleJoinIndexClicked);
			if (UHorizontalBoxSlot* ButtonSlot = Row->AddChildToHorizontalBox(JoinButton))
			{
				ButtonSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
				ButtonSlot->SetVerticalAlignment(VAlign_Center);
			}
		}

		if (UVerticalBoxSlot* RowSlot = SessionListBox->AddChildToVerticalBox(Row))
		{
			RowSlot->SetPadding(FMargin(0.f, 3.f));
		}
	}
}
