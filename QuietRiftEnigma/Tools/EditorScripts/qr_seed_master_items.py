"""
qr_seed_master_items.py — create a UQRItemDefinition for every row of
DT_Items_Master.csv that has no definition asset yet.

Why: the 2026-12-10 audit (slice 5, S5-17) counted 145 of the 277 master
rows with no asset: 67 MAT_, 53 CMP_, 18 REF_, 4 FOD_, 3 PLACE_. Recipes,
crash loot and resource nodes reference these ids; an id with no asset
resolves to null, so the item silently never appears (a recipe can't
deliver it, a wreck drops nothing, a node yields nothing).

This seeder writes a minimal, mesh-less definition per missing id:
ItemId, DisplayName (the CSV "Item" column), Description (the CSV
"Notes / Primary Use" column), Category, mass, volume and stack size from
the CSV category. Item ids that need a specialised seeder (weapons, ammo,
attachments, rigs, packs, equipment) are reported and skipped; their
seeders already cover every row.

The recipe + research mirror rule is not affected: these rows already
exist in DT_Items_Master and their recipes/tech nodes already reference
them. This only gives them an asset.

Asset name == ItemId (FQRSaveSnapshot::ResolveItemDefinition maps ids by
asset name), so existence is checked across the whole asset registry,
not by path: an id already seeded into any bucket is left alone.

Idempotent. Run from the UE Python console:
  exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_seed_master_items.py').read())
  run()                # create the missing definitions
  run(dry_run=True)    # list what would be created
Then save all (Ctrl+Shift+S) and commit the new .uasset files.
"""

import csv
import os

import unreal

ITEMS_PKG_ROOT = "/Game/QuietRift/Data/Items"
MASTER_CSV_REL = os.path.join("QuietRift", "Data", "DT_Items_Master.csv")

# CSV Category -> (bucket, EQRItemCategory python member, mass_kg, max_stack)
# Python enum members are UPPER_SNAKE (EQRItemCategory::ReferenceComp ->
# REFERENCE_COMP). There is no "Material" category: materials are RESOURCE.
CATEGORY_RULES = {
    "Material":                   ("Materials",           "RESOURCE",       0.8, 50),
    "Material / Food Logistics":  ("Materials",           "RESOURCE",       0.8, 50),
    "Component":                  ("Components",          "COMPONENT",      0.5, 20),
    "Item":                       ("Components",          "COMPONENT",      0.6, 10),
    "Component / Container":      ("Containers",          "COMPONENT",      1.0, 1),
    "Consumable":                 ("Components",          "COMPONENT",      0.3, 10),
    "Tech":                       ("Components",          "COMPONENT",      0.5, 5),
    "Leadership":                 ("Components",          "COMPONENT",      0.2, 1),
    "Reference Component":        ("ReferenceComponents", "REFERENCE_COMP", 1.5, 1),
    "Food":                       ("Food",                "FOOD",           0.4, 20),
    "Food / Crop":                ("Food",                "FOOD",           0.3, 30),
    "Buildable / Logistics":      ("Building",            "COMPONENT",      15.0, 1),
    "Buildable / Storage":        ("Building",            "COMPONENT",      15.0, 1),
    "Buildable / Defense":        ("Building",            "COMPONENT",      15.0, 1),
}

# Prefixes another seeder owns (they need weapon/container/armour data a
# plain definition can't carry). Missing rows here are reported, not made.
SPECIALISED_PREFIXES = ("WPN_", "AMO_", "AMM_", "ATT_", "RIG_", "PACK_", "EQP_", "COS_")

# Conservative food values until food values are seeded into the CSV
# (open question in Audits/2026-12-10/00_user_decisions.md).
# id -> (CaloriesRaw, CaloriesCooked, WaterContentML, SpoilRatePerHour,
#        RawRiskChance, EQRFoodOriginClass python member)
FOOD_VALUES = {
    "FOD_MRE":            (1200.0, 1200.0,  50.0, 0.0005, 0.0,  "EARTH_SEALED"),
    "FOD_SHIPBOARD_FOOD": ( 450.0,  450.0,  80.0, 0.0010, 0.0,  "SHIP_RATION"),
    "FOD_POTATO_EARTH":   (  70.0,  160.0,  60.0, 0.0050, 0.10, "EARTH_CROP"),
    "FOD_POTATO_MUTATED": (  70.0,  180.0,  60.0, 0.0080, 0.25, "NATIVE"),
}


def _master_rows():
    path = os.path.join(unreal.Paths.project_content_dir(), MASTER_CSV_REL)
    with open(path, encoding="utf-8") as f:
        return [r for r in csv.DictReader(f) if (r.get("ItemId") or "").strip()]


def _existing_definition_names():
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    class_path = unreal.TopLevelAssetPath("/Script/QRItems", "QRItemDefinition")
    assets = registry.get_assets_by_class(class_path, True)
    return {str(a.asset_name) for a in assets}


