# 第一轮（只增删 Actor）：BP_Celestial 改名 BP_PlanetProxy，新建 BP_StarProxy，恒星实例原位替换。
import json, os, unreal

BASE = os.path.join(unreal.Paths.project_saved_dir(), "Migration", "celestial-baseline.json")
MAP_OUT = os.path.join(unreal.Paths.project_saved_dir(), "Migration", "star-replacements.json")
eal = unreal.EditorAssetLibrary
if eal.does_asset_exist("/Game/Code/Planet/BP_Celestial") and not eal.does_asset_exist("/Game/Code/Planet/BP_PlanetProxy"):
    print("rename", eal.rename_asset("/Game/Code/Planet/BP_Celestial", "/Game/Code/Planet/BP_PlanetProxy"))

if not eal.does_asset_exist("/Game/Code/Planet/BP_StarProxy"):
    f = unreal.BlueprintFactory()
    f.set_editor_property("parent_class", unreal.load_class(None, "/Script/StellarEraCosmos.StarProxyActor"))
    bp = unreal.AssetToolsHelpers.get_asset_tools().create_asset("BP_StarProxy", "/Game/Code/Planet", unreal.Blueprint, f)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
bp = unreal.load_asset("/Game/Code/Planet/BP_StarProxy")
cdo = unreal.get_default_object(bp.generated_class())
cdo.get_editor_property("MassBody").set_editor_property("sphere_radius", 69633998848.0)
bc = cdo.get_editor_property("BodyChild")
bc.set_editor_property("StarBodyClass", unreal.load_class(None, "/Game/Code/Planet/BP_Star.BP_Star_C"))
bc.set_editor_property("PlanetBodyClass", unreal.load_class(None, "/Game/Code/Planet/BP_VoxelPlanet.BP_VoxelPlanet_C"))
unreal.BlueprintEditorLibrary.compile_blueprint(bp)

base = json.load(open(BASE, encoding="utf-8"))
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
by_name = {a.get_name(): a for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor)}
mapping = json.load(open(MAP_OUT, encoding="utf-8")) if os.path.exists(MAP_OUT) else {}
for r in base["actors"]:
    if "STAR" not in r["bridge"]["Kind"] or r["name"] in mapping:
        continue
    old = by_name[r["name"]]
    new = eas.spawn_actor_from_class(bp.generated_class(), old.get_actor_location(), old.get_actor_rotation())
    new.set_actor_label(r["label"])
    new.set_editor_property("is_spatially_loaded", False)
    mapping[r["name"]] = new.get_path_name()
    print("spawned", r["label"], new.get_name())
    eas.destroy_actor(old)
json.dump(mapping, open(MAP_OUT, "w", encoding="utf-8"), indent=1)
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
print("mapping", mapping)
