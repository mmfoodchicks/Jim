# Combat leftovers, 2026-12-22

Second pass on the weapon side: raider loot, attachments, arrow types, the armory rack, colonists in a raid, timed jam clearing.
Nothing was compiled in Unreal or played. Several parts do nothing until the lines in "Lines you must add" are in.

Paths are under `QuietRiftEnigma/Source/`. No new items were added, so there are no recipe or research rows to write.

## Checks

| Check | Result |
|---|---|
| `Tools/Tests/armory_rules.cpp` (new), `combat_rules.cpp` | pass |
| CompileCheck `--module QRCombatThreat` (also `--unity`) | 0 errors |
| CompileCheck `--files` for every game-module file I changed, plus QRItemInstance, QRSaveSnapshotLibrary, QRSaveGameSystem, QRWorldItem, QRFactionCamp, QRBuildModeComponent | 0 errors |
| CompileCheck `QRCharacter.cpp` | 2 errors, both yours: `TellOwner` (1444) and `NotifyHUD` (1868) no longer match their declarations in `QRCharacter.h` |
| `--link` on one module | only cross-module "unresolved" noise |

## What was built

### 1. Raider loot
- `QuietRiftEnigma/Private/QRNPCActor.cpp:295` `DropBodyLoot`, called from `HandleDied`. Server only, once per body (`bBodyLootDropped`), whoever made the kill. Only an NPC with `UQRRaidPartyAI` drops; villagers and survivors drop nothing.
- Rules: `QRCombatThreat/Public/QRArmoryRules.h` `RaiderLoot`. At most 3 stacks per body.
- Raiders are the only hostile people that exist as actors. Camps have no garrison actors, so "hostile faction soldiers" means raiders today.
- Raiders fight hand to hand and show no weapon, so "what they carried" is a blade by tier and sometimes a holstered sidearm.

| Tier | Pistol | Blade (if no pistol) | Food or bandage | Rounds per body (loaded + loose) |
|---|---|---|---|---|
| Inexperienced | 0% | 50% wood club | 25% | 0 |
| Competent | 10% | 45% stone spear | 30% | 0.65 |
| Veteran | 20% | 40% hatchet | 35% | 1.6 |
| Fanatic | 30% | 35% machete | 40% | 2.85 |

- The pistol is always `WPN_SERVICE_PISTOL`, at 20 to 60% durability, with 0 to 6 rounds in it and 2 to 11 loose `AMO_PISTOL`. Blades drop at 25 to 60%. The extra is one `FOD_JERKY_STRIP` or one `MED_BANDAGE`.
- **Value per raid.** A default 3-raider Competent raid yields on average 0.3 worn pistols, 2 pistol rounds, 1.35 worn primitive blades and 0.9 food-or-bandage. A 3-raider Fanatic raid: 0.9 pistols, 8.5 rounds. A pistol at that wear is fouled (it jams until cleaned with a kit), so loot gives a first gun early but never ammunition supply: one crafted batch is 30 rounds.

### 2. Attachments
- Field: `UQRItemInstance::FittedParts` (`QRItems/Public/QRItemInstance.h:68`), replicated with a redraw, copied by `CopyStateFrom`, saved in `FQRItemSaveData::FittedParts` (`QRSaveTypes.h:63`, capture/apply `QRSaveSnapshotLibrary.cpp:43/56`). Save stays v16; older saves load it empty.
- Rules: `QRArmoryRules.h` `PartFor` (numbers copied from `DT_ArmoryAttachments.csv`), `GunFor` (which slots, strongest optic), `CanFit`.
- Engine side: `QRCombatThreat/Private/QRWeaponFitting.cpp`.

| API on `UQRWeaponComponent` | Line | Notes |
|---|---|---|
| `bool CanFit(Gun, Part, FText& OutReason) const` | 87 | safe on a guest |
| `void RequestFit(Gun, Part)` | 122 | guest goes through `Server_Fit` |
| `void RequestUnfit(Gun, EQRAttachSlot Slot)` | 129 | needs pack room |
| `static EQRAttachSlot SlotOfPart(FName)`, `static FName GetFittedPart(Gun, Slot)`, `static bool GunHasSlot(FName WeaponId, Slot)` | 57 to 80 | for menu rows |
| `float GetNoiseRadiusMeters() const` | 244 | |
| `void GetScopeView(bool& bScope, float& ZoomMult) const` | 249 | |
| `FOnWeaponNotice OnWeaponNotice` | header | result text, raised on the owner's machine |

