#include "QRSettingsWidget.h"
#include "QRFieldMenu.h"
#include "QRFieldPanels.h"
#include "InputCoreTypes.h"
#include "QRUISound.h"
#include "QRUIInput.h"
#include "QRInputDefaults.h"
#include "QRKeys.h"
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
#include "Prologue/QRPrologueTypes.h"

namespace QRSettingsDefaults
{
	constexpr float SensitivityMin = 0.1f, SensitivityMax = 4.0f, SensitivityDef = 1.0f;
	constexpr float FOVMin         = 60.0f, FOVMax         = 120.0f, FOVDef         = 90.0f;
	constexpr float VolumeMin      = 0.0f, VolumeMax      = 1.0f,  VolumeDef      = 1.0f;

	const TCHAR* kCfgSection = TEXT("/Script/QuietRiftEnigma.UserSettings");

	// The comfort check boxes, in screen order: config key, label, default.
	struct FComfortKey { const TCHAR* Key; const TCHAR* Label; bool bDefault; };
	const FComfortKey kComfort[] = {
		{ TEXT("Subtitles"),            TEXT("Subtitles"), true },
		{ TEXT("SpeakerNames"),         TEXT("Show who is speaking"), true },
		{ TEXT("ReduceCameraShake"),    TEXT("Reduce camera shake"), false },
		{ TEXT("ReduceFlashing"),       TEXT("Reduce flashing lights"), false },
		{ TEXT("ReduceGraphicContent"), TEXT("Reduce graphic content"), false },
		{ TEXT("HudMap"),               TEXT("Small map on the HUD (needs a map eyepiece)"), true },   // UQREyepieceComponent reads it
	};
	constexpr float SubtitleMin = 80.0f, SubtitleMax = 160.0f, SubtitleDef = 100.0f;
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
		MakeSliderRow(Column,TEXT("Mouse and stick sensitivity"),SensitivityMin,SensitivityMax,OpeningSensitivity,SensitivitySlider,SensitivityValue);
		auto* LeftRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		LeftHandedCheck = WidgetTree->ConstructWidget<UCheckBox>(UCheckBox::StaticClass());
		LeftHandedCheck->SetIsChecked(bOpeningLeft);
		LeftRow->AddChildToHorizontalBox(LeftHandedCheck);
		auto* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(Label,14,QRFieldUI::Paper);
		Label->SetText(FText::FromString(TEXT("Left-handed view")));
		LeftRow->AddChildToHorizontalBox(Label)->SetPadding(FMargin(10,0));
		Column->AddChildToVerticalBox(LeftRow)->SetPadding(FMargin(0,4,0,18));

		MakeKeyRows(Column);

		QRFieldUI::Line(WidgetTree,Column,TEXT("DISPLAY"),11,QRFieldUI::Ice,125,3);
		MakeSliderRow(Column,TEXT("Field of view"),FOVMin,FOVMax,OpeningFOV,FOVSlider,FOVValue);
		MakeSliderRow(Column,TEXT("Interface size"),80,135,OpeningScale,InterfaceSlider,InterfaceValue);
		QRFieldUI::Line(WidgetTree,Column,TEXT("AUDIO"),11,QRFieldUI::Ice,125,3);
		MakeSliderRow(Column,TEXT("Master volume"),VolumeMin,VolumeMax,OpeningVolume,VolumeSlider,VolumeValue);

