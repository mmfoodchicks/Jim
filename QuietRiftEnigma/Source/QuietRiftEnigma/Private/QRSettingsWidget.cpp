#include "QRSettingsWidget.h"
#include "QRFieldMenu.h"
#include "QRFieldPanels.h"
#include "InputCoreTypes.h"
#include "QRUISound.h"
#include "QRUIInput.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Components/CheckBox.h"
#include "Sound/SoundClass.h"
#include "AudioDevice.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ConfigCacheIni.h"
#include "QRCharacter.h"
#include "QRFPViewComponent.h"
#include "QRPauseMenuWidget.h"

namespace QRSettingsDefaults
{
	constexpr float SensitivityMin = 0.1f, SensitivityMax = 4.0f, SensitivityDef = 1.0f;
	constexpr float FOVMin         = 60.0f, FOVMax         = 120.0f, FOVDef         = 90.0f;
	constexpr float VolumeMin      = 0.0f, VolumeMax      = 1.0f,  VolumeDef      = 1.0f;

	const TCHAR* kCfgSection = TEXT("/Script/QuietRiftEnigma.UserSettings");
}

UQRSettingsWidget::UQRSettingsWidget(const FObjectInitializer& OI)
	: Super(OI)
{
	SetIsFocusable(true);
}

TSharedRef<SWidget> UQRSettingsWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		using namespace QRSettingsDefaults;

		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;

		QRFieldUI::Shade(WidgetTree,Canvas);
		auto* Panel = QRFieldUI::Sheet(WidgetTree,Canvas,640,624,HAlign_Center,26);
		auto* Body = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Panel->SetContent(Body);
		QRFieldUI::Line(WidgetTree,Body,TEXT("SETTINGS"),23,QRFieldUI::Paper,110,4);
		QRFieldUI::Line(WidgetTree,Body,TEXT("Changes apply live. Undo restores your starting settings."),12,QRFieldUI::Soft,0,14);
		Body->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Action,2));
		auto* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		Body->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		auto* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Scroll->AddChild(Column);

		auto Read = [](const TCHAR* Key, float Low, float High, float DefaultValue)
		{
			float Value = DefaultValue;
			GConfig->GetFloat(QRSettingsDefaults::kCfgSection,Key,Value,GGameUserSettingsIni);
			return QRFieldPanels::Setting(Value,Low,High,DefaultValue);
		};
		OpeningSensitivity = Read(TEXT("MouseSensitivity"),SensitivityMin,SensitivityMax,SensitivityDef);
		OpeningFOV = Read(TEXT("FieldOfView"),FOVMin,FOVMax,FOVDef);
		OpeningVolume = Read(TEXT("MasterVolume"),VolumeMin,VolumeMax,VolumeDef);
		OpeningScale = QRFieldUI::Scale()*100.f;
		GConfig->GetBool(kCfgSection,TEXT("LeftHanded"),bOpeningLeft,GGameUserSettingsIni);

		QRFieldUI::Line(WidgetTree,Column,TEXT("CONTROLS"),11,QRFieldUI::Ice,125,3);
		MakeSliderRow(Column,TEXT("Mouse sensitivity"),SensitivityMin,SensitivityMax,OpeningSensitivity,SensitivitySlider,SensitivityValue);
		auto* LeftRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		LeftHandedCheck = WidgetTree->ConstructWidget<UCheckBox>(UCheckBox::StaticClass());
		LeftHandedCheck->SetIsChecked(bOpeningLeft);
		LeftRow->AddChildToHorizontalBox(LeftHandedCheck);
		auto* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(Label,14,QRFieldUI::Paper);
		Label->SetText(FText::FromString(TEXT("Left-handed view")));
		LeftRow->AddChildToHorizontalBox(Label)->SetPadding(FMargin(10,0));
		Column->AddChildToVerticalBox(LeftRow)->SetPadding(FMargin(0,4,0,18));

		QRFieldUI::Line(WidgetTree,Column,TEXT("DISPLAY"),11,QRFieldUI::Ice,125,3);
		MakeSliderRow(Column,TEXT("Field of view"),FOVMin,FOVMax,OpeningFOV,FOVSlider,FOVValue);
		MakeSliderRow(Column,TEXT("Interface size"),80,135,OpeningScale,InterfaceSlider,InterfaceValue);
		QRFieldUI::Line(WidgetTree,Column,TEXT("AUDIO"),11,QRFieldUI::Ice,125,3);
		MakeSliderRow(Column,TEXT("Master volume"),VolumeMin,VolumeMax,OpeningVolume,VolumeSlider,VolumeValue);
		SensitivityValue->SetText(FText::FromString(FString::Printf(TEXT("%.2f×"),OpeningSensitivity)));
		FOVValue->SetText(FText::FromString(FString::Printf(TEXT("%.0f°"),OpeningFOV)));
		InterfaceValue->SetText(FText::FromString(FString::Printf(TEXT("%.0f%%"),OpeningScale)));
		VolumeValue->SetText(FText::FromString(FString::Printf(TEXT("%.0f%%"),OpeningVolume*100.f)));

		SensitivitySlider->OnValueChanged.AddDynamic(this,&UQRSettingsWidget::HandleSensitivity);
		FOVSlider->OnValueChanged.AddDynamic(this,&UQRSettingsWidget::HandleFOV);
		VolumeSlider->OnValueChanged.AddDynamic(this,&UQRSettingsWidget::HandleVolume);
		InterfaceSlider->OnValueChanged.AddDynamic(this,&UQRSettingsWidget::HandleInterfaceScale);
		LeftHandedCheck->OnCheckStateChanged.AddDynamic(this,&UQRSettingsWidget::HandleLeftHanded);
		auto* Actions = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Body->AddChildToVerticalBox(Actions)->SetPadding(FMargin(0,14,0,0));
		QRFieldMenu::Control(WidgetTree,Actions,TEXT("Defaults"),QRFieldUI::Well)->OnClicked.AddDynamic(this,&UQRSettingsWidget::HandleDefaults);
		QRFieldMenu::Control(WidgetTree,Actions,TEXT("Undo changes"),QRFieldUI::Well)->OnClicked.AddDynamic(this,&UQRSettingsWidget::HandleUndo);
		CloseButton = QRFieldMenu::Control(WidgetTree,Actions,TEXT("Done   /   Esc"),QRFieldUI::Action);
		CloseButton->OnClicked.AddDynamic(this,&UQRSettingsWidget::HandleClose);
	}
	return Super::RebuildWidget();
}

