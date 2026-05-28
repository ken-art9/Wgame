import unreal


def log(msg):
    unreal.log("[LinnaiPoseInspect] " + str(msg))


mesh_path = "/Game/Characters/Linnai/Linnai"
skel_path = "/Game/Characters/Linnai/Linnai_Skel"

mesh = unreal.load_asset(mesh_path)
skel = unreal.load_asset(skel_path)
log(f"mesh={mesh} class={mesh.get_class().get_name() if mesh else None}")
log(f"skeleton={skel} class={skel.get_class().get_name() if skel else None}")

for obj, name in [(mesh, "mesh"), (skel, "skeleton")]:
    if not obj:
        continue
    props = sorted([p for p in dir(obj) if "pose" in p.lower() or "bone" in p.lower() or "ref" in p.lower()])
    log(f"{name} pose/bone/ref methods: {props[:160]}")

if mesh:
    try:
        bone_names = mesh.get_editor_property("ref_skeleton").get_raw_ref_bone_names()
        log(f"ref_skeleton raw bone count={len(bone_names)} first={bone_names[:40]}")
    except Exception as exc:
        log(f"ref_skeleton direct read failed: {exc}")

    for attr in ["skeleton", "preview_pose_asset", "positive_bounds_extension", "negative_bounds_extension"]:
        try:
            log(f"mesh prop {attr}: {mesh.get_editor_property(attr)}")
        except Exception as exc:
            log(f"mesh prop {attr} failed: {exc}")
    try:
        import_data = mesh.get_editor_property("asset_import_data")
        log(f"asset_import_data={import_data}")
        if import_data:
            log(f"source_files={import_data.get_first_filename()}")
    except Exception as exc:
        log(f"asset_import_data failed: {exc}")

if skel:
    try:
        ref_pose = skel.get_reference_pose()
        log(f"reference pose type={type(ref_pose)} dir pose/bone/transform={sorted([p for p in dir(ref_pose) if 'pose' in p.lower() or 'bone' in p.lower() or 'transform' in p.lower()])[:200]}")
        names = ref_pose.get_bone_names()
        log(f"skeleton reference pose bone count={len(names)} first={names[:40]}")
        interesting = [str(n) for n in names if any(s in str(n).lower() for s in ["clavicle", "upperarm", "forearm", "hand", "arm", "shoulder"])]
        log(f"arm-like bones={interesting[:120]}")
        for bone_name in interesting[:40]:
            try:
                transform = ref_pose.get_bone_pose(unreal.Name(bone_name), unreal.AnimPoseSpaces.LOCAL)
            except Exception:
                try:
                    transform = ref_pose.get_ref_bone_pose(unreal.Name(bone_name))
                except Exception as exc:
                    transform = f"failed: {exc}"
            log(f"ref {bone_name}: {transform}")
    except Exception as exc:
        log(f"skeleton get_reference_pose failed: {exc}")

    try:
        log(f"skeleton virtual bones: {skel.get_virtual_bones()}")
    except Exception as exc:
        log(f"skeleton virtual bones failed: {exc}")

classes = [
    "AnimationBlueprintLibrary",
    "AnimationLibrary",
    "PoseAsset",
    "AnimSequence",
    "AnimSequenceFactory",
    "SkeletalMeshEditorSubsystem",
    "SkeletonModifier",
    "IKRetargeter",
]
for class_name in classes:
    obj = getattr(unreal, class_name, None)
    log(f"unreal.{class_name}={obj}")
    if obj:
        log(f"{class_name} members={sorted([p for p in dir(obj) if 'pose' in p.lower() or 'bone' in p.lower() or 'transform' in p.lower() or 'asset' in p.lower()])[:180]}")

try:
    import inspect
    for fn in [
        unreal.SkeletonModifier,
        unreal.SkeletonModifier.set_bone_transform,
        unreal.SkeletonModifier.get_bone_transform,
        unreal.SkeletonModifier.set_bones_transforms,
        unreal.SkeletonModifier.add_bone,
    ]:
        try:
            log(f"signature {fn}: {inspect.signature(fn)}")
        except Exception as exc:
            log(f"signature failed {fn}: {exc}")
        try:
            log(f"doc {fn}: {getattr(fn, '__doc__', None)}")
        except Exception as exc:
            log(f"doc failed {fn}: {exc}")
except Exception as exc:
    log(f"inspect module failed: {exc}")
