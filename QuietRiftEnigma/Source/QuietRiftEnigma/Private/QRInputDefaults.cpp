#include "QRInputDefaults.h"
#include "QRCharacter.h"
#include "QRKeys.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "GameFramework/PlayerController.h"

UInputAction* UQRInputDefaults::MakeAction(UObject* Outer, FName Name, EInputActionValueType ValueType)
{
	UInputAction* A = NewObject<UInputAction>(Outer, Name);
	A->ValueType = ValueType;
	return A;
}

void UQRInputDefaults::Apply(AQRCharacter* Character)
{
	if (!Character) return;
	APlayerController* PC = Cast<APlayerController>(Character->GetController());
	if (!PC || !PC->IsLocalController()) return;

	// ── Fill any unset IA slots with runtime defaults ──
	if (!Character->MoveAction)     Character->MoveAction     = MakeAction(Character, "IA_Move_RT",     EInputActionValueType::Axis2D);
	if (!Character->LookAction)     Character->LookAction     = MakeAction(Character, "IA_Look_RT",     EInputActionValueType::Axis2D);
	if (!Character->JumpAction)     Character->JumpAction     = MakeAction(Character, "IA_Jump_RT",     EInputActionValueType::Boolean);
	if (!Character->CrouchAction)   Character->CrouchAction   = MakeAction(Character, "IA_Crouch_RT",   EInputActionValueType::Boolean);
	if (!Character->InteractAction) Character->InteractAction = MakeAction(Character, "IA_Interact_RT", EInputActionValueType::Boolean);
	if (!Character->FireAction)     Character->FireAction     = MakeAction(Character, "IA_Fire_RT",     EInputActionValueType::Boolean);
	if (!Character->ReloadAction)   Character->ReloadAction   = MakeAction(Character, "IA_Reload_RT",   EInputActionValueType::Boolean);
	if (!Character->SprintAction)   Character->SprintAction   = MakeAction(Character, "IA_Sprint_RT",   EInputActionValueType::Boolean);
	if (!Character->LeanLeftAction) Character->LeanLeftAction = MakeAction(Character, "IA_LeanL_RT",   EInputActionValueType::Boolean);
	if (!Character->LeanRightAction)Character->LeanRightAction= MakeAction(Character, "IA_LeanR_RT",   EInputActionValueType::Boolean);
	if (!Character->DropAction)     Character->DropAction     = MakeAction(Character, "IA_Drop_RT",     EInputActionValueType::Boolean);
	if (!Character->CreativeBrowserAction) Character->CreativeBrowserAction = MakeAction(Character, "IA_Browser_RT", EInputActionValueType::Boolean);
	if (!Character->HotbarNextAction) Character->HotbarNextAction = MakeAction(Character, "IA_HotbarNext_RT", EInputActionValueType::Boolean);
	if (!Character->HotbarPrevAction) Character->HotbarPrevAction = MakeAction(Character, "IA_HotbarPrev_RT", EInputActionValueType::Boolean);
	if (!Character->UseHeldAction)    Character->UseHeldAction    = MakeAction(Character, "IA_UseHeld_RT",    EInputActionValueType::Boolean);
	if (!Character->PauseAction)      Character->PauseAction      = MakeAction(Character, "IA_Pause_RT",      EInputActionValueType::Boolean);
	// Esc must keep firing while the game is paused or the pause menu can
	// never be closed with the same key that opened it.
	if (Character->PauseAction)       Character->PauseAction->bTriggerWhenPaused = true;
	if (!Character->InventoryAction)  Character->InventoryAction  = MakeAction(Character, "IA_Inventory_RT",  EInputActionValueType::Boolean);
	if (!Character->CodexAction)      Character->CodexAction      = MakeAction(Character, "IA_Codex_RT",      EInputActionValueType::Boolean);
	if (!Character->MapAction)        Character->MapAction        = MakeAction(Character, "IA_Map_RT",        EInputActionValueType::Boolean);
	if (!Character->FieldStudyAction) Character->FieldStudyAction = MakeAction(Character, "IA_FieldStudy_RT", EInputActionValueType::Boolean);
	if (!Character->CraftAction)      Character->CraftAction      = MakeAction(Character, "IA_Craft_RT",      EInputActionValueType::Boolean);
	if (!Character->AmmoTypeAction)   Character->AmmoTypeAction   = MakeAction(Character, "IA_AmmoType_RT",   EInputActionValueType::Boolean);
	if (!Character->WhistleAction)    Character->WhistleAction    = MakeAction(Character, "IA_Whistle_RT",    EInputActionValueType::Boolean);
	if (!Character->ProneAction)      Character->ProneAction      = MakeAction(Character, "IA_Prone_RT",      EInputActionValueType::Boolean);
	if (!Character->NightAction)      Character->NightAction      = MakeAction(Character, "IA_Night_RT",      EInputActionValueType::Boolean);
	if (!Character->LightAction)      Character->LightAction      = MakeAction(Character, "IA_Light_RT",      EInputActionValueType::Boolean);

	if (Character->HotbarSlotActions.Num() < 9) Character->HotbarSlotActions.SetNum(9);
	for (int32 i = 0; i < 9; ++i)
	{
		if (!Character->HotbarSlotActions[i])
		{
			Character->HotbarSlotActions[i] = MakeAction(Character,
				FName(*FString::Printf(TEXT("IA_Slot%d_RT"), i + 1)),
				EInputActionValueType::Boolean);
		}
	}

	// Apply runs from BeginPlay, from SetupPlayerInputComponent and after a key
	// was changed. A second NewObject with the same outer + name re-constructs
	// the live context in place while the input subsystem still holds it, so the
	// one there is stays: emptied and filled again if the keys are other ones.
	UEnhancedInputLocalPlayerSubsystem* Subsystem =
		ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
	UInputMappingContext* IMC = FindObject<UInputMappingContext>(Character, TEXT("IMC_QR_Runtime"));
	const bool bOwnKeys = QRKeys::AnyChanged();
	if (IMC && Character->MappedKeys == QRKeys::Edition())
	{
		// Re-adding an applied context only refreshes its priority.
		if (Subsystem) Subsystem->AddMappingContext(IMC, /*Priority*/ 0);
		return;
	}
	const bool bAgain = IMC != nullptr;
	if (bAgain) IMC->UnmapAll();
	Character->MappedKeys = QRKeys::Edition();

	// ── Build the mapping context ──
	if (!IMC) IMC = NewObject<UInputMappingContext>(Character, "IMC_QR_Runtime");

	// Move: WASD with axis modifiers (W = +Y, S = -Y, D = +X, A = -X).
	auto AddMoveKey = [&](FKey Key, bool bNegate, bool bSwizzleYX)
	{
		FEnhancedActionKeyMapping& M = IMC->MapKey(Character->MoveAction, Key);
		if (bSwizzleYX) M.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(IMC));
		if (bNegate)    M.Modifiers.Add(NewObject<UInputModifierNegate>(IMC));
	};
	AddMoveKey(QRKeys::Of(EQRKey::Forward), /*negate*/ false, /*swizzleYX*/ true);   // +Y
	AddMoveKey(QRKeys::Of(EQRKey::Back), /*negate*/ true,  /*swizzleYX*/ true);   // -Y
	AddMoveKey(QRKeys::Of(EQRKey::Right), /*negate*/ false, /*swizzleYX*/ false);  // +X
	AddMoveKey(QRKeys::Of(EQRKey::Left), /*negate*/ true,  /*swizzleYX*/ false);  // -X

	// Look: mouse XY → action Axis2D. Negate Y so up = look up (UE Y-down).
	{
		FEnhancedActionKeyMapping& MX = IMC->MapKey(Character->LookAction, EKeys::MouseX);
		// MouseX is X, default — no modifiers needed (action wants X in .X).
		FEnhancedActionKeyMapping& MY = IMC->MapKey(Character->LookAction, EKeys::MouseY);
		MY.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(IMC));
		MY.Modifiers.Add(NewObject<UInputModifierNegate>(IMC));
	}

	for (int32 I = 0; I < QRKeyRules::Rows; ++I)
	{
		const EQRKey What = static_cast<EQRKey>(I);
		const UInputAction* Action = ActionOf(*Character, What);
		if (!Action) continue;
		IMC->MapKey(Action, QRKeys::Of(What));
		const FKey Also = QRKeys::AlsoOf(What);
		if (Also.IsValid()) IMC->MapKey(Action, Also);
	}

	// Save as the character's default mapping context. The runtime context
	// always goes in at priority 0; BeginPlay adds DefaultMappingContext
	// (BP-authored, or this IMC promoted) at 100 so authored rebinds win.
	// The old arrangement (runtime at 50 when a BP context existed at 0)
	// was inverted — runtime defaults silently overrode BP keys.
	const int32 Priority = 0;
	if (!Character->DefaultMappingContext)
	{
		Character->DefaultMappingContext = IMC;
	}

	if (Subsystem)
	{
		if (bAgain) Subsystem->RemoveMappingContext(IMC);
		Subsystem->AddMappingContext(IMC, Priority);
		// Keys a Blueprint brought along would win over the player's own.
		if (bOwnKeys && Character->DefaultMappingContext != IMC) Subsystem->RemoveMappingContext(Character->DefaultMappingContext);
	}
}