- Slots per gun (also written into new `AttachSlots` / `MaxZoom` columns of `DT_ArmoryWeapons.csv` and `FQRArmoryWeaponRow`; the code table is what runs):

| Gun | Slots | Strongest optic |
|---|---|---|
| Pistol | muzzle, magazine, optic | red dot |
| SMG, carbine | all five | 4x |
| DMR | all five | 8x |
| Pump shotgun | stock, optic | red dot |
| Both snipers | muzzle, stock, optic | 16x |
| Crossbow | optic | 4x |

- Effect: recoil up/down and sideways, spread (optics only while aiming), magazine size (30 becomes 40, 15 becomes 20), reload time, gunshot radius, zoom. A suppressor also sets `bHasSuppressor`, so it fouls the gun faster as before.
- The gun in hand updates at once on host and guest (`ActiveParts` replicates; `ApplyFittedParts` line 211).
- `DT_ArmoryAttachments.csv` Zoom column was `4x`, `8x`: a float column. Now plain numbers.
- The table has 9 attachments, not 11.

### 3. Arrow and bolt types
- `void RequestLoadAmmo(FName AmmoId)` (`QRWeaponFitting.cpp:297`, guest-safe) and `void GetCarriedAmmoTypes(TArray<FName>& Out) const` (275; plain type first, then by name).
- The nocked arrow goes back to the pack, the new one is nocked. The choice is stored on that bow (in `FittedParts`), so it survives a swap and a save. When the chosen type runs out the bow falls back to the plain arrow and says so.
- The ammo readout shows the arrow's name (`QRAmmoHUDWidget.cpp`).
- Hit side: `QRWeaponComponent.cpp:668` `ResolveAmmoEffect`, 719 `ApplyPelletDamage`, `QRWeaponFitting.cpp:367` `ApplyArrowHit`; game side `QuietRiftEnigma/Private/QRArrowEffects.cpp` (a world subsystem listening to `UQRWeaponComponent::OnArrowLanded`).

| Type | Damage | Effect | Picked up again (miss / flesh) |
|---|---|---|---|
| Standard | x1.0 | bleed on people | 60% / 35% |
| Broadhead | x1.2 | people bleed; animals lose 1.5/s for 12 s | 60% / 35% |
| Armor piercing | x1.0 | skips 60% of the target's armour | 60% / 35% |
| Poison | x0.6 | 3/s for 20 s (60 total), plus Toxin on people | 50% / 0 |
| Tranq | x0.25 | an animal stands asleep 45 s (scaled by 80 / its max health, 11 to 68 s); a mount's stress drops 30 | 50% / 0 |
| Fire | x0.85 | 4/s for 8 s | never |
| Explosive | x1.0 | blast 3.5 m: 75% of base damage at the centre, a quarter at the edge; hurts the shooter too | never |
| Tracker | x0.1 | a red glow rides the target for 3 minutes, for all players | 50% / 0 |
| Cryo, EMP, smoke | x0.7, x0.5, x0.1 | **nothing else**: no cold, electronics or gas system exists | never |

- Same-type DoT restarts its clock; it does not stack.
- Limits: a sleeping predator can still bite at arm's reach (only its movement stops), and the AI's far-distance sleep can wake it early. Tranq does nothing to people. A sky shot loses the arrow.

### 4. Armory rack
- `QuietRiftEnigma/Public/QRArmoryRackActor.h`, `.cpp`. Stock is a real count of `KIT_MILITIA_BASIC`. A new rack is empty. `MaxKits` (4) is pegs.
- `bool PlayerUse(AActor* Player, FText& OutMessage)` (74): kit in hand goes on; otherwise one comes off into the pack. `FText GetUsePrompt(const AActor* Player) const` (116). `AddKits(n)`, `CaptureStock()`, `ApplyStock(n)`, `GetKitsCheckedOut()`.
- A colonist's kit comes off the count and returns when they stand down, flee or die. Colonists still fight with `KitDamage` 18 a shot; they spend no rounds.
- The rack now replicates so a guest's prompt shows the count.

