#include "UI/ArenaHUDWidget.h"
#include "UI/ArenaScoreboardWidget.h"
#include "UI/ArenaUIHelpers.h"
#include "Character/JumperCharacter.h"
#include "Gameplay/ArenaGameState.h"
#include "Gameplay/ArenaPlayerController.h"
#include "Gameplay/ArenaPlayerState.h"
#include "Gameplay/PowerUpPad.h"
#include "Network/JumperGameInstance.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

void UArenaHUDWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (IsDesignTime())
	{
		return;
	}

	// Name lookup fallback in case the designer widgets were not bound as variables.
	if (!PB_Turbo)
	{
		PB_Turbo = Cast<UProgressBar>(GetWidgetFromName(TEXT("PB_Turbo")));
	}
	if (!TimerText)
	{
		TimerText = Cast<UTextBlock>(GetWidgetFromName(TEXT("TimerText")));
	}
	BuildDynamicWidgets();
}

void UArenaHUDWidget::BuildDynamicWidgets()
{
	if (!WidgetTree)
	{
		return;
	}
	HUDCanvas = ArenaUI::EnsureRootCanvas(WidgetTree);
	if (!HUDCanvas)
	{
		return;
	}

	if (!PB_Turbo)
	{
		PB_Turbo = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
		PB_Turbo->SetFillColorAndOpacity(FLinearColor(0.1f, 0.8f, 1.f, 1.f));
		ArenaUI::AddToCanvas(HUDCanvas, PB_Turbo, FAnchors(0.5f, 1.f), FVector2D(0.5f, 1.f), FVector2D(0.f, -40.f), FVector2D(360.f, 22.f));
		UTextBlock* TurboLabel = ArenaUI::MakeText(WidgetTree, TEXT("TURBO"), 14.f, ArenaUI::ColorText, true);
		ArenaUI::AddToCanvas(HUDCanvas, TurboLabel, FAnchors(0.5f, 1.f), FVector2D(0.5f, 1.f), FVector2D(0.f, -66.f));
	}
	if (!TimerText)
	{
		TimerText = ArenaUI::MakeText(WidgetTree, TEXT("0:00"), 36.f, ArenaUI::ColorText, true);
		ArenaUI::AddToCanvas(HUDCanvas, TimerText, FAnchors(0.5f, 0.f), FVector2D(0.5f, 0.f), FVector2D(0.f, 16.f));
	}

	// Round info (top-left)
	RoundInfoText = ArenaUI::MakeText(WidgetTree, TEXT(""), 24.f, ArenaUI::ColorAccent);
	ArenaUI::AddToCanvas(HUDCanvas, RoundInfoText, FAnchors(0.f, 0.f), FVector2D(0.f, 0.f), FVector2D(24.f, 16.f));

	OwnPointsText = ArenaUI::MakeText(WidgetTree, TEXT(""), 18.f, ArenaUI::ColorText);
	ArenaUI::AddToCanvas(HUDCanvas, OwnPointsText, FAnchors(0.f, 0.f), FVector2D(0.f, 0.f), FVector2D(24.f, 48.f));

	// Compact live scoreboard (left, under round info)
	if (APlayerController* PC = GetOwningPlayer())
	{
		CompactScoreboard = CreateWidget<UArenaScoreboardWidget>(PC, UArenaScoreboardWidget::StaticClass());
	}
	if (CompactScoreboard)
	{
		CompactScoreboard->SetCompact(true);
		CompactScoreboard->SetVisibility(ESlateVisibility::HitTestInvisible);
		ArenaUI::AddToCanvas(HUDCanvas, CompactScoreboard, FAnchors(0.f, 0.f), FVector2D(0.f, 0.f), FVector2D(20.f, 80.f));
	}

	// Phase banner (center)
	PhaseBannerText = ArenaUI::MakeText(WidgetTree, TEXT(""), 54.f, ArenaUI::ColorAccent, true);
	ArenaUI::AddToCanvas(HUDCanvas, PhaseBannerText, FAnchors(0.5f, 0.3f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);

	// Kill feed (top-right)
	KillFeedBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	KillFeedBox->SetVisibility(ESlateVisibility::HitTestInvisible);
	ArenaUI::AddToCanvas(HUDCanvas, KillFeedBox, FAnchors(1.f, 0.f), FVector2D(1.f, 0.f), FVector2D(-24.f, 16.f));

	// Results overlay (center)
	ResultsOverlay = ArenaUI::MakePanel(WidgetTree, FLinearColor(0.f, 0.f, 0.f, 0.82f), FMargin(28.f, 20.f));
	UVerticalBox* OverlayBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	ResultsOverlay->SetContent(OverlayBox);

	auto AddCentered = [OverlayBox](UWidget* Widget, float BottomPadding)
	{
		if (UVerticalBoxSlot* BoxSlot = OverlayBox->AddChildToVerticalBox(Widget))
		{
			BoxSlot->SetHorizontalAlignment(HAlign_Center);
			BoxSlot->SetPadding(FMargin(0.f, 0.f, 0.f, BottomPadding));
		}
	};

	ResultsTitleText = ArenaUI::MakeText(WidgetTree, TEXT("Koniec rundy"), 42.f, ArenaUI::ColorAccent, true);
	AddCentered(ResultsTitleText, 6.f);
	ResultsWinnerText = ArenaUI::MakeText(WidgetTree, TEXT(""), 28.f, ArenaUI::ColorGood, true);
	AddCentered(ResultsWinnerText, 14.f);

	if (APlayerController* PC = GetOwningPlayer())
	{
		FullScoreboard = CreateWidget<UArenaScoreboardWidget>(PC, UArenaScoreboardWidget::StaticClass());
	}
	if (FullScoreboard)
	{
		FullScoreboard->SetCompact(false);
		AddCentered(FullScoreboard, 14.f);
	}

	ResultsFooterText = ArenaUI::MakeText(WidgetTree, TEXT(""), 18.f, ArenaUI::ColorMuted, true);
	AddCentered(ResultsFooterText, 10.f);

	UTextBlock* ReturnLabel = nullptr;
	ReturnToLobbyButton = ArenaUI::MakeButton(WidgetTree, TEXT("Powrot do lobby"), ReturnLabel, nullptr, 22.f);
	ReturnToLobbyButton->OnClicked.AddUniqueDynamic(this, &UArenaHUDWidget::HandleReturnToLobbyClicked);
	AddCentered(ReturnToLobbyButton, 0.f);
	ReturnToLobbyButton->SetVisibility(ESlateVisibility::Collapsed);

	ArenaUI::AddToCanvas(HUDCanvas, ResultsOverlay, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);
	ResultsOverlay->SetVisibility(ESlateVisibility::Collapsed);

	// Compact music controls hint (bottom-right)
	UBorder* MusicHintPanel = ArenaUI::MakePanel(WidgetTree, FLinearColor(0.f, 0.f, 0.f, 0.5f), FMargin(10.f, 5.f));
	MusicHintPanel->SetVisibility(ESlateVisibility::HitTestInvisible);
	MusicHintText = ArenaUI::MakeText(WidgetTree, TEXT("Muzyka: 45%  [M wycisz | -/+ glosnosc]"), 14.f, ArenaUI::ColorMuted);
	MusicHintPanel->SetContent(MusicHintText);
	ArenaUI::AddToCanvas(HUDCanvas, MusicHintPanel, FAnchors(1.f, 1.f), FVector2D(1.f, 1.f), FVector2D(-20.f, -20.f));

	// Active Power-Up badges (bottom-center, above the Turbo bar)
	UHorizontalBox* PowerUpRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	PowerUpRow->SetVisibility(ESlateVisibility::HitTestInvisible);

	auto AddBadge = [this, PowerUpRow](const TCHAR* InitialText, const FLinearColor& BgColor, const FLinearColor& TextColor, TObjectPtr<UBorder>& OutPanel, TObjectPtr<UTextBlock>& OutText)
	{
		OutPanel = ArenaUI::MakePanel(WidgetTree, BgColor, FMargin(12.f, 5.f));
		OutPanel->SetVisibility(ESlateVisibility::Collapsed);
		OutText = ArenaUI::MakeText(WidgetTree, InitialText, 16.f, TextColor, true);
		OutPanel->SetContent(OutText);
		if (UHorizontalBoxSlot* Slot = PowerUpRow->AddChildToHorizontalBox(OutPanel))
		{
			Slot->SetPadding(FMargin(5.f, 0.f));
			Slot->SetVerticalAlignment(VAlign_Center);
		}
	};

	AddBadge(TEXT("TARCZA"), FLinearColor(0.08f, 0.22f, 0.58f, 0.85f), FLinearColor(0.65f, 0.88f, 1.f, 1.f), ShieldBadgePanel, ShieldBadgeText);
	AddBadge(TEXT("SHOCKWAVE [F]"), FLinearColor(0.58f, 0.22f, 0.03f, 0.88f), FLinearColor(1.f, 0.85f, 0.35f, 1.f), ShockwaveBadgePanel, ShockwaveBadgeText);
	AddBadge(TEXT("SUPER SPREZYNA"), FLinearColor(0.06f, 0.44f, 0.14f, 0.85f), FLinearColor(0.65f, 1.f, 0.70f, 1.f), SpringBadgePanel, SpringBadgeText);

	ArenaUI::AddToCanvas(HUDCanvas, PowerUpRow, FAnchors(0.5f, 1.f), FVector2D(0.5f, 1.f), FVector2D(0.f, -92.f));

	// Target lock-on hint when airborne Drop Ring is directly over an enemy head
	TargetLockHintText = ArenaUI::MakeText(WidgetTree, TEXT("[F] ZDEPCZ!"), 22.f, FLinearColor(1.f, 0.28f, 0.12f, 1.f), true);
	TargetLockHintText->SetVisibility(ESlateVisibility::Collapsed);
	ArenaUI::AddToCanvas(HUDCanvas, TargetLockHintText, FAnchors(0.5f, 0.62f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);
}

void UArenaHUDWidget::NativeConstruct()
{
	// Runs the legacy Blueprint Construct event (which starts the old CountdownTick timer).
	Super::NativeConstruct();

	// Kill legacy BP timers on this widget; the native HUD uses NativeTick only (no timers of its own).
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearAllTimersForObject(this);
	}

	// Remove the legacy Get_PB_Turbo_Percent property binding so it cannot override SetPercent().
	if (PB_Turbo)
	{
		PB_Turbo->PercentDelegate.Unbind();
	}

	if (UJumperGameInstance* GI = Cast<UJumperGameInstance>(GetGameInstance()))
	{
		GI->OnMusicSettingsChanged.AddUniqueDynamic(this, &UArenaHUDWidget::HandleMusicSettingsChanged);
		BoundGameInstance = GI;
	}
	RefreshMusicHint();

	TryBindGameState();
}

void UArenaHUDWidget::NativeDestruct()
{
	if (UJumperGameInstance* GI = BoundGameInstance.Get())
	{
		GI->OnMusicSettingsChanged.RemoveDynamic(this, &UArenaHUDWidget::HandleMusicSettingsChanged);
	}
	BoundGameInstance.Reset();
	UnbindGameState();
	if (bOverlayVisible)
	{
		if (AArenaPlayerController* PC = Cast<AArenaPlayerController>(GetOwningPlayer()))
		{
			PC->SetArenaUIMode(false);
		}
	}
	Super::NativeDestruct();
}

void UArenaHUDWidget::TryBindGameState()
{
	if (BoundGameState.IsValid())
	{
		return;
	}
	UWorld* World = GetWorld();
	AArenaGameState* GS = World ? World->GetGameState<AArenaGameState>() : nullptr;
	if (!GS)
	{
		return;
	}
	GS->OnStompKillFeed.AddUniqueDynamic(this, &UArenaHUDWidget::HandleStompKillFeed);
	GS->OnArenaFeedMessage.AddUniqueDynamic(this, &UArenaHUDWidget::HandleArenaFeedMessage);
	GS->OnRoundPhaseChanged.AddUniqueDynamic(this, &UArenaHUDWidget::HandleRoundPhaseChanged);
	BoundGameState = GS;
	if (GS->GetRoundPhase() == EArenaRoundPhase::InRound)
	{
		LocalInRoundStartTime = -100.0; // joined mid-round, no "START!" flash
	}
}

void UArenaHUDWidget::UnbindGameState()
{
	if (AArenaGameState* GS = BoundGameState.Get())
	{
		GS->OnStompKillFeed.RemoveDynamic(this, &UArenaHUDWidget::HandleStompKillFeed);
		GS->OnArenaFeedMessage.RemoveDynamic(this, &UArenaHUDWidget::HandleArenaFeedMessage);
		GS->OnRoundPhaseChanged.RemoveDynamic(this, &UArenaHUDWidget::HandleRoundPhaseChanged);
	}
	BoundGameState.Reset();
}

void UArenaHUDWidget::HandleRoundPhaseChanged(EArenaRoundPhase NewPhase)
{
	if (NewPhase == EArenaRoundPhase::InRound)
	{
		if (const UWorld* World = GetWorld())
		{
			LocalInRoundStartTime = World->GetTimeSeconds();
		}
	}
}

void UArenaHUDWidget::HandleStompKillFeed(APlayerState* Killer, APlayerState* Victim)
{
	const FString VictimName = ArenaUI::SafePlayerName(Victim);
	const FString Message = Killer
		? FString::Printf(TEXT("%s zdeptal %s!"), *ArenaUI::SafePlayerName(Killer), *VictimName)
		: FString::Printf(TEXT("%s spadl z areny!"), *VictimName);

	const APlayerController* PC = GetOwningPlayer();
	const APlayerState* LocalPS = PC ? PC->PlayerState : nullptr;
	FLinearColor Color = ArenaUI::ColorText;
	if (LocalPS && Killer == LocalPS)
	{
		Color = ArenaUI::ColorGood;
	}
	else if (LocalPS && Victim == LocalPS)
	{
		Color = ArenaUI::ColorBad;
	}
	PushFeedLine(Message, Color);
}

void UArenaHUDWidget::HandleArenaFeedMessage(const FString& Message, FLinearColor Color)
{
	PushFeedLine(Message, Color);
}

void UArenaHUDWidget::PushFeedLine(const FString& Message, const FLinearColor& Color)
{
	if (!KillFeedBox || !WidgetTree)
	{
		return;
	}
	UTextBlock* Entry = ArenaUI::MakeText(WidgetTree, Message, 18.f, Color);
	if (UVerticalBoxSlot* EntrySlot = KillFeedBox->AddChildToVerticalBox(Entry))
	{
		EntrySlot->SetHorizontalAlignment(HAlign_Right);
		EntrySlot->SetPadding(FMargin(0.f, 2.f));
	}

	FKillFeedEntry NewEntry;
	NewEntry.Text = Entry;
	NewEntry.ExpireTime = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0) + KillFeedEntrySeconds;
	KillFeedEntries.Add(NewEntry);

	while (KillFeedEntries.Num() > KillFeedMaxEntries)
	{
		if (UTextBlock* Old = KillFeedEntries[0].Text.Get())
		{
			Old->RemoveFromParent();
		}
		KillFeedEntries.RemoveAt(0);
	}
}

