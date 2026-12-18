#include "SFIH2LoadingScreen.h"

#include "Styling/CoreStyle.h"
#include "Widgets/Images/SThrobber.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

void SFIH2LoadingScreen::Construct(const FArguments& InArgs)
{
	BackgroundBrush = FSlateColorBrush(InArgs._BackgroundColor);

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(&BackgroundBrush)
		.Padding(0.f)
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			SNew(SVerticalBox)

			// Titre centré à l'écran.
			+ SVerticalBox::Slot()
			.FillHeight(1.f)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				[
					SNew(STextBlock)
					.Text(InArgs._Title)
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", InArgs._TitleSize))
					.ColorAndOpacity(FSlateColor(InArgs._TitleColor))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(0.f, 8.f, 0.f, 0.f)
				[
					SNew(STextBlock)
					.Text(InArgs._Subtitle)
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", InArgs._SubtitleSize))
					.ColorAndOpacity(FSlateColor(InArgs._MutedColor))
				]
			]

			// Indicateur et état en bas à droite, à l'écart du titre.
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Right)
			.Padding(0.f, 0.f, 72.f, 64.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(0.f, 0.f, 16.f, 0.f)
				[
					SAssignNew(StatusText, STextBlock)
					.Text(InArgs._Status)
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", InArgs._StatusSize))
					.ColorAndOpacity(FSlateColor(InArgs._MutedColor))
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					SNew(SBorder)
					.BorderImage(FCoreStyle::Get().GetBrush("NoBorder"))
					.Padding(0.f)
					.ColorAndOpacity(InArgs._AccentColor)
					[
						SNew(SBox)
						.WidthOverride(40.f)
						.HeightOverride(40.f)
						[
							SNew(SCircularThrobber)
							.Radius(18.f)
							.NumPieces(8)
							.Period(1.2f)
						]
					]
				]
			]
		]
	];
}

void SFIH2LoadingScreen::SetStatus(const FText& InStatus)
{
	if (StatusText.IsValid())
	{
		StatusText->SetText(InStatus);
	}
}
