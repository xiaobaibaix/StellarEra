# 统一天体代理 BP_Celestial 实施计划

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 用一个 `BP_Celestial` 取代 `BP_PlanetProxy_U` 与 `BP_StarProxy_U`，行星还是恒星在实例上选，`UniverseMap` 里 7 个实例的数据与身份不变。

**Architecture:** 两个代理只差 `BodyChild` 一个组件，所以把恒星子组件与恒星桥并进行星那一份：桥上加逐实例的 `Kind`，组件按 `Kind` 决定子 Actor 类。关卡里的 7 个实例靠 `CoreRedirects` 把旧 Actor 类指到 `BP_Celestial_C`，包路径、Actor 名、体素存档名、烘焙缓存名都不变，不搬数据。

**Tech Stack:** UE 5.8.3 C++（模块 `StellarEraCelestial`）、蓝图资产、`CoreRedirects`、编辑器 MCP（`execute_python_code`）。

**Spec:** `docs/superpowers/specs/2026-11-30-unified-celestial-proxy-design.md`

## Global Constraints

- 在主检出 `D:/workspace/ue5/StellarEra`、分支 `master` 上做，不进 worktree。
- 引擎在本机是 `C:/Program Files/Epic Games/UE_5.8`（`CLAUDE.md` 构建命令里的 `D:/Application/...` 在本机不存在）。
- 构建前必须关编辑器；关之前先保存；结束进程前先问用户。
- 编辑器不能从后台 shell 直接拉起（会话 0，崩在 `WindowsD3D12Viewport.cpp:162`），用
  `%TEMP%\ue_mcp\launch_stellarea_editor.bat` + `schtasks /it` 启动。
- 含中文的 `.h`/`.cpp` 存 UTF-8 with BOM；注释只写为什么，单处最多 4 行。
- 桥对象必须由 `CreateDefaultSubobject` 创建，不能在实例上换桥对象（`StarBodyChildComponent.h`）。
- 测试源码按仓库规则不入库（`.gitignore` 的 `Source/**/Tests/`，提交 `885afb3`）；本计划写的测试只留本地。
- 提交只在用户发话后做，pathspec 挂在 commit 上。
- 不动 `TestMap` 与 `Content/Code/Test/` 下的测试代理；`Planet/BP_MassProxy` 被 `TestMap` 引用，不删。

## 订正（执行中实测，以此为准）

- **迁移范围是 1 个行星代理 + 3 个恒星代理，不是 4 + 3。** 文件扫描里另外 3 个引用 `BP_PlanetProxy_U` 的包是三盏
  `BP_StarLight` 自己的外部 Actor 包（挂在行星代理下）。下文所有「7 个」按「4 个」读。
- **代理上没有体素调用器组件**（实例组件只有 `MassBody`、`CosmosOrbit`、`BodyChild`，行星多一个 `SunLightDriver`）。
  `UpdateOwnerHelpers`、测试 `SwitchToStarDisablesOwnerInvokers`、Review Focus 第 1 条都不做。
- **UBT 在本机的位置**：`<UE>/Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.dll`。
- **基线的读法**：Python 没有 `export_text`，按属性名逐个读；桥上的属性要用 C++ 原名（`RadiusMeters`），
  组件上的用 snake_case（`mass_earth`）。`is_editor_property_overridden` 恒返回 DEFAULT/NOT_FOUND，比对时看值不看它。
- **编辑器启动会改写两个已入库资产**（`PC_UniverseMap_BP_VoxelPlanet3.uasset`、`DA_GeoRecipe_Archipelago.uasset`），
  与本次改动无关，不随本次改动提交。

## Review Focus

1. 恒星实例带着启用状态的体素调用器，会让恒星周围的体素区块进入渲染 → Task 1 测试 `SwitchToStarDisablesOwnerInvokers`。
2. 恒星实例的 `SunLightDriver` 在 BeginPlay 生成方向灯 → Task 1 测试 `SunLightDriverWithoutPlanetSpawnsNoLights`。
3. 编辑器里把行星切成恒星，旧行星留下的星灯没被清掉 → 同一条测试的「先清旧灯」断言。
4. 旧恒星实例的桥类已删除，数据读不出来或值丢失 → Task 1 测试 `OldClassNamesResolve` + Task 3 的基线比对。
5. PIE 里实例的 `Kind` 晚于子 Actor 创建才到位，恒星以行星身进游戏 → Task 3 的 PIE 读回。

