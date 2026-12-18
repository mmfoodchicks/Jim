# Meridian field UI | Claude review, 18 December 2026

Base af0e5953 on claude/unreal-cpp-blueprint-catchup-nGaRb. Brodey authorized visual C++ edits for missions, crafting and item artwork. Keep gameplay, tool switching, movement and input work separate. Reconcile any concurrent edits before publishing.

[Mission layout](Mission.png) · [Crafting layout](Crafting.png) · [Item renders](Inventory.png) · [Source artwork](FieldKit.zip)

The layout images are design references with example values. Live UMG uses the existing project fonts and styles, continuous progress bars, text Pin/Unpin buttons, a text queue and live hints. The compass, survey glyph, keycaps, divided meter and queue thumbnail in the references are optional art in the kit. No SVG renderer or editor import required. Do not move this zip under Art because the art-pack importer scans that directory for mesh manifests.

## Changed files

Paths below are relative to QuietRiftEnigma/Source/QuietRiftEnigma.

- Private/QRMissionHUDWidget.cpp and Public/QRMissionHUDWidget.h. Keep the existing upper-right Objectives region and DPI fit. The lead title and count now precede the hint. Added a gold heading strip, separators and per-row progress bars with matching UPROPERTY arrays. Rebuild arrays together on count changes. Refresh visibility even when a row changes role without a count change. Numeric starter amounts use the current “have / need” format. Localizing this string will need a typed fraction. Other missions use CurrentProgress and TargetQuantity. Survey, crew rotation, key hints, timers and zero totals hide meters.
- Private/QRCraftingWidget.cpp and Public/QRCraftingWidget.h. Close moved to the header. Cancel and Clear are inside the scrolling queue section. Build stays below the independently scrolling sidebar. Recipe cards group a 56-unit icon with the name and wrapping ingredients. Duration has its own column. Ready, queueable and locked rows have different accents and text. FQRCraftRowRefs keeps a weak stripe reference and last visual state. Queue availability and ingredient checks remain authoritative. Keep the existing wheel guard.
- Private/QRItemPresentation.cpp and Private/QRFieldCaptures.inl. Explicit InventoryIcon wins. Seven exact item IDs then use 64² BGRA captures cached at 1024–1030. Family art remains the fallback. The stone axe previously fell through to generic stone. The include contains only pixel constants. For replacement, resize the transparent 256² Icons/T_UI_ID.png from FieldKit.zip to 64², export straight-alpha 8-bit BGRA, read little-endian 32-bit words in row order and zero invisible pixels. Fern is spare art. No new asset references.
- Docs/UI/FieldKit contains this review, the three preview images and FieldKit.zip with original PNGs, editable SVG layouts and separate skin pieces. AI_HANDOFF.md links here.

## Checks and next playtest

Standalone g++ C++17 test compiled QRFieldArt.h with the new include and checked visible and transparent coverage of each capture. Archive integrity, source delimiters and delegate binding comparisons passed. Compared the starter objective function and crafting event/input handlers, list rebuild and tick with the base. No full UE build or PIE here.

1. Rebuild QuietRiftEnigmaEditor Development Win64 with the editor closed because public widget headers changed. No Python needed for this UI.
2. Test 1280 × 720, ultrawide and increased UI scale. Check bright sky, hint wrapping, quest replacement with equal row counts, hidden tracker, crew pages, Hold V and live scout distance.
3. Test B and a bench. Check long ingredient names, short and long timers, reusable inputs, search, pinning, filters, blocked work, Cancel, Clear, Build and Close. Check that scrolling past either list boundary leaves the belt unchanged.
4. Check the pick, axe, flake, branch, stone, cordage and fiber across inventory, crafting and hotbar. If authored icons mask the new captures, inspect the item definition before changing precedence. Check first-person hotbar behavior separately.
