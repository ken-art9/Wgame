import unreal


def asset_path(value):
    if not value:
        return "None"
    try:
        return value.get_path_name()
    except Exception:
        return str(value)


def main():
    context = unreal.EditorAssetLibrary.load_asset("/Game/Variant_TwinStick/Input/IMC_TwinStick_MouseShoot")
    if context:
        for mapping in context.get_editor_property("mappings"):
            action = mapping.get_editor_property("action")
            key = mapping.get_editor_property("key")
            unreal.log(f"InputMapping: {asset_path(action)} -> {key}")

    blueprint = unreal.EditorAssetLibrary.load_asset("/Game/Blueprint/BP_Linnai")
    generated_class = blueprint.generated_class() if blueprint else None
    default_object = unreal.get_default_object(generated_class) if generated_class else None
    if default_object:
        for property_name in ("attack_action", "ground_attack_animation", "air_attack_animation"):
            try:
                unreal.log(f"BP_Linnai {property_name}: {asset_path(default_object.get_editor_property(property_name))}")
            except Exception as exc:
                unreal.log_warning(f"Could not read {property_name}: {exc}")


if __name__ == "__main__":
    main()
