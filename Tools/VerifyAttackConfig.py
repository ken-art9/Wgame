import unreal


CHARACTER_BLUEPRINT_PATHS = (
    "/Game/Blueprint/BP_Quinn",
    "/Game/Blueprint/BP_Linnai",
)
ATTACK_MONTAGE_ROW_NAME = "Attack"
GROUND_ATTACK_COMBO_STAGE_COUNT = 5
AIR_ATTACK_COMBO_STAGE_COUNT = 2


def asset_path(value):
    if not value:
        return "None"
    try:
        return value.get_path_name()
    except Exception:
        return str(value)


def row_handle_path(value):
    if not value:
        return "None"
    try:
        table = value.get_editor_property("data_table")
        row_name = value.get_editor_property("row_name")
        return f"{asset_path(table)}::{row_name}"
    except Exception:
        return asset_path(value)


def extract_row_from_result(result):
    if hasattr(result, "get_editor_property"):
        return result

    if isinstance(result, tuple):
        for value in reversed(result):
            if hasattr(value, "get_editor_property"):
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


def soft_asset_path(value):
    if not value:
        return "None"

    try:
        loaded = value.load_synchronous()
        if loaded:
            return asset_path(loaded)
    except Exception:
        pass

    return str(value)


def main():
    context = unreal.EditorAssetLibrary.load_asset("/Game/Variant_TwinStick/Input/IMC_TwinStick_MouseShoot")
    if context:
        for mapping in context.get_editor_property("mappings"):
            action = mapping.get_editor_property("action")
            key = mapping.get_editor_property("key")
            unreal.log(f"InputMapping: {asset_path(action)} -> {key}")

    table = unreal.EditorAssetLibrary.load_asset("/Game/Variant_TwinStick/Data/DT_AttackMontageConfig")
    unreal.log(f"AttackMontageTable: {asset_path(table)}")
    if table:
        try:
            for row_name in unreal.DataTableFunctionLibrary.get_data_table_row_names(table):
                unreal.log(f"AttackMontageTable row: {row_name}")
        except Exception as exc:
            unreal.log_warning(f"Could not list attack montage table rows: {exc}")

        row = get_data_table_row(table, ATTACK_MONTAGE_ROW_NAME)
        if row:
            try:
                unreal.log(f"BlendInTime: {row.get_editor_property('blend_in_time')}")
                unreal.log(f"BlendOutTime: {row.get_editor_property('blend_out_time')}")
                sequences = list(row.get_editor_property("ground_attack_sequences"))
                unreal.log(f"GroundAttackComboSlots: {len(sequences)}")
                for index in range(GROUND_ATTACK_COMBO_STAGE_COUNT):
                    value = sequences[index] if index < len(sequences) else None
                    unreal.log(f"GroundAttack{index + 1}: {soft_asset_path(value)}")
                air_sequences = list(row.get_editor_property("air_attack_sequences"))
                unreal.log(f"AirAttackComboSlots: {len(air_sequences)}")
                for index in range(AIR_ATTACK_COMBO_STAGE_COUNT):
                    value = air_sequences[index] if index < len(air_sequences) else None
                    unreal.log(f"AirAttack{index + 1}: {soft_asset_path(value)}")
            except Exception as exc:
                unreal.log_warning(f"Could not inspect attack combo slots: {exc}")
        else:
            unreal.log_warning("Could not inspect Attack row values from this Unreal Python build.")

    for blueprint_path in CHARACTER_BLUEPRINT_PATHS:
        blueprint = unreal.EditorAssetLibrary.load_asset(blueprint_path)
        generated_class = blueprint.generated_class() if blueprint else None
        default_object = unreal.get_default_object(generated_class) if generated_class else None
        if not default_object:
            unreal.log_warning(f"Could not inspect Blueprint defaults: {blueprint_path}")
            continue

        for property_name in (
            "attack_action",
            "attack_montage_config",
            "max_queued_attack_inputs",
            "block_movement_input_during_attack",
        ):
            try:
                value = default_object.get_editor_property(property_name)
                if property_name == "attack_montage_config":
                    unreal.log(f"{blueprint_path} {property_name}: {row_handle_path(value)}")
                else:
                    unreal.log(f"{blueprint_path} {property_name}: {asset_path(value)}")
            except Exception as exc:
                unreal.log_warning(f"Could not read {property_name}: {exc}")


if __name__ == "__main__":
    main()