---

### Task 0: 记录迁移前基线

**Files:**
- 产出: `Saved/CelestialMigration/baseline_before.json`（`Saved/` 不入库）

**Interfaces:**
- Produces: 7 个代理的「包路径、标签、类名、变换、各组件 `export_text`」，后续任务拿它比对。

- [ ] **Step 1: 确认编辑器与 MCP**

编辑器 PID 在会话 1，`netstat -ano | grep ":8000" | grep LISTENING` 有输出。
Run: 向 `http://127.0.0.1:8000/mcp` 发 `initialize`（协议头用服务端返回的版本）。
Expected: 拿到 `mcp-session-id`。

- [ ] **Step 2: 用 `execute_python_code` 导出基线**

脚本：遍历关卡里类名为 `BP_PlanetProxy_U_C` 与 `BP_StarProxy_U_C` 的 Actor，逐个写出包路径、`get_actor_label`、类名、`get_actor_transform`，以及 `get_components_by_class(unreal.ActorComponent)` 每个组件的 `unreal.SystemLibrary.export_text(组件, "")`，`json.dump` 到 `Saved/CelestialMigration/baseline_before.json`。传 `auto_save=False`。
Expected: 文件里 4 个行星代理、3 个恒星代理；恒星代理的 `BodyChild` 文本里能读到 `MeshScale`。

### Task 1: C++ 合并组件与桥

**Files:**
- Modify: `Source/StellarEraCelestial/Planet/Src/PlanetParamBridge.h` / `.cpp`
- Modify: `Source/StellarEraCelestial/Planet/Src/PlanetBodyChildComponent.h` / `.cpp`
- Modify: `Source/StellarEraCelestial/Planet/Src/Atmosphere/Lighting/PlanetSunLightComponent.cpp`（`RebuildSunLights`）
- Delete: `Source/StellarEraCelestial/Star/Src/StarParamBridge.h` / `.cpp`
- Delete: `Source/StellarEraCelestial/Star/Src/StarBodyChildComponent.h` / `.cpp`
- Modify: `Config/DefaultEngine.ini`（`[CoreRedirects]`）
- Test（本地，不入库）: `Source/StellarEraCelestial/Planet/Src/Tests/CelestialProxyTests.cpp`

**Interfaces:**
- Produces:
  - `enum class ECelestialBodyKind : uint8 { Planet, Star }`（`UENUM`，定义在 `PlanetParamBridge.h`）
  - `UPlanetParamBridge::Kind`、`UPlanetParamBridge::MeshScale`、`IsStar() const`
  - `UPlanetBodyChildComponent::PlanetBodyClass`、`StarBodyClass`（`TSubclassOf<AActor>`，`EditDefaultsOnly`）
  - `UPlanetBodyChildComponent::SyncBodyClass()`（`void`，可 BlueprintCallable 不必）
  - `UPlanetBodyChildComponent::UpdateOwnerHelpers()`（`void`）

- [ ] **Step 1: 写失败的测试**

文件内 `UCLASS() class AProxyTestChild : public AActor`（带一个名为 `StarMesh` 的 `UStaticMeshComponent`）与 `UCLASS() class AProxyTestOtherChild : public AActor`；匿名命名空间的辅助函数
`UPlanetBodyChildComponent* AddBodyChild(AActor* Owner)`（`NewObject` + `AddInstanceComponent` + `RegisterComponent`，Owner 先挂 `USceneComponent` 根）。
从 `GEngine->GetWorldContexts()` 取 `EWorldType::Editor` 世界 spawn。五条：