		QRFieldUI::Line(WidgetTree,Column,TEXT("SUBTITLES AND COMFORT"),11,QRFieldUI::Ice,125,3);
		static_assert(UE_ARRAY_COUNT(kComfort) == ComfortCount, "one check box per comfort key");
		ComfortChecks.SetNum(ComfortCount);
		for (int32 I = 0; I < ComfortCount; ++I)
		{
			bOpeningComfort[I] = FQRPrologueSettings::GetBool(kComfort[I].Key, kComfort[I].bDefault);
			ComfortChecks[I] = MakeCheckRow(Column, kComfort[I].Label, bOpeningComfort[I]);
			ComfortChecks[I]->OnCheckStateChanged.AddDynamic(this,&UQRSettingsWidget::HandleComfortChanged);
		}
		OpeningSubtitlePercent = FMath::Clamp(FQRPrologueSettings::GetFloat(TEXT("SubtitleScale"), 1.f) * 100.f, SubtitleMin, SubtitleMax);
		MakeSliderRow(Column,TEXT("Subtitle size"),SubtitleMin,SubtitleMax,OpeningSubtitlePercent,SubtitleSlider,SubtitleValue);
		SubtitleValue->SetText(FText::FromString(FString::Printf(TEXT("%.0f%%"),OpeningSubtitlePercent)));
		SubtitleSlider->OnValueChanged.AddDynamic(this,&UQRSettingsWidget::HandleSubtitleScale);
		OpeningVoice = PlayerVoice = FMath::Clamp(FQRPrologueSettings::GetInt(TEXT("PlayerVoice"), 0), 0, 2);
		VoiceButton = QRFieldUI::MenuAction(WidgetTree,Column,FString(),&VoiceLabel);
		VoiceButton->OnClicked.AddDynamic(this,&UQRSettingsWidget::HandlePlayerVoice);
		RefreshVoiceLabel();

		// ── ASSISTANT (VERA) ─────────────────────────────────────────
		// The assistant's settings panel goes here: build it and add it with
		// Column->AddChildToVerticalBox(Panel). It scrolls with the rest, and
		// Defaults / Undo call into it from HandleDefaults / HandleUndo below.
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
	bool Defaults[ComfortCount];
	for (int32 I = 0; I < ComfortCount; ++I) Defaults[I] = kComfort[I].bDefault;
	ApplyComfort(Defaults, SubtitleDef, 0);
	HandleKeyDefaults();
}

void UQRSettingsWidget::HandleUndo()
{
	ApplyValues(OpeningSensitivity,OpeningFOV,OpeningVolume,OpeningScale,bOpeningLeft);
	ApplyComfort(bOpeningComfort, OpeningSubtitlePercent, OpeningVoice);
	for (int32 I = 0; I < OpeningKeys.Num(); ++I)
	{
		const EQRKey What = static_cast<EQRKey>(I);
		if (QRKeys::Of(What) != OpeningKeys[I]) QRKeys::Give(What, OpeningKeys[I]);
	}
	ApplyKeys(FString());
}

void UQRSettingsWidget::ApplyComfort(const bool* Checks, float SubtitlePercent, int32 Voice)
{
	for (int32 I = 0; I < ComfortCount; ++I)
	{
		if (ComfortChecks.IsValidIndex(I) && ComfortChecks[I]) ComfortChecks[I]->SetIsChecked(Checks[I]);
	}
	HandleComfortChanged(false);
	if (SubtitleSlider) SubtitleSlider->SetValue(SubtitlePercent);
	HandleSubtitleScale(SubtitlePercent);
	PlayerVoice = FMath::Clamp(Voice, 0, 2);
	GConfig->SetInt(QRSettingsDefaults::kCfgSection, TEXT("PlayerVoice"), PlayerVoice, GGameUserSettingsIni);
	RefreshVoiceLabel();
}

void UQRSettingsWidget::HandleComfortChanged(bool /*bNew*/)
{
	// Which box changed is not known here, so all five are written from the boxes.
	using namespace QRSettingsDefaults;
	for (int32 I = 0; I < ComfortCount; ++I)
	{
		if (ComfortChecks.IsValidIndex(I) && ComfortChecks[I]) GConfig->SetBool(kCfgSection, kComfort[I].Key, ComfortChecks[I]->IsChecked(), GGameUserSettingsIni);
	}
}

void UQRSettingsWidget::HandleSubtitleScale(float Percent)
{
	const int32 Snapped = FMath::RoundToInt(Percent / 5.f) * 5;
	if (SubtitleValue) SubtitleValue->SetText(FText::FromString(FString::Printf(TEXT("%d%%"),Snapped)));
	GConfig->SetFloat(QRSettingsDefaults::kCfgSection, TEXT("SubtitleScale"), Snapped * .01f, GGameUserSettingsIni);
}

