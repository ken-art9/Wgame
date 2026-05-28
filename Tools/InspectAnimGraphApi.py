import unreal


def log(name, value):
    unreal.log(f"{name}: {value}")


def main():
    blueprint = unreal.EditorAssetLibrary.load_asset("/Game/Blueprint/ABP_Linnai")
    log("Blueprint class", blueprint.get_class().get_name() if blueprint else None)
    if blueprint:
        for prop in (
            "function_graphs",
            "ubergraph_pages",
            "last_edited_documents",
            "target_skeleton",
        ):
            try:
                value = blueprint.get_editor_property(prop)
                log(f"ABP property {prop}", value)
            except Exception as exc:
                log(f"ABP property {prop}", f"ERR {exc}")

    for name in (
        "BlueprintEditorLibrary",
        "KismetEditorUtilities",
        "GraphEditorSubsystem",
        "AnimationBlueprintLibrary",
        "AnimationBlueprintEditorLibrary",
        "AnimGraphNode_Slot",
        "AnimGraphNode_Root",
        "AnimGraphNode_StateMachine",
    ):
        obj = getattr(unreal, name, None)
        log(name, obj)
        if obj:
            attrs = [attr for attr in dir(obj) if "graph" in attr.lower() or "node" in attr.lower() or "blueprint" in attr.lower() or "slot" in attr.lower()]
            log(f"{name} attrs", attrs[:80])


if __name__ == "__main__":
    main()
