# Aiming, guarding and jams (22 December 2026)

Type-checked offline and tested as rules (`Tools/Tests/aim_rules.cpp`). Not yet
built in Unreal or played.

## What changed

- **Right-click brings the gun to your eye.** Its own front sight lands on the
  exact middle of the screen. Before, only the view zoomed and slid 9 cm to the
  right while the gun stayed at the hip.
- **Raising a gun takes time**: pistol 0.17 s, carbine 0.24, long-range rifle
  0.40, plus what the optic adds (`AimTimeAdd` in `DT_ArmoryAttachments.csv`: red
  dot 0.02, 4x 0.08, 8x 0.14, 16x 0.22). A shot counts as aimed once the gun is 80 % up.
- **The scope picture appears when the scope reaches the eye**, not on the click.
- **The aim drifts a little.** Less when crouched, more when walking, out of
  breath or behind a 16x scope. It moves the view, so the shot goes where the sights are.
- **Red dot sights show a red dot.** Down plain sights there is no crosshair.
- **Mouse speed follows the zoom**, so a 16x scope no longer whips across the hill.
- **Right-click with a blade, club or spear guards**: 40 % of a close blow from
  the front (20 % with a knife), and the weapon wears. No zoom any more.
- **Shields** are held under the eyes when raised and lower at rest. A riot
  shield used to cover the middle of the screen while you only carried it.
- **A jam stays in the gun** when you put it away, drop it or save. Drawing it
  again used to clear it.
- **A gun from the bench is empty.** Found guns still hold what they held.

## Where

`Public/QRAimRules.h` (all numbers), `QRFPViewComponent` (raise amount, view,
sway), `QRCharacterTools.cpp` (`PickAimHold`, `UpdateHeldPose`, `GuardedDamage`),
`UQRItemInstance::bJammed` (save v16), `NearClipPlane=3` in `DefaultEngine.ini`
(at the default 10 cm the camera cut the stock open).

A model can bring its own sight points: sockets `SightRear` and `SightFront`
override the numbers in code.

## Check in the editor

1. Restart the editor once (the clip plane is read at start).
2. Carbine, SMG, pistol, shotgun, crossbow: hold right-click. The front post
   sits on the middle of the screen; a shot at 10 m hits what it covers.
3. DMR and both snipers: the scope picture comes up after the gun does; the
   gun is not visible through it. Let go: no flash of the zoomed view.
4. Fire a full magazine while aiming: the sights shake but come back.
5. Left-handed setting: the same, mirrored.
6. Swap weapons with right-click held: the new one starts at the hip.
7. Take a hit from an animal with an axe raised, and without: less damage raised.
8. Look at walls and the ground from very close: nothing flickers from the
   closer clip plane.

## Review (second reviewer, same day)

Four findings, all confirmed in the code and fixed:

1. Putting a gun away while its jam was being cleared left the clear timer
   running. It ended with an empty hand "ready to fire" and the stowed gun
   un-jammed. `CancelReload` now stops that work too, the jam stays in the
   gun, and `ClearJam` never wakes a holstered weapon.
2. The melee guard also stopped bullets fired from under 3.8 m. It now turns
   only blows from a body whose weapon uses no ammunition.
3. Raising a weapon out of a sprint jumped the view by ten degrees in one
   frame. The raise now starts from the view the eye had.
4. Swapping or dropping a raised gun jumped the view back at once. The old
   zoom holds until the weapon is down.

Checked and found right by the same review: raise, fire, reload and release;
swap, drop and death while raised; menus; guests; left-handed play; fitting a
scope while raised; sway; jams through saves, chests, drops and pickups;
creative mode; crafted guns arriving empty. Not checked: mounting while
raised, sight numbers against the real models, the 3 cm clip plane.
