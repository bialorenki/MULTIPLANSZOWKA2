#include "UI/ArenaUIHelpers.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/PanelWidget.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerState.h"

void UArenaIndexedButton::InitIndex(int32 InIndex)
{
	ButtonIndex = InIndex;
	OnClicked.AddUniqueDynamic(this, &UArenaIndexedButton::HandleIndexedClicked);
}

void UArenaIndexedButton::HandleIndexedClicked()
{
	OnIndexedClicked.Broadcast(ButtonIndex);
}

namespace ArenaUI
{
	const FLinearColor ColorText(0.95f, 0.95f, 0.95f, 1.f);
	const FLinearColor ColorAccent(1.f, 0.78f, 0.15f, 1.f);
	const FLinearColor ColorGood(0.35f, 0.9f, 0.4f, 1.f);
	const FLinearColor ColorBad(1.f, 0.35f, 0.3f, 1.f);
	const FLinearColor ColorMuted(0.6f, 0.6f, 0.65f, 1.f);
	const FLinearColor ColorPanel(0.02f, 0.03f, 0.06f, 0.78f);
	const FLinearColor ColorButton(0.12f, 0.35f, 0.75f, 1.f);

	UCanvasPanel* EnsureRootCanvas(UWidgetTree* Tree)
	{
		if (!Tree)
		{
			return nullptr;
		}
		if (UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(Tree->RootWidget))
		{
			return RootCanvas;
		}

		UCanvasPanel* NewCanvas = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		if (!Tree->RootWidget)
		{
			Tree->RootWidget = NewCanvas;
			return NewCanvas;
		}
		if (UPanelWidget* RootPanel = Cast<UPanelWidget>(Tree->RootWidget))
		{
			RootPanel->AddChild(NewCanvas);
			return NewCanvas;
		}
		// Root is a single non-panel widget: wrap it.
		UWidget* OldRoot = Tree->RootWidget;
		Tree->RootWidget = NewCanvas;
		AddToCanvas(NewCanvas, OldRoot, FAnchors(0.f, 0.f, 1.f, 1.f), FVector2D::ZeroVector, FVector2D::ZeroVector);
		return NewCanvas;
	}

	void SetTextColor(UTextBlock* TextBlock, const FLinearColor& Color)
	{
		if (TextBlock)
		{
			TextBlock->SetColorAndOpacity(FSlateColor(Color));
		}
	}

	UTextBlock* MakeText(UWidgetTree* Tree, const FString& Text, float FontSize, const FLinearColor& Color, bool bCentered)
	{
		UTextBlock* TextBlock = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		TextBlock->SetText(FText::FromString(Text));
		FSlateFontInfo Font = TextBlock->GetFont();
		Font.Size = FontSize;
		TextBlock->SetFont(Font);
		SetTextColor(TextBlock, Color);
		TextBlock->SetShadowOffset(FVector2D(1.5f, 1.5f));
		TextBlock->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.85f));
		if (bCentered)
		{
			TextBlock->SetJustification(ETextJustify::Center);
		}
		TextBlock->SetVisibility(ESlateVisibility::HitTestInvisible);
		return TextBlock;
	}

	UButton* MakeButton(UWidgetTree* Tree, const FString& Label, UTextBlock*& OutLabel, TSubclassOf<UButton> ButtonClass, float FontSize)
	{
		TSubclassOf<UButton> ClassToUse = ButtonClass ? ButtonClass : TSubclassOf<UButton>(UButton::StaticClass());
		UButton* Button = Tree->ConstructWidget<UButton>(ClassToUse);
		Button->SetBackgroundColor(ColorButton);
		OutLabel = MakeText(Tree, Label, FontSize, ColorText, true);
		Button->AddChild(OutLabel);
		return Button;
	}

	UBorder* MakePanel(UWidgetTree* Tree, const FLinearColor& Color, const FMargin& Padding)
	{
		UBorder* Border = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Border->SetBrushColor(Color);
		Border->SetPadding(Padding);
		return Border;
	}

	UCanvasPanelSlot* AddToCanvas(UCanvasPanel* Canvas, UWidget* Widget, const FAnchors& Anchors,
		const FVector2D& Alignment, const FVector2D& Position, const FVector2D& Size)
	{
		if (!Canvas || !Widget)
		{
			return nullptr;
		}
		UCanvasPanelSlot* CanvasSlot = Canvas->AddChildToCanvas(Widget);
		if (!CanvasSlot)
		{
			return nullptr;
		}
		CanvasSlot->SetAnchors(Anchors);
		CanvasSlot->SetAlignment(Alignment);
		const bool bStretch = !FMath::IsNearlyEqual(Anchors.Minimum.X, Anchors.Maximum.X) || !FMath::IsNearlyEqual(Anchors.Minimum.Y, Anchors.Maximum.Y);
		if (bStretch)
		{
			CanvasSlot->SetOffsets(FMargin(0.f));
		}
		else if (Size.IsNearlyZero())
		{
			CanvasSlot->SetAutoSize(true);
			CanvasSlot->SetPosition(Position);
		}
		else
		{
			CanvasSlot->SetPosition(Position);
			CanvasSlot->SetSize(Size);
		}
		CanvasSlot->SetZOrder(10);
		return CanvasSlot;
	}

	UTextBlock* AddCell(UWidgetTree* Tree, UHorizontalBox* Row, const FString& Text, float Width,
		float FontSize, const FLinearColor& Color, bool bCentered)
	{
		USizeBox* Box = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Box->SetWidthOverride(Width);
		UTextBlock* Cell = MakeText(Tree, Text, FontSize, Color, bCentered);
		Box->AddChild(Cell);
		if (UHorizontalBoxSlot* RowSlot = Row->AddChildToHorizontalBox(Box))
		{
			RowSlot->SetPadding(FMargin(4.f, 1.f));
			RowSlot->SetVerticalAlignment(VAlign_Center);
		}
		return Cell;
	}

	FString SafePlayerName(const APlayerState* PlayerState)
	{
		if (!PlayerState)
		{
			return TEXT("?");
		}
		FString Name = PlayerState->GetPlayerName();
		if (Name.IsEmpty())
		{
			Name = FString::Printf(TEXT("Gracz %d"), PlayerState->GetPlayerId());
		}
		return Name;
	}
}
