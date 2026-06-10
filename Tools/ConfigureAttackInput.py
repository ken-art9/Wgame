import unreal


ATTACK_ACTION_PATH = "/Game/Variant_TwinStick/Input/Actions/IA_Action_Attack"
ATTACK_MONTAGE_TABLE_PATH = "/Game/Variant_TwinStick/Data/DT_AttackMontageConfig"
ATTACK_MONTAGE_ROW_NAME = "Attack"
GROUND_ATTACK_COMBO_STAGE_COUNT = 5
AIR_ATTACK_COMBO_STAGE_COUNT = 2
ATTACK_BLEND_TIME = 0.6
MAPPING_CONTEXT_PATHS = (
    "/Game/Variant_TwinStick/Input/IMC_TwinStick",
    "/Game/Variant_TwinStick/Input/IMC_TwinStick_MouseShoot",
)
ATTACK_MAPPING_CONTEXT_PATH = "/Game/Variant_TwinStick/Input/IMC_TwinStick_MouseShoot"
CHARACTER_BLUEPRINT_PATHS = (
    "/Game/Blueprint/BP_Quinn",
    "/Game/Blueprint/BP_Linnai",
)


def load_asset(path):
    asset = unreal.EditorAssetLibrary.load_asset(path)
    if not asset:
        raise RuntimeError(f"Could not load asset: {path}")
    return asset


def load_optional_asset(path):
    return unreal.EditorAssetLibrary.load_asset(path)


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


def get_attack_montage_row_struct():
    for path in (
        "/Script/AAA58.TwinStickAttackMontageConfigRow",
        "TwinStickAttackMontageConfigRow",
    ):
        try:
            row_struct = unreal.load_object(None, path)
            if row_struct:
                return row_struct
        except Exception:
            pass

    row_type = getattr(unreal, "TwinStickAttackMontageConfigRow", None)
    if row_type and hasattr(row_type, "static_struct"):
        return row_type.static_struct()

    return None


def create_attack_montage_table():
    table = load_optional_asset(ATTACK_MONTAGE_TABLE_PATH)
    if table:
        return table

    row_struct = get_attack_montage_row_struct()
    if not row_struct:
        raise RuntimeError(
            "Could not find TwinStickAttackMontageConfigRow. "
            "Compile the C++ module, then run this script again."
        )

    package_path, asset_name = ATTACK_MONTAGE_TABLE_PATH.rsplit("/", 1)
    unreal.EditorAssetLibrary.make_directory(package_path)

    factory = unreal.DataTableFactory()
    factory.set_editor_property("struct", row_struct)

    tools = unreal.AssetToolsHelpers.get_asset_tools()
    table = tools.create_asset(asset_name, package_path, unreal.DataTable, factory)
    if not table:
        raise RuntimeError(f"Could not create attack montage config table: {ATTACK_MONTAGE_TABLE_PATH}")

    unreal.EditorAssetLibrary.save_loaded_asset(table)
    unreal.log(f"Created attack montage config table: {ATTACK_MONTAGE_TABLE_PATH}")
    return table


def ensure_default_attack_montage_row(table):
    row_type = getattr(unreal, "TwinStickAttackMontageConfigRow", None)
    if not row_type:
        unreal.log_warning("Skipped default row creation; Python struct wrapper is unavailable.")
        return

    try:
        row_names = unreal.DataTableFunctionLibrary.get_data_table_row_names(table)
        if ATTACK_MONTAGE_ROW_NAME in [str(row_name) for row_name in row_names]:
            ensure_existing_attack_montage_row(table)
            return
    except Exception:
        pass

    row = row_type()
    normalize_ground_attack_sequences(row)
    normalize_air_attack_sequences(row)
    row.set_editor_property("slot_name", "DefaultSlot")
    row.set_editor_property("blend_in_time", ATTACK_BLEND_TIME)
    row.set_editor_property("blend_out_time", ATTACK_BLEND_TIME)
    row.set_editor_property("play_rate", 1.0)
    row.set_editor_property("loop_count", 1)

    try:
        unreal.DataTableFunctionLibrary.add_data_table_row(table, ATTACK_MONTAGE_ROW_NAME, row)
        mark_asset_changed(table)
        unreal.EditorAssetLibrary.save_loaded_asset(table, False)
        unreal.log(f"Added empty default row '{ATTACK_MONTAGE_ROW_NAME}' to {ATTACK_MONTAGE_TABLE_PATH}")
    except Exception as exc:
        unreal.log_warning(f"Skipped default row creation for attack montage table: {exc}")


def extract_row_from_result(result):
    if hasattr(result, "set_editor_property"):
        return result

    if isinstance(result, tuple):
        for value in reversed(result):
            if hasattr(value, "set_editor_property"):
                return value

    return None


def get_data_table_row(table, row_name):
    for method_name in ("get_data_table_row_from_name", "get_data_table_row"):
        method = getattr(unreal.DataTableFunctionLibrary, method_name, None)
        if not method:
            continue

        try:
            row = extract_row_from_result(method(table, row_name))
            if row:
                return row
        except Exception:
            pass

    return None


def normalize_ground_attack_sequences(row):
    try:
        sequences = list(row.get_editor_property("ground_attack_sequences"))
    except Exception:
        return False

    original_count = len(sequences)
    if original_count < GROUND_ATTACK_COMBO_STAGE_COUNT:
        sequences.extend(make_empty_attack_sequence_ref() for _ in range(GROUND_ATTACK_COMBO_STAGE_COUNT - original_count))
    elif original_count > GROUND_ATTACK_COMBO_STAGE_COUNT:
        sequences = sequences[:GROUND_ATTACK_COMBO_STAGE_COUNT]

    if len(sequences) == original_count:
        return False

    try:
        row.set_editor_property("ground_attack_sequences", sequences)
        return True
    except Exception as exc:
        unreal.log_warning(f"Could not normalize ground attack combo sequence slots: {exc}")
        return False


