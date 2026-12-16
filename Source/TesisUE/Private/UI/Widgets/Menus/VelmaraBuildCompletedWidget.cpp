#include "UI/Widgets/Menus/VelmaraBuildCompletedWidget.h"
#include "Blueprint/WidgetTree.h"
#include "CommonTextBlock.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "SceneEvents/VelmaraGameInstance.h"
#include "UI/Style/VelmaraUITheme.h"
#include "UI/Widgets/Common/VelmaraButtonBase.h"
#include "UI/Widgets/Common/VelmaraConfirmModalWidget.h"
#include "UI/Widgets/Common/VelmaraFooterBar.h"

UVelmaraBuildCompletedWidget::UVelmaraBuildCompletedWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bIsBackHandler = false;
	bSupportsActivationFocus = true;
	bAutoActivate = true;
}

TOptional<FUIInputConfig> UVelmaraBuildCompletedWidget::GetDesiredInputConfig() const
{
	return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture, false);
}

TSharedRef<SWidget> UVelmaraBuildCompletedWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildScreenTree();
	}
	return Super::RebuildWidget();
}

void UVelmaraBuildCompletedWidget::BuildScreenTree()
{
	FadeRoot = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("BuildCompletedRoot"));
	FadeRoot->SetRenderOpacity(0.0f);
	WidgetTree->RootWidget = FadeRoot;

	UBorder* VoidBackdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BuildCompletedVoidBg"));
	VoidBackdrop->SetBrush(FVelmaraUITheme::MakeSolidBrush(FVelmaraUITheme::Void(0.94f)));
	if (UOverlaySlot* BgSlot = FadeRoot->AddChildToOverlay(VoidBackdrop))
	{
		BgSlot->SetHorizontalAlignment(HAlign_Fill);
		BgSlot->SetVerticalAlignment(VAlign_Fill);
	}

	UImage* BloodVignette = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("BuildCompletedVignette"));
	BloodVignette->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	BloodVignette->SetBrush(FVelmaraUITheme::MakeImageBrush(
		FVelmaraUITheme::LoadTexture(VelmaraUIPaths::GradVignetteRadial),
		FVector2D(512.0f, 512.0f),
		FVelmaraUITheme::BloodDried(0.85f)));
	if (UOverlaySlot* VigSlot = FadeRoot->AddChildToOverlay(BloodVignette))
	{
		VigSlot->SetHorizontalAlignment(HAlign_Fill);
		VigSlot->SetVerticalAlignment(VAlign_Fill);
	}

	UVerticalBox* CenterVBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("BuildCompletedCenterVBox"));
	if (UOverlaySlot* CenterSlot = FadeRoot->AddChildToOverlay(CenterVBox))
	{
		CenterSlot->SetHorizontalAlignment(HAlign_Center);
		CenterSlot->SetVerticalAlignment(VAlign_Center);
	}

	auto AddStarSeparator = [this, CenterVBox](const TCHAR* Name, float BottomPadding)
	{
		USizeBox* SepSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), Name);
		SepSize->SetWidthOverride(640.0f);
		SepSize->SetHeightOverride(30.0f);
		UImage* Sep = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Sep->SetBrush(FVelmaraUITheme::MakeImageBrush(
			FVelmaraUITheme::LoadTexture(VelmaraUIPaths::OrnSepStar),
			FVector2D(640.0f, 30.0f),
			FVelmaraUITheme::Bone(0.75f)));
		SepSize->SetContent(Sep);
		if (UVerticalBoxSlot* SepSlot = CenterVBox->AddChildToVerticalBox(SepSize))
		{
			SepSlot->SetHorizontalAlignment(HAlign_Center);
			SepSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, BottomPadding));
		}
	};

	AddStarSeparator(TEXT("BuildCompletedTopSep"), 12.0f);

	UOverlay* BannerOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("BuildCompletedBanner"));
	if (UVerticalBoxSlot* BannerSlot = CenterVBox->AddChildToVerticalBox(BannerOverlay))
	{
		BannerSlot->SetHorizontalAlignment(HAlign_Center);
		BannerSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 12.0f));
	}

	USizeBox* StrokeSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BuildCompletedStrokeSize"));
	StrokeSize->SetWidthOverride(1180.0f);
	StrokeSize->SetHeightOverride(180.0f);
	UImage* BloodStroke = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("BuildCompletedBloodStroke"));
	BloodStroke->SetBrush(FVelmaraUITheme::MakeImageBrush(
		FVelmaraUITheme::LoadTexture(VelmaraUIPaths::MaskBloodStrokeLongA),
		FVector2D(1180.0f, 180.0f),
		FVelmaraUITheme::Blood(0.90f)));
	StrokeSize->SetContent(BloodStroke);
	if (UOverlaySlot* StrokeSlot = BannerOverlay->AddChildToOverlay(StrokeSize))
	{
		StrokeSlot->SetHorizontalAlignment(HAlign_Center);
		StrokeSlot->SetVerticalAlignment(VAlign_Center);
	}

	UCommonTextBlock* TitleText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("BuildCompletedTitle"));
	TitleText->SetText(NSLOCTEXT("VelmaraUI", "BuildCompletedTitle", "GRACIAS POR JUGAR"));
	TitleText->SetFont(FVelmaraUITheme::GetDisplayFont(56, 320));
	TitleText->SetColorAndOpacity(FSlateColor(FVelmaraUITheme::Bone()));
	TitleText->SetJustification(ETextJustify::Center);
	if (UOverlaySlot* TextSlot = BannerOverlay->AddChildToOverlay(TitleText))
	{
		TextSlot->SetHorizontalAlignment(HAlign_Center);
		TextSlot->SetVerticalAlignment(VAlign_Center);
	}

	AddStarSeparator(TEXT("BuildCompletedBotSep"), 28.0f);

	USizeBox* ThanksSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BuildCompletedThanksSize"));
	ThanksSize->SetWidthOverride(760.0f);
	UCommonTextBlock* ThanksText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("BuildCompletedThanks"));
	ThanksText->SetText(NSLOCTEXT("VelmaraUI", "BuildCompletedThanks", "Has llegado al final de esta demo de Velmara.\nGracias por acompañarla en su camino entre las sombras."));
	ThanksText->SetFont(FVelmaraUITheme::GetBodyFont(21, 0));
	ThanksText->SetColorAndOpacity(FSlateColor(FVelmaraUITheme::BoneMuted()));
	ThanksText->SetJustification(ETextJustify::Center);
	ThanksText->SetAutoWrapText(true);
	ThanksSize->SetContent(ThanksText);
	if (UVerticalBoxSlot* ThanksSlot = CenterVBox->AddChildToVerticalBox(ThanksSize))
	{
		ThanksSlot->SetHorizontalAlignment(HAlign_Center);
		ThanksSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 48.0f));
	}

	auto CreateMenuButton = [this, CenterVBox](const TCHAR* Name, const FText& Label, void (UVelmaraBuildCompletedWidget::*Handler)())
	{
		UVelmaraButtonBase* Button = WidgetTree->ConstructWidget<UVelmaraButtonBase>(UVelmaraButtonBase::StaticClass(), Name);
		Button->SetVariant(EVelmaraButtonVariant::MinimalList);
		Button->SetCenterAligned(true);
		Button->SetFontSize(22);
		Button->SetButtonMinSize(380.0f, 54.0f);
		Button->SetButtonText(Label);
		Button->OnClicked().AddUObject(this, Handler);
		if (UVerticalBoxSlot* ButtonSlot = CenterVBox->AddChildToVerticalBox(Button))
		{
			ButtonSlot->SetHorizontalAlignment(HAlign_Center);
			ButtonSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 12.0f));
		}
		return Button;
	};

	MainMenuButton = CreateMenuButton(TEXT("BuildCompletedMainMenuBtn"), NSLOCTEXT("VelmaraUI", "DeathMainMenu", "MENÚ PRINCIPAL"), &UVelmaraBuildCompletedWidget::HandleMainMenuClicked);
	QuitButton = CreateMenuButton(TEXT("BuildCompletedQuitBtn"), NSLOCTEXT("VelmaraUI", "BuildCompletedQuit", "SALIR DEL JUEGO"), &UVelmaraBuildCompletedWidget::HandleQuitClicked);

	FooterBar = WidgetTree->ConstructWidget<UVelmaraFooterBar>(UVelmaraFooterBar::StaticClass(), TEXT("BuildCompletedFooterBar"));
	FooterBar->SetShowMotto(true);
	FooterBar->SetActions({
		FVelmaraFooterAction(TEXT("Confirm"), NSLOCTEXT("VelmaraUI", "FooterSelect", "SELECCIONAR"))
	});
	if (UOverlaySlot* FootSlot = FadeRoot->AddChildToOverlay(FooterBar))
	{
		FootSlot->SetHorizontalAlignment(HAlign_Fill);
		FootSlot->SetVerticalAlignment(VAlign_Bottom);
		FootSlot->SetPadding(FMargin(64.0f, 0.0f, 64.0f, 36.0f));
	}
}

