import sys

import unreal


DESTINATION_PATH = "/Game/Blueprint"
CHARACTER_BLUEPRINT_PATH = "/Game/Blueprint/BP_LinnaiCharacter"
ANIM_BLUEPRINT_NAME = "ABP_Linnai"
ANIM_BLUEPRINT_PATH = f"{DESTINATION_PATH}/{ANIM_BLUEPRINT_NAME}"
LINNAI_SKELETON_PATH = "/Game/Characters/Linnai/Linnai_Skel.Linnai_Skel"
LINNAI_MESH_PATH = "/Game/Characters/Linnai/Linnai.Linnai"


def log(message):
    unreal.log(f"[CreateLinnaiBlueprintAssets] {message}")
    print(message)


def fail(message):
    unreal.log_error(f"[CreateLinnaiBlueprintAssets] {message}")
    print(f"ERROR: {message}")
    raise RuntimeError(message)


def set_property_if_available(obj, property_name, value):
    try:
        obj.set_editor_property(property_name, value)
        return True
    except Exception:
        return False


def compile_blueprint(blueprint):
    try:
        unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
        return
    except Exception:
        pass

    try:
        unreal.KismetEditorUtilities.compile_blueprint(blueprint)
    except Exception as exc:
        log(f"Compile skipped for {blueprint.get_path_name()}: {exc}")


def create_character_blueprint_if_missing(asset_tools):
    existing = unreal.EditorAssetLibrary.load_asset(CHARACTER_BLUEPRINT_PATH)
    if existing:
        log(f"Character Blueprint already exists: {existing.get_path_name()}")
        return existing

    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", unreal.Character)
    created = asset_tools.create_asset(
        "BP_LinnaiCharacter",
        DESTINATION_PATH,
        unreal.Blueprint,
        factory,
    )
    if not created:
        fail(f"Failed to create {CHARACTER_BLUEPRINT_PATH}")

    compile_blueprint(created)
    unreal.EditorAssetLibrary.save_loaded_asset(created)
    log(f"Created Character Blueprint: {created.get_path_name()}")
    return created


def create_anim_blueprint_if_missing(asset_tools, skeleton, mesh):
    existing = unreal.EditorAssetLibrary.load_asset(ANIM_BLUEPRINT_PATH)
    if existing:
        log(f"Animation Blueprint already exists: {existing.get_path_name()}")
        return existing

    if not hasattr(unreal, "AnimBlueprintFactory"):
        fail("unreal.AnimBlueprintFactory is not available in this editor build.")

    factory = unreal.AnimBlueprintFactory()
    if not set_property_if_available(factory, "target_skeleton", skeleton):
        fail("AnimBlueprintFactory.target_skeleton is not available.")

    set_property_if_available(factory, "preview_skeletal_mesh", mesh)
    set_property_if_available(factory, "parent_class", unreal.AnimInstance)

    created = asset_tools.create_asset(
        ANIM_BLUEPRINT_NAME,
        DESTINATION_PATH,
        unreal.AnimBlueprint,
        factory,
    )
    if not created:
        fail(f"Failed to create {ANIM_BLUEPRINT_PATH}")

    compile_blueprint(created)
    unreal.EditorAssetLibrary.save_loaded_asset(created)
    log(f"Created Animation Blueprint: {created.get_path_name()}")
    return created


def main():
    unreal.EditorAssetLibrary.make_directory(DESTINATION_PATH)

    skeleton = unreal.EditorAssetLibrary.load_asset(LINNAI_SKELETON_PATH)
    if not skeleton:
        fail(f"Could not load skeleton: {LINNAI_SKELETON_PATH}")

    mesh = unreal.EditorAssetLibrary.load_asset(LINNAI_MESH_PATH)
    if not mesh:
        fail(f"Could not load skeletal mesh: {LINNAI_MESH_PATH}")

    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    character_bp = create_character_blueprint_if_missing(asset_tools)
    anim_bp = create_anim_blueprint_if_missing(asset_tools, skeleton, mesh)

    log("Done.")
    log(f"Character Blueprint: {character_bp.get_path_name()}")
    log(f"Animation Blueprint: {anim_bp.get_path_name()}")


if __name__ == "__main__":
    try:
        main()
    except Exception as exc:
        fail(str(exc))
        sys.exit(1)
