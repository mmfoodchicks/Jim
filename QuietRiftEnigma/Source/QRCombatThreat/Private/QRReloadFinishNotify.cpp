#include "QRReloadFinishNotify.h"
#include "QRWeaponComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"

void UQRReloadFinishNotify::Notify(USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* /*Animation*/,
	const FAnimNotifyEventReference& /*EventReference*/)
{
	if (!MeshComp) return;
	AActor* Owner = MeshComp->GetOwner();
	if (!Owner || !Owner->HasAuthority()) return;

	UQRWeaponComponent* W = Owner->FindComponentByClass<UQRWeaponComponent>();
	if (!W) return;

	// F10-4: one completion path with the reload timer, so the notify
	// takes rounds from the inventory too. A hand-set count only applies
	// when the weapon spends nothing.
	if (NewAmmoCount >= 0 && W->IsAmmoFree() && W->WeaponState == EQRWeaponState::Reloading)
	{
		W->FinishReload(NewAmmoCount);
		return;
	}
	W->CompleteReload();
}
