// Petites fabriques partagées par les widgets du menu (arbres UMG construits en C++, comme UTutorialPanelWidget).

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "UObject/UnrealType.h"

namespace FIH2Menu
{
	/** Brosse « boîte arrondie » avec contour optionnel. */
	inline FSlateBrush RoundedBrush(const FLinearColor& Fill, float Radius,
		const FLinearColor& Outline = FLinearColor::Transparent, float OutlineWidth = 0.f)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings.CornerRadii = FVector4(Radius, Radius, Radius, Radius);
		Brush.OutlineSettings.Width = OutlineWidth;
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;

		// Par défaut, Slate dessine le contour à pleine opacité même quand le widget est en fondu (opacité 0) :
		// pendant les transitions, les contours restaient visibles et se superposaient à l'écran suivant.
		// bUseBrushTransparency fait suivre au contour l'opacité du widget, mais remplace aussi son alpha par celui
		// du fond : on assombrit sa couleur d'autant pour garder le même rendu sur les fonds sombres du menu.
		FLinearColor OutlineColor = Outline;
		if (Outline.A > 0.f && Fill.A > 0.f)
		{
			Brush.OutlineSettings.bUseBrushTransparency = true;
			const float AlphaRatio = FMath::Min(1.f, Outline.A / Fill.A);
			OutlineColor = FLinearColor(Outline.R * AlphaRatio, Outline.G * AlphaRatio, Outline.B * AlphaRatio, Fill.A);
		}
		Brush.OutlineSettings.Color = FSlateColor(OutlineColor);
		return Brush;
	}

	/** Style de bouton à partir de quatre brosses, sans décalage de contenu à la pression. */
	inline FButtonStyle MakeButtonStyle(const FSlateBrush& Normal, const FSlateBrush& Hovered,
		const FSlateBrush& Pressed, const FSlateBrush& Disabled)
	{
		FButtonStyle Style;
		Style.SetNormal(Normal);
		Style.SetHovered(Hovered);
		Style.SetPressed(Pressed);
		Style.SetDisabled(Disabled);
		Style.SetNormalPadding(FMargin(0.f));
		Style.SetPressedPadding(FMargin(0.f));
		return Style;
	}

	inline void SetFont(UTextBlock* Text, int32 Size, bool bBold = false)
	{
		if (!Text)
		{
			return;
		}
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = Size;
		Font.TypefaceFontName = bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular"));
		Text->SetFont(Font);
	}

	inline UTextBlock* MakeText(UWidgetTree* Tree, const FText& Text, int32 Size, const FLinearColor& Color,
		bool bBold = false, FName Name = NAME_None)
	{
		UTextBlock* Block = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		Block->SetText(Text);
		Block->SetColorAndOpacity(FSlateColor(Color));
		SetFont(Block, Size, bBold);
		return Block;
	}

	/**
	 * Fixe une propriété booléenne par réflexion. Sert à « IsFocusable » des widgets UMG, qui ne se règle
	 * qu'avant la construction du widget Slate et dont l'accès direct en C++ varie selon les versions du moteur.
	 */
	inline void SetBoolProperty(UObject* Object, FName PropertyName, bool bValue)
	{
		if (!Object)
		{
			return;
		}
		if (const FBoolProperty* Property = FindFProperty<FBoolProperty>(Object->GetClass(), PropertyName))
		{
			Property->SetPropertyValue_InContainer(Object, bValue);
		}
	}
}
