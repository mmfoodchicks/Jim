#include "QRFieldUI.h"
#include "Misc/ConfigCacheIni.h"

namespace QRFieldUI
{
	static constexpr const TCHAR* ConfigSection = TEXT("/Script/QuietRiftEnigma.UserSettings");
	static TArray<TWeakObjectPtr<UScaleBox>> ActiveScales;

	float Scale()
	{
		float Value = 1.f;
		GConfig->GetFloat(ConfigSection,TEXT("InterfaceScale"),Value,GGameUserSettingsIni);
		return FMath::IsFinite(Value) ? FMath::Clamp(Value,.8f,1.35f) : 1.f;
	}

	void SetScale(float Value)
	{
		Value = FMath::Clamp(Value,.8f,1.35f);
		GConfig->SetFloat(ConfigSection,TEXT("InterfaceScale"),Value,GGameUserSettingsIni);
		for (const auto& Weak : ActiveScales)
			if (auto* Box = Weak.Get()) Box->SetUserSpecifiedScale(Value);
	}

	UScaleBox* Scaled(UWidgetTree* Tree, UWidget* Content)
	{
		auto* Zoom = Tree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass());
		Zoom->SetStretch(EStretch::UserSpecified);
		Zoom->SetUserSpecifiedScale(Scale());
		Zoom->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Zoom->AddChild(Content);
		ActiveScales.RemoveAll([](const TWeakObjectPtr<UScaleBox>& Weak){ return !Weak.IsValid(); });
		ActiveScales.Add(Zoom);
		return Zoom;
	}
}
