# 导出 UniverseMap 里天体代理实例的参数，作为迁移前后逐项比对的基线。
import json, os, unreal

OUT = os.path.join(unreal.Paths.project_saved_dir(), "Migration", "celestial-baseline.json")
BRIDGE = ["Kind", "MeshScale", "RadiusMeters", "VoxelSize", "GeoRecipe", "CacheKey", "SurfaceMaterial", "MaxLOD",
          "InvokerLODToSet", "InvokerLODRange", "AtmosphereHeightRatio", "RayleighScaleHeightRatio", "MieScaleHeightRatio",
          "AtmosphereAmbient", "SunIntensity", "DragAccelerationAtKmPerSecond", "bAtmosphereEnabled", "bCloudsEnabled",
          "CloudBaseRatio", "CloudTopRatio", "CloudCoverage", "CloudOpticalDepth", "CloudNoiseScale", "CloudDetailScale",
          "CloudDetailStrength", "CloudDriftPerSecond", "CloudBrightness", "CubeResolution", "UpdateIntervalSeconds",
          "SpaceSkyRadiance", "BrightnessScale", "bUpdateInEditorWorld"]
ORBIT = ["MassEarth", "bExertsGravity", "InitialVelocityKmPerSecond", "bReceivesForces", "bRegistersWithSimulation"]
SUN = ["bDrivesSunLights", "BaseLightIntensity", "SunFalloffReferenceDistance", "SkyFillIntensity", "SunStars",
       "StarLightClass", "bAutoManageLights"]
SPHERE = ["SphereRadius", "RelativeLocation", "RelativeRotation", "RelativeScale3D"]

def val(v):
    if isinstance(v, unreal.Object):
        return v.get_path_name()
    if isinstance(v, (list, tuple, unreal.Array)):
        return [val(x) for x in v]
    return str(v)

def read(obj, names):
    out = {}
    for n in names:
        try:
            out[n] = val(obj.get_editor_property(n))
        except Exception as e:
            out[n] = "ERR " + str(e)[:60]
    return out

def dump_actor(a):
    rec = {"name": a.get_name(), "label": a.get_actor_label(), "class": a.get_class().get_name(),
           "folder": str(a.get_folder_path()), "transform": str(a.get_actor_transform()),
           "package": a.get_outermost().get_name(), "tags": [str(t) for t in a.tags]}
    orbit = a.get_component_by_class(unreal.CosmosOrbitComponent)
    rec["orbit"] = read(orbit, ORBIT) if orbit else None
    mb = a.get_editor_property("root_component")
    rec["root"] = {"class": mb.get_class().get_name(), **read(mb, SPHERE)} if mb else None
    rec["root_mass_kg"] = mb.get_mass() if mb and hasattr(mb, "get_mass") else None
    bc = None
    for c in a.get_components_by_class(unreal.ActorComponent):
        n = c.get_class().get_name()
        if n == "PlanetBodyChildComponent":
            bc = c
        elif n == "PlanetSunLightComponent":
            rec["sun"] = read(c, SUN)
    if bc:
        b = bc.get_editor_property("Bridge")
        rec["bridge"] = read(b, BRIDGE) if b else None
        ch = bc.get_editor_property("ChildActor")
        rec["child_class"] = ch.get_class().get_name() if ch else None
    rec["attached"] = sorted(x.get_class().get_name() for x in a.get_attached_actors())
    return rec

world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
recs = [dump_actor(a) for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor)
        if a.get_class().get_name() in ("BP_Celestial_C", "BP_MassProxy_C", "BP_PlanetProxy_C", "BP_StarProxy_C")]
recs.sort(key=lambda r: r["label"])
os.makedirs(os.path.dirname(OUT), exist_ok=True)
with open(OUT, "w", encoding="utf-8") as f:
    json.dump({"map": world.get_path_name(), "actors": recs}, f, ensure_ascii=False, indent=1, sort_keys=True)
for r in recs:
    br = r.get("bridge") or {}
    errs = [k for k, v in br.items() if str(v).startswith("ERR")]
    print(r["label"], r["class"], "kind=", br.get("Kind"), "child=", r.get("child_class"), "mass=", r["orbit"] and r["orbit"]["MassEarth"],
          "clouds=", br.get("bCloudsEnabled"), "attached=", r["attached"], "bridge_errs=", errs)
print("wrote", OUT, len(recs))