def _category(member):
    enum = getattr(unreal, "QRItemCategory", None)
    return getattr(enum, member, None) if enum is not None else None


def _set(asset, prop, value):
    if value is None:
        return
    try:
        asset.set_editor_property(prop, value)
    except Exception as e:  # noqa: BLE001 — UE property drift is per-version
        print("[master]   set {} failed on {}: {}".format(prop, asset.get_name(), e))


def _clean(text):
    text = (text or "").strip()
    return "" if text in ("—", "-") else text


def run(dry_run=False, overwrite=False):
    print("\n=== qr_seed_master_items ===")
    def_class = unreal.load_object(None, "/Script/QRItems.QRItemDefinition")
    if def_class is None:
        print("[master] QRItemDefinition class not found — compile QRItems first.")
        return

    rows = _master_rows()
    have = _existing_definition_names()
    tools = unreal.AssetToolsHelpers.get_asset_tools()

    created = skipped = specialised = unknown = failed = 0
    for row in rows:
        item_id = row["ItemId"].strip()
        if item_id in have and not overwrite:
            skipped += 1
            continue
        if item_id.startswith(SPECIALISED_PREFIXES):
            print("[master]   {} — no asset (specialised kind), the game builds it from its row".format(item_id))
            specialised += 1
            continue

        csv_cat = (row.get("Category") or "").strip()
        rule = CATEGORY_RULES.get(csv_cat)
        if rule is None:
            print("[master]   {} — no asset for category '{}', the game builds it from its row".format(
                item_id, csv_cat))
            unknown += 1
            continue
        bucket, cat_member, mass, stack = rule
        dest_dir = "{}/{}".format(ITEMS_PKG_ROOT, bucket)
        asset_path = "{}/{}".format(dest_dir, item_id)

        if dry_run:
            print("[master]   would create {} ({})".format(asset_path, cat_member))
            created += 1
            continue

        if unreal.EditorAssetLibrary.does_asset_exist(asset_path):
            if not overwrite:
                skipped += 1
                continue
            unreal.EditorAssetLibrary.delete_asset(asset_path)
        if not unreal.EditorAssetLibrary.does_directory_exist(dest_dir):
            unreal.EditorAssetLibrary.make_directory(dest_dir)

        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", def_class)
        asset = tools.create_asset(item_id, dest_dir, def_class, factory)
        if not asset:
            print("[master]   FAILED {}".format(asset_path))
            failed += 1
            continue

        display = _clean(row.get("Item")) or item_id
        desc = _clean(row.get("Notes / Primary Use")) or display
        _set(asset, "item_id",          unreal.Name(item_id))
        _set(asset, "display_name",     unreal.Text(display))
        _set(asset, "description",      unreal.Text(desc))
        _set(asset, "category",         _category(cat_member))
        _set(asset, "mass_kg",          float(mass))
        _set(asset, "volume_liters",    float(max(mass * 0.6, 0.1)))
        _set(asset, "max_stack_size",   int(stack))
        _set(asset, "grid_footprint_w", 1 if mass < 5.0 else 2)
        _set(asset, "grid_footprint_h", 1 if mass < 5.0 else 2)
        if cat_member == "REFERENCE_COMP":
            # Reference components gate a tech node and are not used up.
            _set(asset, "unlocks_ref_component_id", unreal.Name(item_id))
            _set(asset, "is_reusable_crafting_input", True)
        if item_id in FOOD_VALUES:
            raw, cooked, water, spoil, risk, origin = FOOD_VALUES[item_id]
            # FoodStats is a struct (FQRFoodStats): edit a copy, set it back.
            try:
                stats = asset.get_editor_property("food_stats")
                stats.set_editor_property("calories_raw",        float(raw))
                stats.set_editor_property("calories_cooked",     float(cooked))
                stats.set_editor_property("water_content_ml",    float(water))
                stats.set_editor_property("spoil_rate_per_hour", float(spoil))
                stats.set_editor_property("raw_risk_chance",     float(risk))
                asset.set_editor_property("food_stats", stats)
            except Exception as e:  # noqa: BLE001
                print("[master]   food stats failed on {}: {}".format(item_id, e))
            origin_enum = getattr(unreal, "QRFoodOriginClass", None)
            _set(asset, "food_origin_class",
                 getattr(origin_enum, origin, None) if origin_enum is not None else None)
        unreal.EditorAssetLibrary.save_asset(asset_path)
        created += 1

    verb = "would create" if dry_run else "created"
    print("[master] {} {}, already had {}, specialised {}, unknown category {}, failed {} (of {} rows)".format(
        verb, created, skipped, specialised, unknown, failed, len(rows)))
    if not dry_run and created:
        print("[master] Save all (Ctrl+Shift+S) and commit the new assets under {}.".format(ITEMS_PKG_ROOT))


if __name__ == "__main__":
    run()
