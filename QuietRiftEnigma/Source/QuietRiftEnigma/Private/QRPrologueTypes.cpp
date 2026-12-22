#include "Prologue/QRPrologueTypes.h"
#include "Misc/ConfigCacheIni.h"

namespace QRPrologueConfig
{
	static const TCHAR* Section = TEXT("/Script/QuietRiftEnigma.UserSettings");
}

bool FQRPrologueSettings::GetBool(const TCHAR* Key, bool bDefault)
{
	bool bValue = bDefault;
	if (GConfig) GConfig->GetBool(QRPrologueConfig::Section, Key, bValue, GGameUserSettingsIni);
	return bValue;
}

float FQRPrologueSettings::GetFloat(const TCHAR* Key, float Default)
{
	float Value = Default;
	if (GConfig) GConfig->GetFloat(QRPrologueConfig::Section, Key, Value, GGameUserSettingsIni);
	return FMath::IsFinite(Value) ? Value : Default;
}

int32 FQRPrologueSettings::GetInt(const TCHAR* Key, int32 Default)
{
	int32 Value = Default;
	if (GConfig) GConfig->GetInt(QRPrologueConfig::Section, Key, Value, GGameUserSettingsIni);
	return Value;
}

void FQRPrologueSettings::SetBool(const TCHAR* Key, bool b)
{
	if (!GConfig) return;
	GConfig->SetBool(QRPrologueConfig::Section, Key, b, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void FQRPrologueSettings::SetFloat(const TCHAR* Key, float F)
{
	if (!GConfig) return;
	GConfig->SetFloat(QRPrologueConfig::Section, Key, F, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void FQRPrologueSettings::SetInt(const TCHAR* Key, int32 I)
{
	if (!GConfig) return;
	GConfig->SetInt(QRPrologueConfig::Section, Key, I, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}
