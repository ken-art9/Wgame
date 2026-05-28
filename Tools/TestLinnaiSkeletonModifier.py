import unreal


def log(msg):
    unreal.log("[LinnaiModifierTest] " + str(msg))


src = "/Game/Characters/Linnai/Linnai"
dst = "/Game/Characters/Linnai/Linnai_Apose_TEST"
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
editor_lib = unreal.EditorAssetLibrary

if editor_lib.does_asset_exist(dst):
    deleted = editor_lib.delete_asset(dst)
    log(f"deleted old duplicate={deleted}")

src_mesh = unreal.load_asset(src)
log(f"src_mesh={src_mesh}")
dup = asset_tools.duplicate_asset("Linnai_Apose_TEST", "/Game/Characters/Linnai", src_mesh)
log(f"duplicated={dup}")
if dup is None:
    dup = src_mesh
    log("duplicate failed; using source read-only for transform test")

mod = unreal.SkeletonModifier()
ok = mod.set_skeletal_mesh(dup)
log(f"modifier={mod}")
log(f"set_skeletal_mesh={ok} all_bones={len(mod.get_all_bone_names())}")

for bone_name in [
    "Root", "Bip001", "Bip001Pelvis", "Bip001Spine", "Bip001Spine1", "Bip001Spine2", "Bip001Neck", "Bip001Head",
    "Bip001LThigh", "Bip001LCalf", "Bip001LFoot", "Bip001RThigh", "Bip001RCalf", "Bip001RFoot",
    "Bip001LClavicle", "Bip001LUpperArm", "Bip001LForearm", "Bip001LHand",
    "Bip001RClavicle", "Bip001RUpperArm", "Bip001RForearm", "Bip001RHand",
]:
    local = mod.get_bone_transform(unreal.Name(bone_name), False)
    global_t = mod.get_bone_transform(unreal.Name(bone_name), True)
    log(f"{bone_name} local={local}")
    log(f"{bone_name} global={global_t}")

unreal.EditorAssetLibrary.save_loaded_asset(dup)
log("saved duplicate")
