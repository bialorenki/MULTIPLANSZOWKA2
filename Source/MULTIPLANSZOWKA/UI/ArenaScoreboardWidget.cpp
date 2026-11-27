#include "UI/ArenaScoreboardWidget.h"
#include "UI/ArenaUIHelpers.h"
#include "Gameplay/ArenaGameState.h"
#include "Gameplay/ArenaPlayerState.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

void UArenaScoreboardWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (IsDesignTime() || !WidgetTree)
	{
		return;
	}

	ScoreboardRootPanel = ArenaUI::MakePanel(WidgetTree, ArenaUI::ColorPanel, FMargin(10.f, 8.f));
	ScoreboardRowsBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	ScoreboardRootPanel->SetContent(ScoreboardRowsBox);
	ScoreboardRootPanel->SetVisibility(ESlateVisibility::HitTestInvisible);

	if (!WidgetTree->RootWidget)
	{
		WidgetTree->RootWidget = ScoreboardRootPanel;
	}
	else if (UPanelWidget* RootPanel = Cast<UPanelWidget>(WidgetTree->RootWidget))
	{
		RootPanel->AddChild(ScoreboardRootPanel);
	}
}

void UArenaScoreboardWidget::NativeConstruct()
{
	Super::NativeConstruct();
	TryBindGameState();
	bDirty = true;
}

void UArenaScoreboardWidget::NativeDestruct()
{
	UnbindGameState();
	Super::NativeDestruct();
}

void UArenaScoreboardWidget::TryBindGameState()
{
	if (BoundGameState.IsValid())
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		if (AArenaGameState* GS = World->GetGameState<AArenaGameState>())
		{
			GS->OnScoreboardChanged.AddUniqueDynamic(this, &UArenaScoreboardWidget::HandleScoreboardChanged);
			BoundGameState = GS;
			bDirty = true;
		}
	}
}

void UArenaScoreboardWidget::UnbindGameState()
{
	if (AArenaGameState* GS = BoundGameState.Get())
	{
		GS->OnScoreboardChanged.RemoveDynamic(this, &UArenaScoreboardWidget::HandleScoreboardChanged);
	}
	BoundGameState.Reset();
}

void UArenaScoreboardWidget::HandleScoreboardChanged()
{
	bDirty = true;
}

void UArenaScoreboardWidget::SetCompact(bool bInCompact)
{
	if (bCompact != bInCompact)
	{
		bCompact = bInCompact;
		bDirty = true;
	}
}

void UArenaScoreboardWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	TryBindGameState();

	TimeSinceRefresh += InDeltaTime;
	// Event-driven, plus a slow fallback (player names arrive late, etc.).
	if (bDirty || TimeSinceRefresh > 1.f)
	{
		RefreshScoreboard();
	}
}

void UArenaScoreboardWidget::RefreshScoreboard()
{
	bDirty = false;
	TimeSinceRefresh = 0.f;
	if (!ScoreboardRowsBox || !WidgetTree)
	{
		return;
	}
	ScoreboardRowsBox->ClearChildren();

	const AArenaGameState* GS = BoundGameState.Get();
	if (!GS)
	{
		return;
	}

	const float FontSize = bCompact ? 14.f : 18.f;
	const float NameWidth = bCompact ? 150.f : 240.f;
	const float StatWidth = 70.f;

	auto AddRow = [this](UHorizontalBox* Row)
	{
		if (UVerticalBoxSlot* RowSlot = ScoreboardRowsBox->AddChildToVerticalBox(Row))
		{
			RowSlot->SetPadding(FMargin(0.f, 1.f));
		}
	};

	if (!bCompact)
	{
		UTextBlock* Title = ArenaUI::MakeText(WidgetTree, TEXT("TABELA WYNIKOW"), 24.f, ArenaUI::ColorAccent, true);
		if (UVerticalBoxSlot* TitleSlot = ScoreboardRowsBox->AddChildToVerticalBox(Title))
		{
			TitleSlot->SetHorizontalAlignment(HAlign_Center);
			TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
		}
	}

	// Header
	{
		UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		ArenaUI::AddCell(WidgetTree, Header, TEXT("Gracz"), NameWidth, FontSize, ArenaUI::ColorMuted);
		ArenaUI::AddCell(WidgetTree, Header, TEXT("Pkt"), StatWidth, FontSize, ArenaUI::ColorMuted, true);
		if (!bCompact)
		{
			ArenaUI::AddCell(WidgetTree, Header, TEXT("Zdept."), StatWidth, FontSize, ArenaUI::ColorMuted, true);
			ArenaUI::AddCell(WidgetTree, Header, TEXT("Smierci"), StatWidth + 10.f, FontSize, ArenaUI::ColorMuted, true);
			ArenaUI::AddCell(WidgetTree, Header, TEXT("Rundy"), StatWidth, FontSize, ArenaUI::ColorMuted, true);
		}
		AddRow(Header);
	}

	const APlayerController* OwningPC = GetOwningPlayer();
	const APlayerState* LocalPS = OwningPC ? OwningPC->PlayerState : nullptr;

	const TArray<AArenaPlayerState*> Players = GS->GetPlayersByScore();
	int32 RowCount = 0;
	for (const AArenaPlayerState* PS : Players)
	{
		if (bCompact && RowCount >= CompactMaxRows)
		{
			break;
		}
		++RowCount;
		const FLinearColor RowColor = (PS == LocalPS) ? ArenaUI::ColorAccent : ArenaUI::ColorText;
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		ArenaUI::AddCell(WidgetTree, Row, FString::Printf(TEXT("%d. %s"), RowCount, *ArenaUI::SafePlayerName(PS)), NameWidth, FontSize, RowColor);
		ArenaUI::AddCell(WidgetTree, Row, FString::FromInt(PS->RoundPoints), StatWidth, FontSize, RowColor, true);
		if (!bCompact)
		{
			ArenaUI::AddCell(WidgetTree, Row, FString::FromInt(PS->StompKills), StatWidth, FontSize, RowColor, true);
			ArenaUI::AddCell(WidgetTree, Row, FString::FromInt(PS->StompDeaths), StatWidth + 10.f, FontSize, RowColor, true);
			ArenaUI::AddCell(WidgetTree, Row, FString::FromInt(PS->RoundWins), StatWidth, FontSize, RowColor, true);
		}
		AddRow(Row);
	}
}