```cpp
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProxyKindTest, "StellarEra.Celestial.Proxy.KindSelectsChildClass",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
// 注册时 PlanetBodyClass=AProxyTestOtherChild → 子 Actor 是 AProxyTestOtherChild
// 把 Bridge->Kind 改成 Star、调 SyncBodyClass() → 子 Actor 变成 StarBodyClass 指定的类
// 改回 Planet 再 Sync → 又变回 PlanetBodyClass

"StellarEra.Celestial.Proxy.BridgeAppliesOnlyMatchingParams"
// Kind=Star、MeshScale=2.5：StarMesh 相对缩放 = (2.5,2.5,2.5)
// Kind=Planet 时对同一个子 Actor：RadiusMeters 等行星参数不写进去（子 Actor 不是行星，SupportsChild 为假）

"StellarEra.Celestial.Proxy.SwitchToStarDisablesOwnerInvokers"
// Owner 上挂一个 UAlwaysLocalVoxelInvokerComponent，默认 bUseForLOD/bUseForCollisions 为 true
// 切到 Star 并 UpdateOwnerHelpers → 两个开关都为 false；切回 Planet → 恢复为原型里的值

"StellarEra.Celestial.Proxy.SunLightDriverWithoutPlanetSpawnsNoLights"
// Owner 挂 UPlanetSunLightComponent（bAutoManageLights=true，StarLightClass=ADirectionalLight）
// 没有 BodyChild 时调 RebuildSunLights → 世界里 Owner 生成的方向灯数为 0
// Owner 下挂一个 AProxyTestOtherChild 的 BodyChild（不是行星）再调 → 仍为 0

"StellarEra.Celestial.Proxy.OldClassNamesResolve"
// LoadObject<UClass>(nullptr, "/Script/StellarEraCelestial.StarParamBridge")
//   == UPlanetParamBridge::StaticClass()
// LoadObject<UClass>(nullptr, "/Script/StellarEraCelestial.StarBodyChildComponent")
//   == UPlanetBodyChildComponent::StaticClass()
```

- [ ] **Step 2: 跑测试确认失败**

Run: `"C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "D:/workspace/ue5/StellarEra/StellarEra.uproject" -ExecCmds="Automation RunTests StellarEra.Celestial.Proxy" -TestExit="Automation Test Queue Empty" -unattended -nopause -nullrhi -nosplash -stdout -abslog="<临时日志>"`
Expected: 编译不过（`Kind`、`SyncBodyClass` 不存在）。此时编辑器必须已关闭。

- [ ] **Step 3: 桥：`PlanetParamBridge.h` / `.cpp`**

- 定义 `UENUM() enum class ECelestialBodyKind : uint8 { Planet UMETA(DisplayName="行星"), Star UMETA(DisplayName="恒星") };`
- `UPlanetParamBridge` 加：
  ```cpp
  UPROPERTY(EditAnywhere, Category = "Celestial")
  ECelestialBodyKind Kind = ECelestialBodyKind::Planet;
  UPROPERTY(EditAnywhere, Category = "Star", meta = (DisplayName = "MeshScale", ClampMin = "0.001", EditCondition = "Kind == ECelestialBodyKind::Star"))
  float MeshScale = 1.f;
  bool IsStar() const { return Kind == ECelestialBodyKind::Star; }
  ```
- 原有行星字段的 `meta` 各加 `EditCondition = "Kind == ECelestialBodyKind::Planet"`。
- `ApplyToChild` / `SupportsChild`：行星分支原样保留；`StarParamBridge.cpp` 的网格缩放逻辑并入同一函数的恒星分支。
- `PullFromChild` 不变。
- 删除 `Star/Src/StarParamBridge.h`、`.cpp`，并清掉对它的 include。

- [ ] **Step 4: 组件：`PlanetBodyChildComponent.h` / `.cpp`**

- 新增两个 `UPROPERTY(EditDefaultsOnly, Category = "Celestial") TSubclassOf<AActor> PlanetBodyClass; StarBodyClass;`
- `UPlanetBodyChildComponent::OnRegister()`：先把子 Actor 类设成 `Kind` 对应的类，再调 `Super::OnRegister()`（未注册时 `SetChildActorClass` 只记类、不生成）。
- `void UPlanetBodyChildComponent::SyncBodyClass()`：算出 `Kind` 对应的类；与 `GetChildActorClass()` 不同就 `SetChildActorClass`，然后 `ApplyBridgeToChild()` 末尾不再重复。
- `void UPlanetBodyChildComponent::UpdateOwnerHelpers()`：遍历 Owner 上的 `UVoxelInvokerComponent`；恒星 → `bUseForLOD = bUseForCollisions = false`；行星 → 取 `GetArchetype()` 里的值恢复。
- `CreateChildActor`：合并 `StarBodyChildComponent.cpp` 的编辑器分支（子 Actor 是恒星时，让同世界的 `UPlanetSunLightComponent` 各 `RefreshLightingNow()`），并在编辑器世界调一次 `UpdateOwnerHelpers()`。
- `ApplyBridgeToChild()` 开头调 `SyncBodyClass()`。
- 删除 `Star/Src/StarBodyChildComponent.h`、`.cpp`，并清掉对它的 include。