void UArenaHUDWidget::HandleReturnToLobbyClicked()
{
	if (AArenaPlayerController* PC = Cast<AArenaPlayerController>(GetOwningPlayer()))
	{
		PC->ServerRequestReturnToLobby();
	}
}

void UArenaHUDWidget::HandleMusicSettingsChanged(float Volume, bool bMuted)
{
	RefreshMusicHint();
}

void UArenaHUDWidget::RefreshMusicHint()
{
	if (!MusicHintText)
	{
		return;
	}
	const UJumperGameInstance* GI = Cast<UJumperGameInstance>(GetGameInstance());
	if (!GI)
	{
		return;
	}
	const FString Text = GI->IsMusicMuted()
		? TEXT("Muzyka: WYCISZONA  [M wlacz | -/+ glosnosc]")
		: FString::Printf(TEXT("Muzyka: %d%%  [M wycisz | -/+ glosnosc]"), FMath::RoundToInt(GI->GetMusicVolume() * 100.f));
	MusicHintText->SetText(FText::FromString(Text));
}

void UArenaHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	TryBindGameState();

	UpdateTurbo();
	UpdatePowerUpBadges();
	const AArenaGameState* GS = BoundGameState.Get();
	UpdateRoundInfo(GS);
	UpdateOverlay(GS);
	UpdateKillFeed();
}

