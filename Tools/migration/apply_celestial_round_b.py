# 第二轮（只写属性）：按基线回填轨道 / 桥 / 光照驱动参数，恒星引用按替换表改指新实例。
import json, os, re, unreal

SAVED = unreal.Paths.project_saved_dir()
base = json.load(open(os.path.join(SAVED, "Migration", "celestial-baseline.json"), encoding="utf-8"))
mapping = json.load(open(os.path.join(SAVED, "Migration", "star-replacements.json"), encoding="utf-8"))
SKIP = {"Kind"}

def nums(s):
    return {k: float(v) for k, v in re.findall(r"(\w+): (-?[\d.eE+-]+)", s.split("{", 1)[1])}

def parse(cur, s):
    if isinstance(s, list):
        return [unreal.load_object(None, mapping.get(x.rsplit(".", 1)[-1], x)) for x in s]
    if isinstance(cur, bool): return s == "True"
    if isinstance(cur, int) and not isinstance(cur, bool): return int(s)
    if isinstance(cur, float): return float(s)
    if isinstance(cur, str): return s
    if isinstance(cur, unreal.Vector): n = nums(s); return unreal.Vector(n["x"], n["y"], n["z"])
    if isinstance(cur, unreal.LinearColor): n = nums(s); return unreal.LinearColor(r=n["r"], g=n["g"], b=n["b"], a=n["a"])
    if s == "None": return None
    if s.startswith("/"):
        return unreal.load_class(None, s) if s.endswith("_C") else unreal.load_object(None, s)
    return None

def restore(obj, rec, tag):
    n = 0
    for k, s in rec.items():
        if k in SKIP: continue
        cur = obj.get_editor_property(k)
        v = parse(cur, s)
        if v is None and s != "None":
            print("  SKIP", tag, k, s[:60]); continue
        obj.set_editor_property(k, v); n += 1
    return n

world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
by_path = {a.get_path_name(): a for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor)}
by_name = {a.get_name(): a for a in by_path.values()}
for r in base["actors"]:
    a = by_path.get(mapping[r["name"]]) if r["name"] in mapping else by_name.get(r["name"])
    a.modify()
    o = a.get_component_by_class(unreal.CosmosOrbitComponent); o.modify()
    bc = a.get_component_by_class(unreal.PlanetBodyChildComponent); b = bc.get_editor_property("Bridge"); b.modify()
    mb = a.get_editor_property("root_component"); mb.modify()
    mb.set_editor_property("sphere_radius", float(r["root"]["SphereRadius"]))
    c = restore(o, r["orbit"], "orbit") + restore(b, r["bridge"], "bridge")
    sl = a.get_component_by_class(unreal.PlanetSunLightComponent)
    if sl and r.get("sun"):
        sl.modify(); c += restore(sl, r["sun"], "sun")
    bc.apply_bridge_to_child()
    print(r["label"], a.get_class().get_name(), "restored", c)
for a in by_path.values():
    sl = a.get_component_by_class(unreal.PlanetSunLightComponent) if a.get_class().get_name() == "BP_PlanetProxy_C" else None
    if sl:
        try: sl.rebuild_sun_lights(); print("rebuilt lights:", len(a.get_attached_actors()) - 1)
        except Exception as e: print("rebuild ERR", e)
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
