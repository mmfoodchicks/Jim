#include "QRFieldEffects.h"
#include "QRInventoryComponent.h"
#include "QRItemInstance.h"
#include "QRItemDefinition.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace QRFieldLocal
{
	static QRField::FPoint Of(const FVector& V) { return {V.X, V.Y, V.Z}; }
}

UQRFieldEffects* UQRFieldEffects::Get(const UObject* Context)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(Context, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UQRFieldEffects>() : nullptr;
}

double UQRFieldEffects::Now() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetTimeSeconds() : 0.0;
}

bool UQRFieldEffects::Hides(const FVector& From, const FVector& To) const
{
	if (Clouds.IsEmpty() || FVector::DistSquared(From, To) <= FMath::Square(double(QRField::SmokeTouchCm))) return false;
	const double Time = Now();
	double Through = 0.0;
	for (const FCloud& Cloud : Clouds)
	{
		const AActor* Actor = Cloud.Actor.Get();
		const float Age = float(Time - Cloud.Start);
		if (!Actor || !QRField::SmokeThick(Age, Cloud.Life)) continue;
		Through += QRField::Inside(QRFieldLocal::Of(From), QRFieldLocal::Of(To),
			QRFieldLocal::Of(Actor->GetActorLocation()), QRField::SmokeRadius(Age));
	}
	return Through >= QRField::SmokeHidesCm;
}

bool UQRFieldEffects::SmokeBetween(const UObject* Context, const FVector& From, const FVector& To)
{
	const UQRFieldEffects* Field = Get(Context);
	return Field && Field->Hides(From, To);
}

bool UQRFieldEffects::LostInSmoke(const AActor* Seeker, const AActor* Target)
{
	UQRFieldEffects* Field = Get(Seeker);
	if (!Field || !Seeker || !Target) return false;
	if (!Field->Hides(Seeker->GetActorLocation(), Target->GetActorLocation()))
	{
		if (!Field->Searches.IsEmpty()) Field->Searches.Remove(Seeker);
		return false;
	}
	const double Time = Field->Now();
	FSearch& Search = Field->Searches.FindOrAdd(Seeker);
	if (Search.Target.Get() != Target || Time - Search.Asked > 1.0)
	{
		Search.Target = Target;
		Search.Since = Time;
	}
	Search.Asked = Time;
	if (Time - Search.Since < QRField::SmokeLose) return false;
	// Whoever finds them again by ear gets another two seconds.
	Field->Searches.Remove(Seeker);
	return true;
}

float UQRFieldEffects::ShownShare(const AActor* Who)
{
	const UQRInventoryComponent* Pack = Who ? Who->FindComponentByClass<UQRInventoryComponent>() : nullptr;
	const UQRItemInstance* Worn = Pack ? Pack->GetEquippedArmour(EQRArmourSlot::Chest) : nullptr;
	const bool bCloak = Worn && Worn->Definition && !Worn->IsBroken() && Worn->Definition->ItemId == TEXT("EQP_WISP_CLOAK");
	return bCloak ? QRField::CloakShows : 1.0f;
}

bool UQRFieldEffects::IsDark(const UObject* Context, const FVector& At)
{
	const UQRFieldEffects* Field = Get(Context);
	return Field && !Field->Surges.empty() && Field->Now() < QRField::DarkUntil(Field->Surges, QRFieldLocal::Of(At));
}

void UQRFieldEffects::AddSmoke(AActor* Cloud, float Life)
{
	const UWorld* World = GetWorld();
	if (!Cloud || !World || World->GetNetMode() == NM_Client) return;
	Clouds.RemoveAll([](const FCloud& Old) { return !Old.Actor.IsValid(); });
	while (Clouds.Num() >= QRField::MostClouds)
	{
		AActor* Oldest = Clouds[0].Actor.Get();
		Clouds.RemoveAt(0);
		if (Oldest) Oldest->Destroy();
	}
	FCloud Entry;
	Entry.Actor = Cloud;
	Entry.Start = Now();
	Entry.Life = FMath::Clamp(Life, 0.1f, 1.0f);
	Clouds.Add(Entry);
	// Searches of people who are gone.
	for (auto It = Searches.CreateIterator(); It; ++It)
		if (!It.Key().IsValid()) It.RemoveCurrent();
}

void UQRFieldEffects::AddSurge(const FVector& At)
{
	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client) return;
	const double Time = Now();
	std::erase_if(Surges, [Time](const QRField::FSurge& Old) { return QRField::Spent(Old, Time); });
	Surges.push_back({QRFieldLocal::Of(At), Time});
}
