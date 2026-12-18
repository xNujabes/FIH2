// Widget Slate de l'écran de chargement : fond plein, titre du jeu, indicateur animé et texte d'état.
// Slate pur (pas d'UMG) : MoviePlayer le dessine sur son propre fil pendant le chargement bloquant d'une carte,
// donc il ne lit aucun UObject après sa construction (toutes les valeurs sont copiées dans les arguments).

#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateColorBrush.h"
#include "Widgets/SCompoundWidget.h"

class STextBlock;

class SFIH2LoadingScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFIH2LoadingScreen)
		: _BackgroundColor(FLinearColor::Black)
		, _TitleColor(FLinearColor::White)
		, _MutedColor(FLinearColor::Gray)
		, _AccentColor(FLinearColor::White)
		, _TitleSize(84)
		, _SubtitleSize(24)
		, _StatusSize(20)
	{}
		SLATE_ARGUMENT(FLinearColor, BackgroundColor)
		SLATE_ARGUMENT(FLinearColor, TitleColor)
		SLATE_ARGUMENT(FLinearColor, MutedColor)
		SLATE_ARGUMENT(FLinearColor, AccentColor)
		SLATE_ARGUMENT(FText, Title)
		SLATE_ARGUMENT(FText, Subtitle)
		SLATE_ARGUMENT(FText, Status)
		SLATE_ARGUMENT(int32, TitleSize)
		SLATE_ARGUMENT(int32, SubtitleSize)
		SLATE_ARGUMENT(int32, StatusSize)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** Change le texte d'état (fil du jeu uniquement : écran posé sur le viewport, pas celui de MoviePlayer). */
	void SetStatus(const FText& InStatus);

private:
	FSlateColorBrush BackgroundBrush = FSlateColorBrush(FLinearColor::Black);
	TSharedPtr<STextBlock> StatusText;
};
