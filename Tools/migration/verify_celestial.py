# 迁移后逐项比对：实例参数必须与 celestial-baseline.json 一致（恒星按替换表找新实例、按 label 对应）。
import json, os, re, unreal

SAVED = unreal.Paths.project_saved_dir()
base = json.load(open(os.path.join(SAVED, "Migration", "celestial-baseline.json"), encoding="utf-8"))
BRIDGE = list(base["actors"][0]["bridge"].keys())
ORBIT = list(base["actors"][0]["orbit"].keys())
EXPECT_CLASS = lambda r: "BP_StarProxy_C" if "STAR" in r["bridge"]["Kind"] else "BP_PlanetProxy_C"

def norm(s):
    s = re.sub(r"\(0x[0-9A-Fa-f]+\)", "", str(s))
    s = re.sub(r"UAID_[0-9A-F]+_\d+", "UAID", s)
    return s

def val(v):
    if isinstance(v, unreal.Object): return v.get_path_name()
    if isinstance(v, (list, tuple, unreal.Array)): return [val(x) for x in v]
    return str(v)

world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
by_label = {}
for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
    if a.get_class().get_name() in ("BP_StarProxy_C", "BP_PlanetProxy_C", "BP_Celestial_C"):
        by_label.setdefault(a.get_actor_label(), []).append(a)
mismatch = 0
for r in base["actors"]:
    hits = by_label.get(r["label"], [])
    if len(hits) != 1:
        print("MISSING/DUP", r["label"], len(hits)); mismatch += 1; continue
    a = hits[0]
    def cmp(tag, want, got):
        global mismatch
        if norm(want) != norm(got):
            mismatch += 1; print("DIFF", r["label"], tag, "want=", str(want)[:80], "got=", str(got)[:80])
    cmp("class", EXPECT_CLASS(r), a.get_class().get_name())
    cmp("location", r["transform"].split("translation:")[1].split("}")[0], str(a.get_actor_transform()).split("translation:")[1].split("}")[0])
    o = a.get_component_by_class(unreal.CosmosOrbitComponent)
    for k in ORBIT: cmp("orbit." + k, r["orbit"][k], val(o.get_editor_property(k)))
    b = a.get_component_by_class(unreal.PlanetBodyChildComponent).get_editor_property("Bridge")
    for k in BRIDGE: cmp("bridge." + k, r["bridge"][k], val(b.get_editor_property(k)))
    cmp("radius", r["root"]["SphereRadius"], str(a.get_editor_property("root_component").get_editor_property("sphere_radius")))
    ch = a.get_component_by_class(unreal.PlanetBodyChildComponent).get_editor_property("ChildActor")
    cmp("child", r["child_class"], ch.get_class().get_name() if ch else None)
    sl = a.get_component_by_class(unreal.PlanetSunLightComponent)
    if "PLANET" in r["bridge"]["Kind"]:
        for k, want in r["sun"].items():
            got = val(sl.get_editor_property(k))
            if k == "SunStars":
                want = sorted(norm(x) for x in want); got = sorted(norm(x) for x in got)
                want = [x.replace("BP_StarProxy_U_C", "BP_StarProxy_C") for x in want]
            cmp("sun." + k, want, got)
        cmp("lights", 3, sum(1 for x in a.get_attached_actors() if x.get_class().get_name() == "BP_StarLight_C"))
    elif sl:
        mismatch += 1; print("DIFF", r["label"], "star proxy has SunLightDriver")
print("mismatch=%d actors=%d" % (mismatch, len(base["actors"])))
