# Survival HUD and inventory | 18 December 2026

## Scope for Claude

Visual C++ only. No changes to input, slot assignment, inventory ownership, item definitions, combat, animations, save data or survival simulation. Rebuild Development Editor with Unreal closed because QRHotbarHUDWidget.h changed. No Python or asset import.

- QRInventoryGridWidget and QRItemPresentation now distinguish authored images and seven embedded starter renders from generic family symbols. Only generic or missing art needs the short label. Corner counts and a separate condition strip free up icon space. Hover for weight, volume, condition percent and raw durability. Existing load meters and drag coordinates remain intact. Gold identifies pockets and blue identifies additional storage.
- QRFieldArt adds seven dim equipment hints and details on the suit, boots and harness. The pick and shield are visual hints only. FitsSlot still decides compatibility.
- QRHotbarHUDWidget and QRFieldGeometry use 82-unit tiles with 49-unit icons inside the existing center region. Gold marks selection. The bottom strip samples durability at 4 Hz for wear between slot events. Red starts at 20%. No draw timer was exposed by the hotbar. Connect a future draw indicator to the actual equip transition.
- QRVitalsHUDWidget emphasizes health and shows one priority notice for oxygen, health, water, food or injury count. Temperature remains alongside it outside 36–38 °C. Other low readings retain their individual warning marks.

## Verification

Standalone C++17 checked all 256 suit masks, nonempty gear icons, equipment bounds in both views, condition edge cases and compile-time HUD spacing. Unreal compilation and PIE are pending.

1. Try 1280×720, 1920×1080 and ultrawide. Check nine slots, caption, vitals and left/right clearance.
2. Drag, rotate and stack items. Compare starter stone and a generic item. Check both gear views and two-handed reservation.
3. Select a worn tool, break it, then repair or replace it. Verify the bar and caption. Check empty, safe and unsafe canteens.
4. Combine low oxygen with cold, then recover. Check that injury count appears when urgent needs clear and the status disappears after treatment.
