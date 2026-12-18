# Journal tabs and expedition menus

## Integration for Claude

QRCodexWidget now builds wrapping tabs from visible records. The starting set is All, Flora, Fauna, Survival, Materials & gear, Biomes and Places. Other categories appear on first discovery. The same filter excludes Undiscovered entries from search, counts and All. Survival has five static guides. Reserve QRGuide_ IDs for the UI. These pages never call Record and never grant progress. Existing wildlife study opens Fauna and clears stale search text.

Remnants uses the existing Remnant category recorded by QRRemnantSite. The first observed record unlocks that tab. The Final Clan tab is ready, but no matching reveal event was found. At the intended story reveal, call this on the player's journal subsystem with a localized title for the actual encounter.

```cpp
Codex->Record(TEXT("STORY_FinalClan_Contact"), TEXT("FinalClan"),
    EncounterTitle, EQRCodexDiscoveryState::Observed);
```

Use distinct persistent IDs for subsequent entries. The subsystem retains the original category of an ID. Final Clan and Final_Clan also resolve to FinalClan. Keep any spoiler-bearing item names and other records gated at their source. Use the same category pattern for future chapters. No new save fields or gameplay triggers were added.

QRMainMenuWidget groups launch choices above settings and exit, with save context. QRPauseMenuWidget shows discovered record count and warns when multiplayer continues. Existing save, travel, confirmation and input handlers are unchanged.

## Checks

A standalone C++17 harness compiled the actual journal grouping helpers against substitute data types and tested hidden records, successive reveals, aliases, reserved guide IDs and a fresh book. Unreal build and PIE remain pending. Rebuild Editor with Unreal closed. No Python setup.

- Check 720p and ultrawide tab wrapping, fresh game, guide search, empty categories, and Esc clearing search.
- Study wildlife with a previous search active. Confirm correct Fauna selection.
- Test site interaction and the future clan event independently, save/reload, then open a fresh expedition and check All and search for leaks.
- Verify solo and multiplayer pause state and overwrite confirmation.

## Coverage target

Give each distinct discoverable subject a stable record, with repeat encounters enriching the same page. Include species, plants, fungi, resources, equipment, structures, settlements, people, factions, hazards, biomes, wreck sections, signals and story evidence. Keep unique named individuals and artifacts distinct. This is a content and discovery-hook backlog, not a claim of full coverage.

Observed pages offer short prompts. Sampled items expose definition data. Known and Mastered pages can display authored findings, searchable only after release. Use plain observations for ordinary objects. Reserve detailed ecology, chemistry and behavioral evidence for subjects that warrant it. Keep speculation separate from confirmed findings. The current schema has one description, so separate research tiers beyond Known will need more source data.