void UVelmaraBuildCompletedWidget::NativeConstruct()
{
	Super::NativeConstruct();
	FadeElapsed = 0.0f;
	if (FadeRoot)
	{
		FadeRoot->SetRenderOpacity(0.0f);
	}
	if (!IsActivated())
	{
		ActivateWidget();
	}
}

void UVelmaraBuildCompletedWidget::NativeOnActivated()
{
	Super::NativeOnActivated();

	if (APlayerController* PC = GetOwningPlayer())
	{
		PC->SetShowMouseCursor(true);
		FInputModeUIOnly UIOnly;
		if (MainMenuButton)
		{
			UIOnly.SetWidgetToFocus(MainMenuButton->TakeWidget());
		}
		UIOnly.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(UIOnly);
	}

	if (MainMenuButton)
	{
		MainMenuButton->SetKeyboardFocus();
	}
}

void UVelmaraBuildCompletedWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (FadeRoot && FadeElapsed < FadeDuration)
	{
		FadeElapsed = FMath::Min(FadeDuration, FadeElapsed + InDeltaTime);
		const float Alpha = FMath::InterpEaseOut(0.0f, 1.0f, FadeElapsed / FadeDuration, 2.0f);
		FadeRoot->SetRenderOpacity(Alpha);
	}
}