### 5. Colonists in a raid (`QRCivilianReactionComponent.cpp`)
| Fault | Fix |
|---|---|
| The reaction also ran on guests, moving bodies locally between updates | server only (189) |
| Fight or flee was decided once; militia fought on at a sliver of health | a fighter below the flee line breaks off and the kit goes back (256) |
| A fighter with a wall between them and the raider aimed at the wall for the rest of the raid | walks toward the target until the line is clear (296); `FireAtTarget` reports a blocked shot (356) |
| A raider shot by militia never learned who shot it (`AQRNPCActor::TakeDamage` dropped the causer) | passes the causer (`QRNPCActor.cpp:280`), so raiders turn on the militia |

Not changed: militia shots make no sound or flash; hiding is still "back off and stand".

### 6. Timed jam clearing
- `float BeginClearJam()` (`QRWeaponFitting.cpp:452`) clears the jam after `MalfunctionClearSeconds` (4 s, the design's own number), with the slide sound; the readout shows `...`. `ClearJam()` stays instant.

## Lines you must add

**Without 1 to 3 the rack is worse than before; without 4 and 5 attachments cannot be reached by a player.**

1. `QRBuildModeComponent.cpp:83` (blocks removal of any rack that is not full today):
   ```cpp
   Now.KitsOut=Rack->GetKitsCheckedOut();
   ```
2. `QRBuildModeComponent.cpp` `CapturePieceState` (near 1110) and `ApplyPieceState` (near 1148), reusing `StoredItems`:
   ```cpp
   else if (const AQRArmoryRackActor* Rack = Cast<AQRArmoryRackActor>(Piece))
   {
       if (Rack->CaptureStock() > 0)
       {
           FQRItemSaveData Kits;
           Kits.ItemId = AQRArmoryRackActor::KitItemId();
           Kits.Quantity = Rack->CaptureStock();
           Out.StoredItems.Add(Kits);
       }
   }
   ```
   ```cpp
   else if (AQRArmoryRackActor* Rack = Cast<AQRArmoryRackActor>(Piece))
   {
       int32 Kits = 0;
       for (const FQRItemSaveData& S : Saved.StoredItems) if (S.ItemId == AQRArmoryRackActor::KitItemId()) Kits += S.Quantity;
       Rack->ApplyStock(Kits);
   }
   ```
   Old saves load racks empty. If removal refunds contents, refund `CaptureStock()` kits.
3. `QRGameMode.cpp:2891` starter village (otherwise nobody can arm):
   ```cpp
   if (AActor* RackPiece = Place(UQRBuildModeComponent::WeaponRackPieceId(), Center + FVector(900.0f, -500.0f, 0.0f), 90.0f))
   {
       if (AQRArmoryRackActor* Rack = Cast<AQRArmoryRackActor>(RackPiece)) Rack->AddKits(2);
       ++Placed;
   }
   ```
4. `QRCharacter.cpp` `DoInteract` (before the harvestable branch) and the prompt chain (near 2089):
   ```cpp
   if (AQRArmoryRackActor* Rack = Cast<AQRArmoryRackActor>(Target))
   {
       FText Said;
       Rack->PlayerUse(this, Said);
       NotifyHUD(Said);
       return;
   }
   ```
   ```cpp
   else if (const AQRArmoryRackActor* Rack = Cast<AQRArmoryRackActor>(Target))
   {
       Verb = Rack->GetUsePrompt(this);
       Name = FText::GetEmpty();
   }
   ```
5. `QRCharacter.cpp` once, where the weapon component is set up (BeginPlay), with a `UFUNCTION() void HandleWeaponNotice(const FText& Message) { NotifyHUD(Message); }`:
   ```cpp
   Weapon->OnWeaponNotice.AddDynamic(this, &AQRCharacter::HandleWeaponNotice);
   ```
6. `QRCharacter.cpp:3004 to 3026`, replace the name-based block:
   ```cpp
   bool bHasScope = false;
   float ScopeZoom = 1.0f;
   if (Weapon) Weapon->GetScopeView(bHasScope, ScopeZoom);
   if (CachedView)
   {
       CachedView->SetScopeAvailable(bHasScope);
       CachedView->SetScopeZoomMultiplier(ScopeZoom);
   }
   ```
   `RefreshHeldItemMesh` must also run when parts change on the gun in hand (it does if it follows `OnInventoryChanged`).
7. `QRCharacter.cpp:1441`: `Weapon->GetNoiseRadiusMeters() * 100.0f, false);` (today a suppressor is x0.3; the table says x0.62).
8. `QRCharacter.cpp:1493`: `Weapon->BeginClearJam();` and drop the "Jam cleared." line after it (the component says it when done). Suggested: `TellOwner("Clearing the jam...")`.
9. `QRWorldItem.h/.cpp`: add `TArray<FName> FittedParts;`, copy it in `CaptureInstanceState` and onto `Staging` in `TryPickup`; `QRGameMode.cpp:1062` `S.Item.FittedParts = WI->FittedParts;` and `:1117` the reverse. Without it a dropped gun loses its parts.
10. Inventory menu: "Fit to..." for an item where `SlotOfPart(id) != None`, listing carried guns where `CanFit` is true; "Remove <part>" per `GetFittedPart(Gun, Slot)`. Key for arrows: cycle `GetCarriedAmmoTypes` and call `RequestLoadAmmo`.
11. `QRCharacter.h` / `.cpp` do not compile against each other right now (see Checks).

## Numbers chosen, and why

- Loot chances: a gun must be rare enough that crafting stays the source. Table above.
- Armor piercing ignores 60%: on 50% armour the target takes 80 instead of 50.
- Poison totals 60, just over a plain bow hit (55), but only if the target lives 20 s.
- Tranq 45 s base: enough to walk up to a grazer; a 300 HP animal gets 12 s.
- Arrow recovery 60% miss, 35% flesh: arrows last roughly two shots each.
- Blast 3.5 m, 75% of base: a crossbow bolt does 90 to the target and up to 67 around it.
- Jam clear 4 s: the value already on the component from the v1.17 design.

## Not done

- A part's own durability is lost when fitted; it comes back as new.
- Taking an extended magazine off a gun that is not in hand loses the rounds above the bare size at next draw (in hand, they return to the pack).
- Parts are not drawn on the gun model.
- Militia spend no ammunition and their shots are silent.
- A kit out with a fighter when its rack is removed is lost.
- Cryo, EMP, smoke: no effect beyond a weak hit.
- Jam state is still per held weapon, not saved per gun.
- `MANUAL_EDITOR_TASKS.md`: re-import `DT_ArmoryWeapons` and `DT_ArmoryAttachments` (new columns, numeric Zoom). Not edited by me.

## PIE checks (after the lines above are in)

1. Kill a raider as host, then as guest: one small pile by the body, at most three items. Kill a villager (creative): nothing.
2. Pick up a dropped pistol: it shows wear, a few rounds, and jams until cleaned.
3. Carry a carbine and a suppressor, fit it from the pack: message "Fitted the Suppressor to the Rifle Carbine." Shots startle animals at a shorter distance. Try a second muzzle part: refused with the reason.
4. Extended magazine on a carbine in hand: reload fills 40. Take it off: 10 rounds return to the pack.
5. 8x scope on a DMR: aim shows a tighter view than the bare DMR. 4x on a pistol: refused.
6. Save, quit, load: parts still on the gun.
7. Bow with standard and poison arrows: switch type, the readout names it, the plain arrow returns to the pack. Shoot a grazer with poison: it keeps losing health for 20 s.
8. Tranq a grazer: it stands still for under a minute. Tracker: a red light follows it.
9. Explosive bolt at a group: all are hurt; stand close and you are too.
10. Walk where arrows landed: some lie on the ground to pick up.
11. Rack: F with a Militia Kit in hand racks it; F with empty hands takes one. Save and load keeps the count.
12. Raid with two kits racked: brave villagers run to the rack, the count drops, they shoot; a badly hurt one runs away and the count comes back.
13. Jam a fouled gun, press R: about 4 s, then "Jam cleared."