- [ ] **Step 5: `UPlanetSunLightComponent::RebuildSunLights()`**

在「销毁旧灯」两段之后加：`if (!GetPlanetOwner()) { return; }`。先清后判，行星切成恒星时旧灯才会被收走。

- [ ] **Step 6: 重定向**

`Config/DefaultEngine.ini` 的 `[CoreRedirects]` 追加：
```ini
+ClassRedirects=(OldName="/Script/StellarEraCelestial.StarParamBridge",NewName="/Script/StellarEraCelestial.PlanetParamBridge")
+ClassRedirects=(OldName="/Script/StellarEraCelestial.StarBodyChildComponent",NewName="/Script/StellarEraCelestial.PlanetBodyChildComponent")
```

- [ ] **Step 7: 构建并跑测试**

Run: `"<UE>/Engine/Binaries/ThirdParty/DotNet/10.0/win-x64/dotnet.exe" "<UE>/Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.dll" StellarEraEditor Win64 Development -Project="D:/workspace/ue5/StellarEra/StellarEra.uproject" -WaitMutex -FromMsBuild`（cwd 在项目外），再跑 Step 2 的命令。
Expected: `Result: Succeeded`；日志里 5 条 `... Test Completed. Result={Success}`，`grep -c "Test Completed. Result={Fail}"` 为 0。

### Task 2: 建 BP_Celestial

**Files:**
- Create: `Content/Code/Planet/BP_Celestial.uasset`

**Interfaces:**
- Consumes: Task 1 的 `PlanetBodyClass` / `StarBodyClass`。
- Produces: `/Game/Code/Planet/BP_Celestial`，组件名与 `BP_PlanetProxy_U` 逐一相同（`MassBody`、`CosmosOrbit`、`BodyChild`、`SunLightDriver`、`LODInvoker`），类默认值里 `PlanetBodyClass=BP_VoxelPlanet_C`、`StarBodyClass=BP_Star_C`。

- [ ] **Step 1: 复制资产**

用 `execute_python_code`（`auto_save=False`）：
`unreal.EditorAssetLibrary.duplicate_asset('/Game/Code/Planet/BP_PlanetProxy_U', '/Game/Code/Planet/BP_Celestial')`，
再 `BlueprintService.compile_blueprint(bp)`。

- [ ] **Step 2: 写类默认值**

`cdo = unreal.get_default_object(bp.generated_class())`；
`cdo.get_editor_property('BodyChild').set_editor_property('planet_body_class', <BP_VoxelPlanet_C>)`，`star_body_class` 同理填 `BP_Star_C`；先 `bp.modify()`。

- [ ] **Step 3: 保存并核对**

`unreal.AssetToolsHelpers.get_asset_tools().save_assets(asset_paths=['/Game/Code/Planet/BP_Celestial'])`，返回值不作数。
核对：`ls -l` 看 mtime；按字节扫 `BP_Celestial.uasset` 里有 `BP_Celestial_C`、`PlanetBodyClass`、`StarBodyClass`、`BP_Star_C`（`grep -a -c`）。

### Task 3: 迁移 UniverseMap 并删旧资产

**Files:**
- Modify: `Config/DefaultEngine.ini`（追加 Actor 类重定向）
- Delete: `Content/Code/Planet/BP_PlanetProxy_U.uasset`、`BP_StarProxy_U.uasset`、`BP_BodyProxy.uasset`、`BP_PlanetProxy.uasset`、`Content/Code/Test/BP_MassProxy.uasset`
- Modify（重存）: `Content/__ExternalActors__/Code/Maps/UniverseMap/` 下 7 个代理的包

**Interfaces:**
- Consumes: Task 0 的基线、Task 2 的 `BP_Celestial`。

- [ ] **Step 1: 加 Actor 类重定向并删旧蓝图**