void UQRSettingsWidget::HandlePlayerVoice()
{
	QRUISound::PlayClick(this);
	PlayerVoice = (PlayerVoice + 1) % 3;
	GConfig->SetInt(QRSettingsDefaults::kCfgSection, TEXT("PlayerVoice"), PlayerVoice, GGameUserSettingsIni);
	RefreshVoiceLabel();
}

void UQRSettingsWidget::RefreshVoiceLabel()
{
	if (!VoiceLabel) return;
	static const TCHAR* const Names[] = { TEXT("Player voice: A"), TEXT("Player voice: B"), TEXT("Player voice: silent (captions only)") };
	VoiceLabel->SetText(FText::FromString(Names[FMath::Clamp(PlayerVoice, 0, 2)]));
}

UCheckBox* UQRSettingsWidget::MakeCheckRow(UVerticalBox* Parent, const FString& Label, bool bChecked)
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UCheckBox* Check = WidgetTree->ConstructWidget<UCheckBox>(UCheckBox::StaticClass());
	Check->SetIsChecked(bChecked);
	Row->AddChildToHorizontalBox(Check);
	UTextBlock* Caption = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	QRFieldUI::Type(Caption,14,QRFieldUI::Paper);
	Caption->SetText(FText::FromString(Label));
	Row->AddChildToHorizontalBox(Caption)->SetPadding(FMargin(10,0));
	Parent->AddChildToVerticalBox(Row)->SetPadding(FMargin(0,4));
	return Check;
}

FReply UQRSettingsWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key)
{
	if (Asking!=INDEX_NONE)
	{
		if (!Key.IsRepeat()) TakeKey(Key.GetKey());
		return FReply::Handled();
	}
	if (Key.GetKey()!=EKeys::Escape) return Super::NativeOnPreviewKeyDown(Geometry,Key);
	if (!Key.IsRepeat()) HandleClose();
	return FReply::Handled();
}

FReply UQRSettingsWidget::NativeOnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (Asking==INDEX_NONE) return Super::NativeOnPreviewMouseButtonDown(Geometry,Event);
	TakeKey(Event.GetEffectingButton());
	return FReply::Handled();
}

// ── Keys ─────────────────────────────────────────────────────────

UQRKeyButton::UQRKeyButton()
{
	OnClicked.AddDynamic(this,&UQRKeyButton::HandleClicked);
}

void UQRKeyButton::HandleClicked()
{
	if (UQRSettingsWidget* Screen=Page.Get()) Screen->AskKey(Row);
}

void UQRSettingsWidget::MakeKeyRows(UVerticalBox* Column)
{
	QRFieldUI::Line(WidgetTree,Column,TEXT("KEYS"),11,QRFieldUI::Ice,125,3);
	KeyLine = QRFieldMenu::Wrap(WidgetTree,Column,TEXT("Click a key to change it."),13,QRFieldUI::Soft,6);
	KeyNames.Reset();
	OpeningKeys.Reset();
	for (int32 I = 0; I < QRKeyRules::Rows; ++I)
	{
		const EQRKey What = static_cast<EQRKey>(I);
		OpeningKeys.Add(QRKeys::Of(What));
		KeyNames.Add(nullptr);
		if (What == EQRKey::Pause) continue;   // the way out stays where it is
		auto* Button = WidgetTree->ConstructWidget<UQRKeyButton>(UQRKeyButton::StaticClass());
		Button->Row = I;
		Button->Page = this;
		QRFieldUI::Style(Button,QRFieldUI::Well,14,5);
		auto* Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		CastChecked<UButtonSlot>(Button->AddChild(Line))->SetHorizontalAlignment(HAlign_Fill);
		auto* Name = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(Name,14,QRFieldUI::Paper);
		Name->SetText(FText::FromString(ANSI_TO_TCHAR(QRKeyRules::Table[I].Label)));
		Line->AddChildToHorizontalBox(Name)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		auto* KeyName = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(KeyName,14,QRFieldUI::Dawn);
		Line->AddChildToHorizontalBox(KeyName);
		KeyNames[I] = KeyName;
		Column->AddChildToVerticalBox(Button)->SetPadding(FMargin(0,1));
	}
	QRFieldUI::MenuAction(WidgetTree,Column,TEXT("All keys back to normal"))->OnClicked.AddDynamic(this,&UQRSettingsWidget::HandleKeyDefaults);

	FString Pad = TEXT("Controller:   Left stick  Walk     Right stick  Look");
	for (const QRKeyRules::FRow& R : QRKeyRules::Table)
	{
		if (!*R.Pad) continue;
		Pad += FString::Printf(TEXT("     %s%s  %s"),*QRKeys::NameOfKey(FKey(FName(ANSI_TO_TCHAR(R.Pad)))),
			R.bHold ? TEXT(" (hold)") : TEXT(""),ANSI_TO_TCHAR(R.Label));
	}
	auto* Buttons = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	QRFieldUI::Type(Buttons,12,QRFieldUI::Soft);
	Buttons->SetAutoWrapText(true);
	Buttons->SetText(FText::FromString(Pad+TEXT("     On a screen: left stick moves the pointer, A clicks, X is the right button, B goes back, Y turns an item, right stick scrolls.")));
	Column->AddChildToVerticalBox(Buttons)->SetPadding(FMargin(0,6,0,18));
	ApplyKeys(FString());
}