void UQRSettingsWidget::ApplyValues(float Sens, float Angle, float Volume, float Percent, bool bLeft)
{
	SensitivitySlider->SetValue(Sens);
	FOVSlider->SetValue(Angle);
	VolumeSlider->SetValue(Volume);
	InterfaceSlider->SetValue(Percent);
	LeftHandedCheck->SetIsChecked(bLeft);
	HandleSensitivity(Sens);
	HandleFOV(Angle);
	HandleVolume(Volume);
	HandleInterfaceScale(Percent);
	HandleLeftHanded(bLeft);
}

void UQRSettingsWidget::HandleDefaults()
{
	using namespace QRSettingsDefaults;
	ApplyValues(SensitivityDef,FOVDef,VolumeDef,100.f,false);
}

void UQRSettingsWidget::HandleUndo()
{
	ApplyValues(OpeningSensitivity,OpeningFOV,OpeningVolume,OpeningScale,bOpeningLeft);
}

FReply UQRSettingsWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key)
{
	if (Key.GetKey()!=EKeys::Escape) return Super::NativeOnPreviewKeyDown(Geometry,Key);
	if (!Key.IsRepeat()) HandleClose();
	return FReply::Handled();
}

void UQRSettingsWidget::NativeDestruct()
{
	// Covers close via pause input and travel as well as Done.
	if (GConfig) GConfig->Flush(false,GGameUserSettingsIni);
	Super::NativeDestruct();
}

void UQRSettingsWidget::MakeSliderRow(UVerticalBox* Parent, const FString& Label,
	float Min, float Max, float Current, TObjectPtr<USlider>& OutSlider, TObjectPtr<UTextBlock>& OutValue)
{
	if (!Parent || !WidgetTree) return;

	UVerticalBox* Row = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());

	// Label + numeric readout horizontally.
	UHorizontalBox* HeaderRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

	UTextBlock* Lab = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Lab->SetText(FText::FromString(Label));
	QRFieldUI::Type(Lab,14,QRFieldUI::Paper);
	UHorizontalBoxSlot* LabSlot = HeaderRow->AddChildToHorizontalBox(Lab);
	if (LabSlot) LabSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	OutValue = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	QRFieldUI::Type(OutValue,15,QRFieldUI::Dawn);
	HeaderRow->AddChildToHorizontalBox(OutValue);

	UVerticalBoxSlot* HeaderSlot = Row->AddChildToVerticalBox(HeaderRow);
	if (HeaderSlot) HeaderSlot->SetPadding(FMargin(0, 0, 0, 4));

	// Slider below.
	OutSlider = WidgetTree->ConstructWidget<USlider>(USlider::StaticClass());
	OutSlider->SetMinValue(Min);
	OutSlider->SetMaxValue(Max);
	OutSlider->SetValue(Current);
	OutSlider->SetSliderBarColor(QRFieldUI::Action);
	OutSlider->SetSliderHandleColor(QRFieldUI::Ice);
	Row->AddChildToVerticalBox(OutSlider);

	UVerticalBoxSlot* RowSlot = Parent->AddChildToVerticalBox(Row);
	if (RowSlot) RowSlot->SetPadding(FMargin(0, 8));
}