UWidget* UVelmaraBuildCompletedWidget::NativeGetDesiredFocusTarget() const
{
	return MainMenuButton;
}

void UVelmaraBuildCompletedWidget::HandleMainMenuClicked()
{
	UGameplayStatics::SetGamePaused(GetWorld(), false);

	if (UVelmaraGameInstance* GI = Cast<UVelmaraGameInstance>(GetGameInstance()))
	{
		GI->ShowLoadingScreen();
	}
	DeactivateWidget();
	RemoveFromParent();
	UGameplayStatics::OpenLevel(this, FName(TEXT("MainMenu")));
}

void UVelmaraBuildCompletedWidget::HandleQuitClicked()
{
	TWeakObjectPtr<UVelmaraBuildCompletedWidget> WeakThis(this);
	UVelmaraConfirmModalWidget::ShowConfirmModal(
		this,
		NSLOCTEXT("VelmaraUI", "QuitModalTitle", "¿SALIR DE VELMARA?"),
		NSLOCTEXT("VelmaraUI", "QuitModalBody", "¿Deseas cerrar el juego y regresar al escritorio?"),
		NSLOCTEXT("VelmaraUI", "QuitModalConfirm", "SALIR"),
		NSLOCTEXT("VelmaraUI", "ModalCancel", "CANCELAR"),
		[WeakThis]()
		{
			if (WeakThis.IsValid())
			{
				UKismetSystemLibrary::QuitGame(WeakThis.Get(), WeakThis->GetOwningPlayer(), EQuitPreference::Quit, false);
			}
		});
}