void UArenaHUDWidget::UpdatePowerUpBadges()
{
	const AJumperCharacter* Jumper = Cast<AJumperCharacter>(GetOwningPlayerPawn());

	if (ShieldBadgePanel && ShieldBadgeText)
	{
		const bool bHasShield = Jumper && Jumper->HasActiveShield();
		ShieldBadgePanel->SetVisibility(bHasShield ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (bHasShield)
		{
			ShieldBadgeText->SetText(FText::FromString(FString::Printf(TEXT("TARCZA  %.1fs"), Jumper->GetShieldTimeRemaining())));
		}
	}

	if (ShockwaveBadgePanel && ShockwaveBadgeText)
	{
		const bool bHasShockwave = Jumper && Jumper->HasShockwaveArmed();
		ShockwaveBadgePanel->SetVisibility(bHasShockwave ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (bHasShockwave)
		{
			ShockwaveBadgeText->SetText(FText::FromString(TEXT("SHOCKWAVE GOTOWY [F]")));
		}
	}

	if (SpringBadgePanel && SpringBadgeText)
	{
		const bool bHasSpring = Jumper && Jumper->HasSuperSpring();
		SpringBadgePanel->SetVisibility(bHasSpring ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (bHasSpring)
		{
			SpringBadgeText->SetText(FText::FromString(FString::Printf(TEXT("SUPER SPREZYNA  %.1fs"), Jumper->GetSuperSpringTimeRemaining())));
		}
	}

	if (TargetLockHintText)
	{
		const bool bLocked = Jumper && Jumper->IsDropRingTargetLocked();
		TargetLockHintText->SetVisibility(bLocked ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UArenaHUDWidget::UpdateTurbo()
{
	if (!PB_Turbo)
	{
		return;
	}
	if (const AJumperCharacter* Jumper = Cast<AJumperCharacter>(GetOwningPlayerPawn()))
	{
		PB_Turbo->SetPercent(Jumper->GetTurboEnergyPercent());
	}
}

void UArenaHUDWidget::UpdateRoundInfo(const AArenaGameState* GS)
{
	if (!GS)
	{
		if (PhaseBannerText)
		{
			PhaseBannerText->SetText(FText::GetEmpty());
		}
		return;
	}

	const EArenaRoundPhase Phase = GS->GetRoundPhase();

	if (TimerText)
	{
		TimerText->SetText(GS->GetPhaseTimeRemainingText());
	}

	if (RoundInfoText)
	{
		const FString RoundStr = GS->GetCurrentRound() > 0
			? FString::Printf(TEXT("Runda %d/%d"), GS->GetCurrentRound(), GS->GetTotalRounds())
			: FString(TEXT("Rozgrzewka"));
		RoundInfoText->SetText(FText::FromString(RoundStr));
	}

	const APlayerController* PC = GetOwningPlayer();
	if (OwnPointsText)
	{
		const AArenaPlayerState* OwnPS = PC ? PC->GetPlayerState<AArenaPlayerState>() : nullptr;
		OwnPointsText->SetText(OwnPS
			? FText::FromString(FString::Printf(TEXT("Twoje punkty: %d   Wygrane rundy: %d"), OwnPS->RoundPoints, OwnPS->RoundWins))
			: FText::GetEmpty());
	}

	if (!PhaseBannerText)
	{
		return;
	}

	FString Banner;
	FLinearColor BannerColor = ArenaUI::ColorAccent;
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const AJumperCharacter* OwnJumper = Cast<AJumperCharacter>(GetOwningPlayerPawn());

	switch (Phase)
	{
	case EArenaRoundPhase::WaitingForPlayers:
		Banner = TEXT("Oczekiwanie na graczy...");
		BannerColor = ArenaUI::ColorText;
		break;
	case EArenaRoundPhase::PreRound:
		Banner = FString::Printf(TEXT("START ZA %d..."), FMath::Max(1, FMath::CeilToInt(GS->GetPhaseTimeRemaining())));
		break;
	case EArenaRoundPhase::InRound:
		if (OwnJumper && OwnJumper->IsStompDead())
		{
			Banner = TEXT("Odrodzenie...");
			BannerColor = ArenaUI::ColorBad;
		}
		else if (Now - LocalInRoundStartTime < 1.2)
		{
			Banner = TEXT("START!");
			BannerColor = ArenaUI::ColorGood;
		}
		break;
	case EArenaRoundPhase::PostRound:
	case EArenaRoundPhase::MatchOver:
	default:
		break; // overlay handles these
	}

	PhaseBannerText->SetText(FText::FromString(Banner));
	ArenaUI::SetTextColor(PhaseBannerText, BannerColor);
}

void UArenaHUDWidget::UpdateOverlay(const AArenaGameState* GS)
{
	if (!ResultsOverlay)
	{
		return;
	}
	const EArenaRoundPhase Phase = GS ? GS->GetRoundPhase() : EArenaRoundPhase::WaitingForPlayers;
	const bool bShow = Phase == EArenaRoundPhase::PostRound || Phase == EArenaRoundPhase::MatchOver;

	AArenaPlayerController* ArenaPC = Cast<AArenaPlayerController>(GetOwningPlayer());
	const bool bIsHost = ArenaPC ? ArenaPC->IsArenaHost() : (GetOwningPlayer() && GetOwningPlayer()->HasAuthority());

	if (bShow != bOverlayVisible)
	{
		bOverlayVisible = bShow;
		ResultsOverlay->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		if (CompactScoreboard)
		{
			CompactScoreboard->SetVisibility(bShow ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		}
		if (ArenaPC && bIsHost)
		{
			ArenaPC->SetArenaUIMode(bShow);
		}
	}
	if (!bShow || !GS)
	{
		return;
	}

	const bool bMatchOver = Phase == EArenaRoundPhase::MatchOver;
	if (ResultsTitleText)
	{
		ResultsTitleText->SetText(FText::FromString(bMatchOver
			? FString(TEXT("KONIEC MECZU!"))
			: FString::Printf(TEXT("Koniec rundy %d/%d"), GS->GetCurrentRound(), GS->GetTotalRounds())));
	}
	if (ResultsWinnerText)
	{
		const APlayerState* Winner = bMatchOver ? GS->GetMatchWinner() : GS->GetLastRoundWinner();
		FString WinnerStr = TEXT("Remis!");
		if (Winner)
		{
			const FString WinnerName = ArenaUI::SafePlayerName(Winner);
			WinnerStr = bMatchOver
				? FString::Printf(TEXT("Zwyciezca meczu: %s"), *WinnerName)
				: FString::Printf(TEXT("Runde wygrywa: %s"), *WinnerName);
		}
		ResultsWinnerText->SetText(FText::FromString(WinnerStr));
	}
	if (ResultsFooterText)
	{
		const FString TimeLeft = GS->GetPhaseTimeRemainingText().ToString();
		const FString Footer = bMatchOver
			? FString::Printf(TEXT("Powrot do lobby za %s"), *TimeLeft)
			: FString::Printf(TEXT("Nastepna runda za %s"), *TimeLeft);
		ResultsFooterText->SetText(FText::FromString(Footer));
	}
	if (ReturnToLobbyButton)
	{
		ReturnToLobbyButton->SetVisibility(bIsHost ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
}

void UArenaHUDWidget::UpdateKillFeed()
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	for (int32 Index = KillFeedEntries.Num() - 1; Index >= 0; --Index)
	{
		if (KillFeedEntries[Index].ExpireTime <= Now || !KillFeedEntries[Index].Text.IsValid())
		{
			if (UTextBlock* Old = KillFeedEntries[Index].Text.Get())
			{
				Old->RemoveFromParent();
			}
			KillFeedEntries.RemoveAt(Index);
		}
	}
}
