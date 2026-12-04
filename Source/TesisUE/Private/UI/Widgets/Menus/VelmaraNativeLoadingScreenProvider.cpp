#include "UI/Widgets/Menus/VelmaraNativeLoadingScreenProvider.h"
#include "UI/Widgets/Menus/VelmaraLoadingScreenWidget.h"
#include "UI/Style/VelmaraUITheme.h"
#include "Engine/Texture2D.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	constexpr double SpinnerDegreesPerSecond = 30.0;

	class SVelmaraNativeLoadingScreen : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SVelmaraNativeLoadingScreen) {}
			SLATE_ARGUMENT(UTexture2D*, BackgroundTexture)
			SLATE_ARGUMENT(UTexture2D*, BottomGradientTexture)
			SLATE_ARGUMENT(UTexture2D*, SeparatorTexture)
			SLATE_ARGUMENT(UTexture2D*, SpinnerTexture)
			SLATE_ARGUMENT(FText, TipText)
			SLATE_ARGUMENT(FSlateFontInfo, HeaderFont)
			SLATE_ARGUMENT(FSlateFontInfo, TipFont)
			SLATE_ARGUMENT(FSlateFontInfo, LoadingLabelFont)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			VoidBrush = FVelmaraUITheme::MakeSolidBrush(FVelmaraUITheme::Void(1.0f));
			BackgroundBrush = FVelmaraUITheme::MakeImageBrush(InArgs._BackgroundTexture, FVector2D(1920.0f, 1080.0f), FLinearColor(0.65f, 0.65f, 0.68f, 1.0f));
			BottomGradientBrush = FVelmaraUITheme::MakeImageBrush(InArgs._BottomGradientTexture, FVector2D(1920.0f, 440.0f), FVelmaraUITheme::Void(1.0f));
			SeparatorBrush = FVelmaraUITheme::MakeImageBrush(InArgs._SeparatorTexture, FVector2D(420.0f, 22.0f), FVelmaraUITheme::Bone(0.80f));
			SpinnerBrush = FVelmaraUITheme::MakeImageBrush(InArgs._SpinnerTexture, FVector2D(74.0f, 74.0f), FVelmaraUITheme::Bone());

			ChildSlot
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					SNew(SImage).Image(&VoidBrush)
				]
				+ SOverlay::Slot()
				[
					SNew(SScaleBox)
					.Stretch(EStretch::ScaleToFill)
					[
						SNew(SImage).Image(&BackgroundBrush)
					]
				]
				+ SOverlay::Slot()
				.VAlign(VAlign_Bottom)
				[
					SNew(SBox)
					.HeightOverride(440.0f)
					[
						SNew(SImage).Image(&BottomGradientBrush)
					]
				]
				+ SOverlay::Slot()
				.HAlign(HAlign_Left)
				.VAlign(VAlign_Bottom)
				.Padding(FMargin(64.0f, 0.0f, 0.0f, 56.0f))
				[
					SNew(SBox)
					.MaxDesiredWidth(840.0f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(FMargin(0.0f, 0.0f, 0.0f, 8.0f))
						[
							SNew(STextBlock)
							.Text(NSLOCTEXT("VelmaraUI", "LoadingTipLabel", "C O N S E J O"))
							.Font(InArgs._HeaderFont)
							.ColorAndOpacity(FVelmaraUITheme::BloodBright())
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Left)
						.Padding(FMargin(0.0f, 0.0f, 0.0f, 12.0f))
						[
							SNew(SBox)
							.WidthOverride(420.0f)
							.HeightOverride(22.0f)
							[
								SNew(SImage).Image(&SeparatorBrush)
							]
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						[
							SNew(STextBlock)
							.Text(InArgs._TipText)
							.Font(InArgs._TipFont)
							.ColorAndOpacity(FVelmaraUITheme::Bone())
							.AutoWrapText(true)
						]
					]
				]
				+ SOverlay::Slot()
				.HAlign(HAlign_Right)
				.VAlign(VAlign_Bottom)
				.Padding(FMargin(0.0f, 0.0f, 64.0f, 56.0f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					.Padding(FMargin(0.0f, 0.0f, 18.0f, 0.0f))
					[
						SNew(SBox)
						.WidthOverride(74.0f)
						.HeightOverride(74.0f)
						[
							SNew(SImage)
							.Image(&SpinnerBrush)
							.RenderTransformPivot(FVector2D(0.5f, 0.5f))
							.RenderTransform(this, &SVelmaraNativeLoadingScreen::GetSpinnerTransform)
						]
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Text(NSLOCTEXT("VelmaraUI", "LoadingLabel", "C A R G A N D O"))
						.Font(InArgs._LoadingLabelFont)
						.ColorAndOpacity(FVelmaraUITheme::BoneMuted())
					]
				]
			];
		}

	private:
		TOptional<FSlateRenderTransform> GetSpinnerTransform() const
		{
			const double AngleDegrees = FMath::Fmod(FPlatformTime::Seconds() * SpinnerDegreesPerSecond, 360.0);
			return FSlateRenderTransform(FQuat2D(FMath::DegreesToRadians(static_cast<float>(AngleDegrees))));
		}

		FSlateBrush VoidBrush;
		FSlateBrush BackgroundBrush;
		FSlateBrush BottomGradientBrush;
		FSlateBrush SeparatorBrush;
		FSlateBrush SpinnerBrush;
	};
}

TSharedPtr<SWidget> UVelmaraNativeLoadingScreenProvider::BuildLoadingScreenWidget(const FStageZeroNativeLoadingScreenContext& Context)
{
	UTexture2D* BackgroundTexture = FVelmaraUITheme::LoadTexture(VelmaraUIPaths::BgMainMenu);
	UTexture2D* BottomGradientTexture = FVelmaraUITheme::LoadTexture(VelmaraUIPaths::GradVFadeBottomUp);
	UTexture2D* SeparatorTexture = FVelmaraUITheme::LoadTexture(VelmaraUIPaths::OrnSepStar);
	UTexture2D* SpinnerTexture = FVelmaraUITheme::LoadTexture(VelmaraUIPaths::SpinnerMoon);
	const FSlateFontInfo HeaderFont = FVelmaraUITheme::GetDisplayFont(16, 260);
	const FSlateFontInfo TipFont = FVelmaraUITheme::GetBodyFont(21, 0);
	const FSlateFontInfo LoadingLabelFont = FVelmaraUITheme::GetDisplayFont(15, 240);

	AssetsKeptAliveWhileShown = { BackgroundTexture, BottomGradientTexture, SeparatorTexture, SpinnerTexture };
	for (const FSlateFontInfo* Font : { &HeaderFont, &TipFont, &LoadingLabelFont })
	{
		AssetsKeptAliveWhileShown.Add(const_cast<UObject*>(Font->FontObject.Get()));
	}

	return SNew(SVelmaraNativeLoadingScreen)
		.BackgroundTexture(BackgroundTexture)
		.BottomGradientTexture(BottomGradientTexture)
		.SeparatorTexture(SeparatorTexture)
		.SpinnerTexture(SpinnerTexture)
		.TipText(UVelmaraLoadingScreenWidget::PickRandomTip())
		.HeaderFont(HeaderFont)
		.TipFont(TipFont)
		.LoadingLabelFont(LoadingLabelFont);
}