def normalize_air_attack_sequences(row):
    try:
        sequences = list(row.get_editor_property("air_attack_sequences"))
    except Exception:
        return False

    original_count = len(sequences)
    if original_count < AIR_ATTACK_COMBO_STAGE_COUNT:
        sequences.extend(make_empty_attack_sequence_ref() for _ in range(AIR_ATTACK_COMBO_STAGE_COUNT - original_count))
    elif original_count > AIR_ATTACK_COMBO_STAGE_COUNT:
        sequences = sequences[:AIR_ATTACK_COMBO_STAGE_COUNT]

    if len(sequences) == original_count:
        return False

    try:
        row.set_editor_property("air_attack_sequences", sequences)
        return True
    except Exception as exc:
        unreal.log_warning(f"Could not normalize air attack combo sequence slots: {exc}")
        return False


def set_row_property_if_changed(row, property_name, value):
    try:
        current_value = row.get_editor_property(property_name)
    except Exception:
        current_value = None

    if isinstance(value, float):
        try:
            if abs(float(current_value) - value) <= 0.0001:
                return False
        except Exception:
            pass
    elif current_value == value:
        return False

    try:
        row.set_editor_property(property_name, value)
        return True
    except Exception as exc:
        unreal.log_warning(f"Could not set {property_name}: {exc}")
        return False


def normalize_attack_montage_row(row):
    changed = normalize_ground_attack_sequences(row)
    changed = normalize_air_attack_sequences(row) or changed
    changed = set_row_property_if_changed(row, "blend_in_time", ATTACK_BLEND_TIME) or changed
    changed = set_row_property_if_changed(row, "blend_out_time", ATTACK_BLEND_TIME) or changed
    return changed


def make_empty_attack_sequence_ref():
    try:
        return unreal.SoftObjectPath()
    except Exception:
        return None


def ensure_existing_attack_montage_row(table):
    row = get_data_table_row(table, ATTACK_MONTAGE_ROW_NAME)
    if not row:
        unreal.log_warning(
            "Attack montage row already exists, but this Unreal Python build could not read it for normalization. "
            f"Ensure '{ATTACK_MONTAGE_ROW_NAME}' has {GROUND_ATTACK_COMBO_STAGE_COUNT} ground_attack_sequences "
            f"and {AIR_ATTACK_COMBO_STAGE_COUNT} air_attack_sequences entries."
        )
        return

    if not normalize_attack_montage_row(row):
        return

    try:
        unreal.DataTableFunctionLibrary.add_data_table_row(table, ATTACK_MONTAGE_ROW_NAME, row)
        mark_asset_changed(table)
        unreal.EditorAssetLibrary.save_loaded_asset(table, False)
        unreal.log(
            f"Normalized '{ATTACK_MONTAGE_ROW_NAME}' to {GROUND_ATTACK_COMBO_STAGE_COUNT} ground and "
            f"{AIR_ATTACK_COMBO_STAGE_COUNT} air attack combo sequence slots."
        )
    except Exception as exc:
        unreal.log_warning(f"Could not update existing attack montage row combo slots: {exc}")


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


def make_attack_montage_row_handle(table):
    row_handle = unreal.DataTableRowHandle()
    row_handle.set_editor_property("data_table", table)
    row_handle.set_editor_property("row_name", ATTACK_MONTAGE_ROW_NAME)
    return row_handle


def set_blueprint_attack_defaults(action, table):
    row_handle = make_attack_montage_row_handle(table)

    for blueprint_path in CHARACTER_BLUEPRINT_PATHS:
        blueprint = unreal.EditorAssetLibrary.load_asset(blueprint_path)
        if not blueprint:
            unreal.log_warning(f"Skipped Blueprint default update; asset not found: {blueprint_path}")
            continue

        generated_class = blueprint.generated_class()
        if not generated_class:
            unreal.log_warning(f"Skipped Blueprint default update; generated class unavailable: {blueprint_path}")
            continue

        default_object = unreal.get_default_object(generated_class)
        try:
            mark_asset_changed(blueprint)
            mark_asset_changed(default_object)
            default_object.set_editor_property("attack_action", action)
            default_object.set_editor_property("attack_montage_config", row_handle)
            try:
                default_object.set_editor_property("max_queued_attack_inputs", 1)
                default_object.set_editor_property("block_movement_input_during_attack", True)
            except Exception as exc:
                unreal.log_warning(f"Skipped combo input defaults on {blueprint_path}: {exc}")
            mark_asset_changed(default_object)
            mark_asset_changed(blueprint)
            try:
                unreal.KismetCompilerLibrary.compile_blueprint(blueprint)
            except Exception:
                pass
            unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)
            unreal.log(f"Assigned attack defaults on {blueprint_path}")
        except Exception as exc:
            unreal.log_warning(f"Skipped Blueprint default update for attack defaults on {blueprint_path}: {exc}")


def main():
    action = create_attack_action()
    remove_existing_left_mouse_mappings(action)
    ensure_left_mouse_mapping(action)
    table = create_attack_montage_table()
    ensure_default_attack_montage_row(table)
    set_blueprint_attack_defaults(action, table)


if __name__ == "__main__":
    main()
