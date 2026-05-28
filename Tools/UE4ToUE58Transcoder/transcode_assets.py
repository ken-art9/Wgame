import csv
import json
import os
import traceback
from datetime import datetime

import unreal


LOG = unreal.log
WARN = unreal.log_warning
ERROR = unreal.log_error


def env_bool(name, default=False):
    value = os.environ.get(name)
    if value is None:
        return default
    return value.strip().lower() in ("1", "true", "yes", "on")


def env_list(name, default):
    value = os.environ.get(name)
    if not value:
        return list(default)
    return [item.strip() for item in value.replace(",", ";").split(";") if item.strip()]


ROOTS = env_list("UE4_TO_UE58_ROOTS", ["/Game"])
REPORT_DIR = os.environ.get("UE4_TO_UE58_REPORT_DIR") or unreal.Paths.convert_relative_path_to_full(
    unreal.Paths.project_saved_dir() + "UE4ToUE58Transcode"
)
DRY_RUN = env_bool("UE4_TO_UE58_DRY_RUN", False)
INCLUDE_MAPS = env_bool("UE4_TO_UE58_INCLUDE_MAPS", False)
SAVE_ASSETS = env_bool("UE4_TO_UE58_SAVE", True)
FIX_REDIRECTORS = env_bool("UE4_TO_UE58_FIX_REDIRECTORS", True)


def ensure_dir(path):
    if not os.path.isdir(path):
        os.makedirs(path, exist_ok=True)


def as_asset_path(asset_data):
    try:
        return str(asset_data.package_name)
    except Exception:
        return str(asset_data.object_path)


def class_name(asset_data):
    try:
        return str(asset_data.asset_class_path.asset_name)
    except Exception:
        try:
            return str(asset_data.asset_class)
        except Exception:
            return "Unknown"


def is_map_asset(asset_data):
    cls = class_name(asset_data)
    return cls in ("World", "Level")


def compile_blueprint(asset):
    if not isinstance(asset, unreal.Blueprint):
        return "not_blueprint"

    if hasattr(unreal, "BlueprintEditorLibrary"):
        unreal.BlueprintEditorLibrary.compile_blueprint(asset)
    elif hasattr(unreal, "KismetEditorUtilities"):
        unreal.KismetEditorUtilities.compile_blueprint(asset)
    else:
        return "compile_api_unavailable"

    status = getattr(asset, "status", None)
    if status is not None:
        if status == unreal.BlueprintStatus.BS_ERROR:
            return "compile_error"
        if status == unreal.BlueprintStatus.BS_DIRTY:
            return "dirty"
    return "compiled"


def touch_asset(asset):
    if hasattr(asset, "post_edit_change"):
        asset.post_edit_change()
    if hasattr(asset, "mark_package_dirty"):
        asset.mark_package_dirty()


def load_all_assets():
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    try:
        registry.search_all_assets(True)
    except TypeError:
        registry.search_all_assets()

    assets = []
    for root in ROOTS:
        root_assets = registry.get_assets_by_path(root, recursive=True, include_only_on_disk_assets=False)
        assets.extend(root_assets)

    seen = set()
    unique = []
    for asset_data in assets:
        package = as_asset_path(asset_data)
        if package in seen:
            continue
        seen.add(package)
        if not INCLUDE_MAPS and is_map_asset(asset_data):
            continue
        unique.append(asset_data)

    return unique


def save_asset(asset_path, asset):
    if DRY_RUN or not SAVE_ASSETS:
        return "skipped"
    if hasattr(unreal.EditorAssetLibrary, "save_loaded_asset"):
        if unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False):
            return "saved"
    if unreal.EditorAssetLibrary.save_asset(asset_path, only_if_is_dirty=False):
        return "saved"
    return "save_failed"