`[CoreRedirects]` 追加：
```ini
+ClassRedirects=(OldName="/Game/Code/Planet/BP_PlanetProxy_U.BP_PlanetProxy_U_C",NewName="/Game/Code/Planet/BP_Celestial.BP_Celestial_C")
+ClassRedirects=(OldName="/Game/Code/Planet/BP_StarProxy_U.BP_StarProxy_U_C",NewName="/Game/Code/Planet/BP_Celestial.BP_Celestial_C")
```
编辑器关闭状态下删上面 5 个 `.uasset`（`git rm`）。删前再跑一次引用扫描：`grep -rlaF <资产名> Content Source Config`，只应命中它们自己和那 7 个外部 Actor 包。

- [ ] **Step 2: 启动编辑器，核对 7 个实例**

用 `launch_stellarea_editor.bat` 启动，等 8000 端口。
`execute_python_code`：按基线里的包路径取 Actor，断言类名都是 `BP_Celestial_C`，变换与 `CosmosOrbit` 的 `export_text` 与基线一致。
Expected: 7 个全部通过；日志里没有 `Unable to load`、`Failed to load`。

- [ ] **Step 3: 把 3 个恒星实例切到恒星**

对基线里类名为 `BP_StarProxy_U_C` 的 3 个 Actor：
`body = actor.get_component_by_class(unreal.PlanetBodyChildComponent)` → `body.get_editor_property('bridge').set_editor_property('kind', unreal.CelestialBodyKind.STAR)`，
并核对 `body.get_child_actor()` 的类是 `BP_Star_C`、`MeshScale` 与基线一致、`LODInvoker` 两个开关为 false。
注意：此时恒星的旧 `MeshScale` 若没随重定向读出来，就按基线里的值手动写回，并在交付说明里写明。

- [ ] **Step 4: 保存这 7 个包**

逐个 `actor.modify()` 后 `unreal.EditorLoadingAndSavingUtils.save_packages([actor.get_outermost()], False)`。
核对：`ls -l` 看 7 个包的 mtime 都变了；按字节扫每个包都有 `BP_Celestial_C`，`grep -a -c "BP_PlanetProxy_U\|BP_StarProxy_U"` 为 0。

- [ ] **Step 5: 重启编辑器，与基线比对**

保存 → 关编辑器 → 重开。
重跑 Task 0 Step 2 的导出到 `baseline_after.json`，与 `baseline_before.json` 逐 Actor 比对：
Expected: 变换、`MassBody`、`CosmosOrbit` 的文本完全一致；`BodyChild` 的文本只差类名与多出的 `Kind`；
行星的 `SunStars` 仍是 3 个恒星；恒星 `LODInvoker` 两个开关为 false。
日志里没有 `Illegal reference`、`Package is unloadable`、`能量漂移` 量级异常。

- [ ] **Step 6: PIE 读回**

`StartPIE`，用 `unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()` 找 `BP_Celestial_C` 的 Actor，
逐个打印 `BodyChild` 的子 Actor 类。
Expected: 4 个 `BP_VoxelPlanet_C`、3 个 `BP_Star_C`，星灯仍是每颗行星 3 盏、总数不翻倍。
再请用户在视口里看一眼 `UniverseMap`。

### Task 4: 文档与收尾

**Files:**
- Modify: `CLAUDE.md`（目录树里的 `BP_*Proxy`、`PlanetBodyChildComponent`、`ChildActorParamBridge`、`Star/Src` 三处说明）
- Modify: `Source/README.md`（`Star/Src` 与 `Common/` 两行）
- Modify: `docs/ARCHITECTURE.md`（若有提及，先 `grep -n "Proxy\|ParamBridge\|BodyChildComponent"`）
- Modify: `docs/superpowers/specs/2026-11-30-unified-celestial-proxy-design.md`（把「类型怎么存」「两件组件怎么关」两处「由实施定」改成实际做法）

- [ ] **Step 1: 改文档，`grep -rn "BP_PlanetProxy_U\|BP_StarProxy_U\|StarBodyChildComponent\|StarParamBridge" CLAUDE.md Source/README.md docs/` 为 0**

- [ ] **Step 2: 交付说明**

列出：实际删了哪些资产、3 个恒星的 `MeshScale` 是读出来的还是手写回去的、本地测试文件的位置（不入库）。
提交等用户发话；`master` 领先 `origin/master` 的推送同样等用户发话。

## 回退

所有资产都在 git 里（LFS）。任一验证不过：`git checkout -- Content/__ExternalActors__ Config` 还原关卡与配置，删掉 `BP_Celestial`，C++ 改动按文件还原。