const UInputAction* UQRInputDefaults::ActionOf(const AQRCharacter& Character, EQRKey What)
{
	switch (What)
	{
	case EQRKey::Jump:      return Character.JumpAction;
	case EQRKey::Sprint:    return Character.SprintAction;
	case EQRKey::Crouch:    return Character.CrouchAction;
	case EQRKey::Prone:     return Character.ProneAction;
	case EQRKey::LeanLeft:  return Character.LeanLeftAction;
	case EQRKey::LeanRight: return Character.LeanRightAction;
	case EQRKey::Interact:  return Character.InteractAction;
	case EQRKey::Fire:      return Character.FireAction;
	case EQRKey::Aim:       return Character.UseHeldAction;
	case EQRKey::Reload:    return Character.ReloadAction;
	case EQRKey::Rounds:    return Character.AmmoTypeAction;
	case EQRKey::Drop:      return Character.DropAction;
	case EQRKey::Light:     return Character.LightAction;
	case EQRKey::Whistle:   return Character.WhistleAction;
	case EQRKey::Study:     return Character.FieldStudyAction;
	case EQRKey::Craft:     return Character.CraftAction;
	case EQRKey::Inventory: return Character.InventoryAction;
	case EQRKey::Codex:     return Character.CodexAction;
	case EQRKey::Map:       return Character.MapAction;
	case EQRKey::Browser:   return Character.CreativeBrowserAction;
	case EQRKey::Night:     return Character.NightAction;
	case EQRKey::BeltNext:  return Character.HotbarNextAction;
	case EQRKey::BeltPrev:  return Character.HotbarPrevAction;
	case EQRKey::Pause:     return Character.PauseAction;
	default: break;
	}
	const int32 Belt = int32(What) - int32(EQRKey::Slot1);
	return Character.HotbarSlotActions.IsValidIndex(Belt) ? Character.HotbarSlotActions[Belt].Get() : nullptr;   // walking is no single action
}