def fix_redirectors():
    if DRY_RUN or not FIX_REDIRECTORS:
        return {"attempted": False, "message": "skipped"}

    try:
        redirectors = []
        registry = unreal.AssetRegistryHelpers.get_asset_registry()
        for root in ROOTS:
            for asset_data in registry.get_assets_by_path(root, recursive=True, include_only_on_disk_assets=False):
                if class_name(asset_data) == "ObjectRedirector":
                    redirectors.append(asset_data.get_asset())

        if redirectors:
            asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
            try:
                asset_tools.fixup_referencers(
                    redirectors,
                    checkout_dialog_prompt=False,
                    fixup_mode=unreal.RedirectFixupMode.DELETE_FIXED_UP_REDIRECTORS,
                )
            except TypeError:
                asset_tools.fixup_referencers(redirectors, False)
        return {"attempted": True, "message": "fixed {0} redirectors".format(len(redirectors))}
    except Exception as exc:
        return {"attempted": True, "message": "redirector fix failed: {0}".format(exc)}


def main():
    ensure_dir(REPORT_DIR)
    stamp = datetime.now().strftime("%Y%m%d_%H%M%S")
    csv_path = os.path.join(REPORT_DIR, "asset_transcode_{0}.csv".format(stamp))
    json_path = os.path.join(REPORT_DIR, "asset_transcode_{0}.json".format(stamp))

    LOG("UE4 to UE5.8 transcode roots: {0}".format(", ".join(ROOTS)))
    LOG("Report directory: {0}".format(REPORT_DIR))
    LOG("Dry run: {0}, include maps: {1}, save assets: {2}".format(DRY_RUN, INCLUDE_MAPS, SAVE_ASSETS))

    asset_data_list = load_all_assets()
    rows = []
    totals = {
        "total": len(asset_data_list),
        "loaded": 0,
        "saved": 0,
        "failed": 0,
        "blueprints_compiled": 0,
    }

    with unreal.ScopedSlowTask(len(asset_data_list), "Transcoding UE4 assets to UE5.8") as task:
        task.make_dialog(True)
        for index, asset_data in enumerate(asset_data_list, start=1):
            asset_path = as_asset_path(asset_data)
            cls = class_name(asset_data)
            row = {
                "asset": asset_path,
                "class": cls,
                "status": "pending",
                "compile": "",
                "save": "",
                "message": "",
            }

            task.enter_progress_frame(1, "Loading {0}".format(asset_path))
            try:
                asset = unreal.EditorAssetLibrary.load_asset(asset_path)
                if not asset:
                    row["status"] = "failed"
                    row["message"] = "load_asset returned None"
                    totals["failed"] += 1
                    rows.append(row)
                    continue

                totals["loaded"] += 1
                compile_result = compile_blueprint(asset)
                row["compile"] = compile_result
                if compile_result in ("compiled", "dirty"):
                    totals["blueprints_compiled"] += 1

                if not DRY_RUN:
                    touch_asset(asset)

                save_result = save_asset(asset_path, asset)
                row["save"] = save_result
                if save_result == "saved":
                    totals["saved"] += 1

                row["status"] = "ok" if compile_result != "compile_error" and save_result != "save_failed" else "needs_attention"
            except Exception as exc:
                row["status"] = "failed"
                row["message"] = "{0}\n{1}".format(exc, traceback.format_exc())
                totals["failed"] += 1
                ERROR("Failed to transcode {0}: {1}".format(asset_path, exc))

            rows.append(row)
            if index % 50 == 0:
                LOG("Processed {0}/{1} assets".format(index, len(asset_data_list)))

    redirector_result = fix_redirectors()
    summary = {
        "timestamp": stamp,
        "roots": ROOTS,
        "dry_run": DRY_RUN,
        "include_maps": INCLUDE_MAPS,
        "save_assets": SAVE_ASSETS,
        "fix_redirectors": redirector_result,
        "totals": totals,
        "csv": csv_path,
    }

    with open(csv_path, "w", newline="", encoding="utf-8-sig") as handle:
        writer = csv.DictWriter(handle, fieldnames=["asset", "class", "status", "compile", "save", "message"])
        writer.writeheader()
        writer.writerows(rows)

    with open(json_path, "w", encoding="utf-8") as handle:
        json.dump({"summary": summary, "assets": rows}, handle, ensure_ascii=False, indent=2)

    LOG("UE4 to UE5.8 transcode completed: {0}".format(json.dumps(summary, ensure_ascii=False)))

    if totals["failed"] > 0:
        WARN("Transcode completed with {0} failed assets. See {1}".format(totals["failed"], csv_path))


main()
