import unreal


ATTACK_ACTION_PATH = "/Game/Variant_TwinStick/Input/Actions/IA_Action_Attack"
GROUND_ATTACK_ANIMATION_PATH = "/Game/Characters/Linnai/Anim/CommonAnim/AM_Attack01"
AIR_ATTACK_ANIMATION_PATH = "/Game/Characters/Linnai/Anim/CommonAnim/AM_AirAttack_Start"
MAPPING_CONTEXT_PATHS = (
    "/Game/Variant_TwinStick/Input/IMC_TwinStick",
    "/Game/Variant_TwinStick/Input/IMC_TwinStick_MouseShoot",
)
ATTACK_MAPPING_CONTEXT_PATH = "/Game/Variant_TwinStick/Input/IMC_TwinStick_MouseShoot"
LINNAI_BLUEPRINT_PATH = "/Game/Blueprint/BP_Linnai"


def load_asset(path):
    asset = unreal.EditorAssetLibrary.load_asset(path)
    if not asset:
        raise RuntimeError(f"Could not load asset: {path}")
    return asset


def create_attack_action():
    asset = unreal.EditorAssetLibrary.load_asset(ATTACK_ACTION_PATH)
    if asset:
        return asset

    tools = unreal.AssetToolsHelpers.get_asset_tools()
    package_path, asset_name = ATTACK_ACTION_PATH.rsplit("/", 1)
    asset = tools.create_asset(
        asset_name,
        package_path,
        unreal.InputAction,
        None,
    )
    if not asset:
        raise RuntimeError(f"Could not create asset: {ATTACK_ACTION_PATH}")

    asset.set_editor_property("value_type", unreal.InputActionValueType.BOOLEAN)
    unreal.EditorAssetLibrary.save_loaded_asset(asset)
    unreal.log(f"Created attack input action: {ATTACK_ACTION_PATH}")
    return asset


def mapping_uses_action(mapping, action):
    try:
        return mapping.get_editor_property("action") == action
    except Exception:
        return False


def mapping_uses_key(mapping, key_name):
    try:
        key = mapping.get_editor_property("key")
        return key_name in str(key) or getattr(key, "key_name", None) == key_name
    except Exception:
        return False


def make_key(key_name):
    key = unreal.Key()
    key.set_editor_property("key_name", key_name)
    return key


def mapping_action(mapping):
    try:
        return mapping.get_editor_property("action")
    except Exception:
        return None


def mark_asset_changed(asset):
    try:
        asset.modify()
    except Exception:
        pass

    try:
        asset.post_edit_change()
    except Exception:
        pass

    try:
        asset.mark_package_dirty()
    except Exception:
        pass


def remove_existing_left_mouse_mappings(action):
    left_mouse_key = make_key("LeftMouseButton")

    for path in MAPPING_CONTEXT_PATHS:
        context = load_asset(path)
        removed = 0

        for mapping in list(context.get_editor_property("mappings")):
            existing_action = mapping_action(mapping)
            if existing_action and existing_action != action and mapping_uses_key(mapping, "LeftMouseButton"):
                mark_asset_changed(context)
                context.unmap_key(existing_action, left_mouse_key)
                removed += 1

        if removed:
            mark_asset_changed(context)
            unreal.EditorAssetLibrary.save_loaded_asset(context, False)
            unreal.log(f"Removed {removed} existing LeftMouseButton mapping(s) from {path}")


def ensure_left_mouse_mapping(action):
    context = load_asset(ATTACK_MAPPING_CONTEXT_PATH)
    mappings = list(context.get_editor_property("mappings"))
    left_mouse_name = "LeftMouseButton"

    for mapping in mappings:
        if mapping_uses_action(mapping, action) and mapping_uses_key(mapping, left_mouse_name):
            unreal.log("Attack input mapping already exists.")
            return context

    mark_asset_changed(context)
    context.map_key(action, make_key(left_mouse_name))
    mark_asset_changed(context)
    unreal.EditorAssetLibrary.save_loaded_asset(context, False)
    unreal.log(f"Mapped {ATTACK_ACTION_PATH} to {left_mouse_name} in {ATTACK_MAPPING_CONTEXT_PATH}")
    return context


def set_blueprint_attack_action(action):
    blueprint = unreal.EditorAssetLibrary.load_asset(LINNAI_BLUEPRINT_PATH)
    if not blueprint:
        unreal.log_warning(f"Skipped Blueprint default update; asset not found: {LINNAI_BLUEPRINT_PATH}")
        return

    generated_class = blueprint.generated_class()
    if not generated_class:
        unreal.log_warning(f"Skipped Blueprint default update; generated class unavailable: {LINNAI_BLUEPRINT_PATH}")
        return

    default_object = unreal.get_default_object(generated_class)
    try:
        mark_asset_changed(blueprint)
        mark_asset_changed(default_object)
        default_object.set_editor_property("attack_action", action)
        default_object.set_editor_property("ground_attack_animation", load_asset(GROUND_ATTACK_ANIMATION_PATH))
        default_object.set_editor_property("air_attack_animation", load_asset(AIR_ATTACK_ANIMATION_PATH))
        mark_asset_changed(default_object)
        mark_asset_changed(blueprint)
        try:
            unreal.KismetCompilerLibrary.compile_blueprint(blueprint)
        except Exception:
            pass
        unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)
        unreal.log(f"Assigned attack defaults on {LINNAI_BLUEPRINT_PATH}")
    except Exception as exc:
        unreal.log_warning(f"Skipped Blueprint default update for attack defaults: {exc}")


def main():
    action = create_attack_action()
    remove_existing_left_mouse_mappings(action)
    ensure_left_mouse_mapping(action)
    set_blueprint_attack_action(action)


if __name__ == "__main__":
    main()