void UQRSettingsWidget::HandleInterfaceScale(float Percent)
{
	const int32 N = FMath::RoundToInt(Percent);
	if (InterfaceValue) InterfaceValue->SetText(FText::FromString(FString::Printf(TEXT("%d%%"),N)));
	QRFieldUI::SetScale(N*.01f);
}

void UQRSettingsWidget::HandleSensitivity(float NewValue)
{
	using namespace QRSettingsDefaults;
	if (SensitivityValue) SensitivityValue->SetText(FText::FromString(FString::Printf(TEXT("%.2f×"),NewValue)));
	GConfig->SetFloat(kCfgSection, TEXT("MouseSensitivity"), NewValue, GGameUserSettingsIni);

	// Push live to the local pawn — before this the slider only wrote a
	// config value nothing ever read, so sensitivity was a no-op.
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (AQRCharacter* Char = Cast<AQRCharacter>(PC->GetPawn()))
		{
			Char->SetMouseSensitivity(NewValue);
		}
	}
}

void UQRSettingsWidget::HandleFOV(float NewValue)
{
	using namespace QRSettingsDefaults;
	const int32 Snapped = FMath::RoundToInt(NewValue);
	if (FOVValue) FOVValue->SetText(FText::FromString(FString::Printf(TEXT("%d°"),Snapped)));
	GConfig->SetFloat(kCfgSection, TEXT("FieldOfView"), static_cast<float>(Snapped), GGameUserSettingsIni);

	// Drive the view component's BaseFOV (its interp target) instead of
	// PlayerCameraManager::SetFOV — the manager override PINS the FOV and
	// silently killed ADS / scope / sprint zoom for the rest of the session.
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (APawn* P = PC->GetPawn())
		{
			if (UQRFPViewComponent* View = P->FindComponentByClass<UQRFPViewComponent>())
			{
				View->BaseFOV = static_cast<float>(Snapped);
			}
		}
	}
}

void UQRSettingsWidget::HandleVolume(float NewValue)
{
	using namespace QRSettingsDefaults;
	if (VolumeValue) VolumeValue->SetText(FText::FromString(FString::Printf(TEXT("%.0f%%"),NewValue*100.f)));
	GConfig->SetFloat(kCfgSection, TEXT("MasterVolume"), NewValue, GGameUserSettingsIni);

	// Push live to the audio device so the slider is audible immediately.
	if (GEngine)
	{
		if (FAudioDevice* AD = GEngine->GetMainAudioDeviceRaw())
		{
			AD->SetTransientPrimaryVolume(NewValue);
		}
	}
}

void UQRSettingsWidget::HandleLeftHanded(bool bNew)
{
	using namespace QRSettingsDefaults;
	GConfig->SetBool(kCfgSection, TEXT("LeftHanded"), bNew, GGameUserSettingsIni);

	// Push live to the local pawn so the held weapon flips immediately.
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (AQRCharacter* Char = Cast<AQRCharacter>(PC->GetPawn()))
		{
			Char->SetLeftHanded(bNew);
		}
	}
}

void UQRSettingsWidget::HandleClose()
{
	QRUISound::PlayClick(this);

	// Remove first, then let the shared helper pick the mode: the pause
	// menu (if still up) gets focus back, gameplay gets GameOnly, and the
	// main menu (no QR pawn) stays in UI-only input so its buttons work.
	APlayerController* PC = GetOwningPlayer();
	RemoveFromParent();
	QRUIInput::ReturnToGame(PC);
}

FReply UQRSettingsWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	// Do not forward clicks on empty panel space to gameplay.
	if (Event.GetEffectingButton()==EKeys::LeftMouseButton) return FReply::Handled();
	return Super::NativeOnMouseButtonDown(Geometry,Event);
}