static TWeakObjectPtr<UQRSettingsWidget> KeyAskedBy;

bool UQRSettingsWidget::IsAskingForKey()
{
	const UQRSettingsWidget* Page = KeyAskedBy.Get();
	return Page && Page->Asking!=INDEX_NONE && Page->IsInViewport();
}

void UQRSettingsWidget::AskKey(int32 Row)
{
	if (!KeyNames.IsValidIndex(Row) || !KeyNames[Row]) return;
	if (Asking!=INDEX_NONE) ApplyKeys(FString());
	Asking = Row;
	KeyAskedBy = this;
	KeyNames[Row]->SetText(FText::FromString(TEXT("press a key")));
	if (KeyLine) KeyLine->SetText(FText::FromString(FString::Printf(TEXT("%s: press a key or a mouse button. Esc leaves it."),
		ANSI_TO_TCHAR(QRKeyRules::Table[Row].Label))));
}

void UQRSettingsWidget::TakeKey(const FKey& Key)
{
	const int32 Row = Asking;
	Asking = INDEX_NONE;
	if (Key==EKeys::Escape || Row==INDEX_NONE) { ApplyKeys(FString()); return; }
	const FString Label = ANSI_TO_TCHAR(QRKeyRules::Table[Row].Label);
	if (!QRKeys::MayUse(Key))
	{
		QRUISound::PlayDeny(this);
		ApplyKeys(TEXT("That key cannot be used."));
		return;
	}
	const EQRKey Had = QRKeys::Give(static_cast<EQRKey>(Row),Key);
	QRUISound::PlayConfirm(this);
	ApplyKeys(Had==EQRKey::Count ? FString::Printf(TEXT("%s is now on %s."),*Label,*QRKeys::NameOfKey(Key))
		: FString::Printf(TEXT("%s is now on %s. %s has moved to %s."),*Label,*QRKeys::NameOfKey(Key),
			ANSI_TO_TCHAR(QRKeyRules::Of(Had).Label),*QRKeys::NameOfKey(QRKeys::Of(Had))));
}

void UQRSettingsWidget::ApplyKeys(const FString& Line)
{
	Asking = INDEX_NONE;
	for (int32 I = 0; I < KeyNames.Num(); ++I)
	{
		if (!KeyNames[I]) continue;
		const EQRKey What = static_cast<EQRKey>(I);
		const FKey Also = QRKeys::AlsoOf(What);
		KeyNames[I]->SetText(FText::FromString(QRKeys::NameOfKey(QRKeys::Of(What))
			+ (Also.IsValid() ? TEXT(" or ")+QRKeys::NameOfKey(Also) : FString())));
	}
	if (KeyLine) KeyLine->SetText(FText::FromString(Line.IsEmpty() ? FString(TEXT("Click a key to change it.")) : Line));
	const APlayerController* PC = GetOwningPlayer();
	UQRInputDefaults::Apply(PC ? Cast<AQRCharacter>(PC->GetPawn()) : nullptr);
}

void UQRSettingsWidget::HandleKeyDefaults()
{
	QRKeys::Reset();
	ApplyKeys(FString());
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
