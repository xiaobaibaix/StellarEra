# N 体物理体继承体系 + 飞船落地弹飞 实施计划

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 天体/陨石共用 `ACosmosPhysicsActor` 基类，恒星/行星代理拆成两个子类，飞船常开刚体并与天体走同一受力路径，然后取证修掉落地弹飞。

**Architecture:** 新 Actor 类全部放 `StellarEraCosmos`（只有它能同时引用 Cosmos 与 Celestial 类型，先例 `AStarBodyActor`）。Celestial 侧只给 `UPlanetBodyChildComponent` 加「锁定类型」能力。子系统删掉飞船 1× 切刚体的分支，飞船注册时与天体一样 `BindPhysicsBody`。

**Tech Stack:** UE 5.8 C++，Chaos 刚体，UE Automation Test，编辑器 Python（MCP `execute_python_code`）。

**Spec:** `docs/superpowers/specs/2026-12-01-cosmos-physics-body-hierarchy-design.md`

## Global Constraints

- `Celestial` 不依赖 `Cosmos`；Cosmos 头文件只前置声明 Celestial 类型，完整 include 只在 `.cpp`。
- 骨架组件（刚体根、`CosmosOrbit`、`BodyChild`、`SunLightDriver`）由 C++ 构造函数 `CreateDefaultSubobject` 创建，组件名驼峰：`MassBody`、`CosmosOrbit`、`BodyChild`、`SunLightDriver`。
- `[CoreRedirects]` 只增不删。
- 改 `StellarEraCelestial` 不用 Live Coding：关编辑器（先存盘、先问用户）后全量构建：
  `"C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/ThirdParty/DotNet/10.0/win-x64/dotnet.exe" "C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.dll" StellarEraEditor Win64 Development -Project="D:/workspace/ue5/StellarEra/StellarEra.uproject" -WaitMutex -FromMsBuild`（cwd 在项目外）。
- 测试：`"C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "D:/workspace/ue5/StellarEra/StellarEra.uproject" -ExecCmds="Automation RunTests <前缀>" -TestExit="Automation Test Queue Empty" -unattended -nopause -nullrhi -nosplash -stdout -abslog="<临时日志>"`，判据 `Result={Success}` 且无 `Result={Fail}`。
- 含中文源文件存 UTF-8 with BOM；注释只写「为什么」，单处 ≤4 行。
- 提交一律 `git commit -m "…" -- <显式路径>`，提交后核对 `git show --numstat --format="" HEAD | wc -l`。
- 引力下限默认 `GravitySourceMinMassEarth = 1e-6`（M⊕）。

## Review Focus

1. PIE 里桥参数（云开关等）仍要生效 —— 改父类后 `CreateChildActor` 末尾的补写（未提交的云修复）不能丢；Task 3 测试覆盖。
2. 恒星替换后星灯、星图焦点等对旧 Actor 的引用断掉 —— Task 5 迁移后 PIE 里 `BP_StarLight` 数量与方向与迁移前一致。
3. 质量恰好等于阈值的物体 —— 按「≥ 阈值才产生引力」处理；Task 1 测试覆盖边界。
4. 飞船网格没有 Simple Collision 时开不了刚体 —— `BindPhysicsBody` 退回求解器积分并报 Warning，不崩；Task 4 测试覆盖。
5. 轨迹预测与星图把「是否引力源」当成 `bExertsGravity` 直接读 —— 必须改走同一判定函数，否则飞船轨迹预测把行星当测试粒子；Task 1 统一。

---

### Task 1: 引力下限

**Files:**
- Modify: `Source/StellarEraCosmos/Src/CosmosOrbitComponent.h/.cpp`、`Source/StellarEraCosmos/Src/CosmosSimulationSubsystem.h/.cpp`（`AddBodyToSimulator` 里 `bTestParticle` 那行）、`Source/StellarEraCosmos/Src/Trajectory/CosmosTrajectoryComponent.cpp`（6 处 `bExertsGravity`）、`Source/StellarEraUI/Src/StarMapUISystem.cpp:41`
- Create: `Source/StellarEraCosmos/Src/Tests/CosmosGravityFloorTests.cpp`

**Interfaces:**
- Produces: `bool UCosmosOrbitComponent::IsGravitySource() const` —— `bExertsGravity && MassEarth >= GetDefault<UCosmosSimulationSubsystem>()->GravitySourceMinMassEarth`；`static bool UCosmosOrbitComponent::IsGravitySourceMass(double MassEarth, bool bExertsGravity, double MinMassEarth)`（纯函数，供测试）。
- Produces: `UPROPERTY(Config, EditAnywhere, Category="Cosmos|Physics") double GravitySourceMinMassEarth = 1e-6;`

- [ ] **Step 1: 写测试** `StellarEra.Cosmos.GravityFloor.Threshold`：`IsGravitySourceMass(1e-6,true,1e-6)==true`、`(9.9e-7,true,1e-6)==false`、`(1.0,false,1e-6)==false`、`(5e-20,true,1e-6)==false`（飞船 300 t）。
- [ ] **Step 2: 构建，确认编译失败**（函数不存在）。
- [ ] **Step 3: 实现** 两个函数与 Config；`AddBodyToSimulator`、轨迹组件 6 处、星图 `BuildBodyInfo` 全部改调 `IsGravitySource()`。`grep -n "bExertsGravity" Source` 结果只剩声明、`IsGravitySource` 实现、序列化相关。
- [ ] **Step 4: 构建并跑** `StellarEra.Cosmos` → 全部 Success。
- [ ] **Step 5: 提交** `feat(宇宙): 质量低于下限的天体自动成为测试粒子`。

### Task 2: `ACosmosPhysicsActor` 基类

**Files:**
- Create: `Source/StellarEraCosmos/Src/CosmosPhysicsActor.h/.cpp`、`Source/StellarEraCosmos/Src/Tests/CosmosPhysicsActorTests.cpp`

**Interfaces:**
- Produces: `UCLASS() class STELLARERACOSMOS_API ACosmosPhysicsActor : public AActor`，成员 `TObjectPtr<USphereComponent> MassBody`（根）、`TObjectPtr<UCosmosOrbitComponent> CosmosOrbit`，均 `VisibleAnywhere, BlueprintReadOnly, Category="Cosmos|Body"`。构造：`MassBody` 模拟物理、`SetEnableGravity(false)`、`SetLinearDamping(0)`、`SetAngularDamping(0)`、碰撞 `QueryAndPhysics`；`PrimaryActorTick.bCanEverTick = false`。

- [ ] **Step 1: 写测试** `StellarEra.Cosmos.PhysicsActor.RootContract`：CDO 的 `GetRootComponent()==MassBody`，`MassBody->BodyInstance.bSimulatePhysics`、`!BodyInstance.bEnableGravity`、`GetLinearDamping()==0`，`FindComponentByClass<UCosmosOrbitComponent>()==CosmosOrbit`。
- [ ] **Step 2: 构建确认失败。**
- [ ] **Step 3: 实现。**
- [ ] **Step 4: 构建并跑** `StellarEra.Cosmos.PhysicsActor` → Success。
- [ ] **Step 5: 提交** `feat(宇宙): N 体物理体基类 ACosmosPhysicsActor`。

### Task 3: 天体代理两个子类 + 子 Actor 类型锁定

**Files:**
- Modify: `Source/StellarEraCelestial/Planet/Src/PlanetBodyChildComponent.h/.cpp`（含工作区里未提交的 `CreateChildActor` 末尾补写，一并提交）
- Create: `Source/StellarEraCosmos/Src/CelestialProxyActor.h/.cpp`（三个类放一起：抽象基 + 两个子类）
- Modify: `Source/StellarEraCelestial/Planet/Src/Tests/CelestialProxyTests.cpp`（`KindSelectsChildClass` 改测锁定）
- Create: `Source/StellarEraCosmos/Src/Tests/CelestialProxyActorTests.cpp`

**Interfaces:**
- Produces（Celestial）：`void UPlanetBodyChildComponent::LockKind(ECelestialBodyKind Kind)` —— 记 `bKindLocked/LockedKind`（`UPROPERTY()` 非编辑），并写进 `Bridge->Kind`；`OnRegister` 与 `SyncBodyClass` 在锁定时先把 `Bridge->Kind` 改回 `LockedKind` 再选类。`PlanetParamBridge::Kind` 改成 `VisibleAnywhere`（只读显示，不再手动切；字段保留供旧实例反序列化）。
- Produces（Cosmos）：`UCLASS(Abstract) ACelestialProxyActor : ACosmosPhysicsActor`，成员 `TObjectPtr<UPlanetBodyChildComponent> BodyChild`；`AStarProxyActor`（构造 `BodyChild->LockKind(Star)`）；`APlanetProxyActor`（构造 `LockKind(Planet)`，另有 `TObjectPtr<UPlanetSunLightComponent> SunLightDriver`）。`PlanetBodyClass/StarBodyClass` 仍由蓝图默认值填。

- [ ] **Step 1: 写测试** `StellarEra.Cosmos.CelestialProxy.KindLocked`：spawn `AStarProxyActor`，把 `Bridge->Kind` 改成 Planet 再调 `BodyChild->ApplyBridgeToChild()`，断言 `Bridge->Kind==Star`；`APlanetProxyActor` 有 `SunLightDriver`、`AStarProxyActor` 没有。`StellarEra.Cosmos.CelestialProxy.BridgeAppliesAfterSpawn`：给 `APlanetProxyActor` 的桥设 `bCloudsEnabled=false`、`PlanetBodyClass` 设为带 `UPlanetAtmosphereComponent` SCS 的 `BP_VoxelPlanet`，在 **Game 世界**（`FAutomationEditorCommonUtils::CreateNewMap` 后 `World->WorldType = EWorldType::Game` 的测试世界，或 `UWorld::CreateWorld(EWorldType::Game, ...)`）里 spawn，断言子行星大气组件 `bCloudsEnabled==false`（这是云 bug 的回归测试）。
- [ ] **Step 2: 构建确认失败。**
- [ ] **Step 3: 实现**；删掉 `CelestialProxyTests.cpp` 里依赖手动切 Kind 的断言，改为测 `LockKind` 后切换无效。
- [ ] **Step 4: 关编辑器全量构建，跑** `StellarEra.Cosmos.CelestialProxy` 与 `StellarEra.Celestial.Proxy` → Success（`UniverseMapProxiesMigrated` 此时可能 Fail，属 Task 5 范围，记录不修）。
- [ ] **Step 5: 提交** `feat(天体): 恒星/行星代理拆成 AStarProxyActor / APlanetProxyActor；PIE 补写桥参数`。

### Task 4: 飞船常开刚体，删掉 1× 切换

**Files:**
- Modify: `Source/StellarEraCosmos/Src/CosmosBody.h`（删 `SetPhysicsDriven` / `IsPhysicsDriven` / `AddCosmosForceWorldCmPerS2`）
- Modify: `Source/StellarEraCosmos/Src/CosmosSimulationSubsystem.cpp`（`Tick` 里 `bWantPhysics` 整段删除；`AddBodyToSimulator` 对飞船也设 `bPhysicsDriven=true` 并 `BindPhysicsBody`；`SyncPhysicsDrivenBodies` / `ApplyPhysicsForces` 只走 `State.PhysicsBody` 分支，删 `ICosmosBody` 分支）
- Modify: `Source/StellarEraPawns/Src/Spaceship/SpaceshipPawn.h/.cpp`（删三个实现与 `bPhysicsDriven`；构造里 `Hull` 设 `bSimulatePhysics=true`、关引擎重力、阻尼 0、CCD；`BeginPlay` 在 `Super::BeginPlay()` 之前按 `CosmosOrbit->MassEarth` 经 `CosmosMass::EarthMassToSolarMass × CosmosConstants::SolarMassToKilogram` 调 `SetMassOverrideInKg`；`GetVelocity()` 只读 `Hull->GetPhysicsLinearVelocity()`）
- Create: `Source/StellarEra/Src/Tests/SpaceshipPhysicsBindTests.cpp`（跨 Pawns+Cosmos，放装配层）

**Interfaces:**
- Consumes: Task 2 无；沿用 `BindPhysicsBody(UCosmosOrbitComponent*, AActor*)`。
- 非 1× 倍率：读清行星在 `TimeScaleMultiplier != 1` 时的现状，飞船照搬行星的处理，不得另起分支。姿态写回（`SetActorRotation`）保持现状，留给 Task 6 取证。

- [ ] **Step 1: 写测试** `StellarEra.Ship.Physics.BoundAtRegister`：Game 测试世界 spawn `ASpaceshipPawn` + 一个 `ACosmosPhysicsActor`，tick 一帧后断言 `Hull->IsSimulatingPhysics()`，子系统里飞船状态 `bPhysicsDriven && PhysicsBody==Hull`。`StellarEra.Ship.Physics.NoCollisionFallsBack`：Hull 网格换成无 BodySetup 的网格，断言退回 `bPhysicsDriven==false` 且日志含 `退回求解器积分`（`AddExpectedError`/`AddExpectedMessage`）。
- [ ] **Step 2: 构建确认失败。**
- [ ] **Step 3: 实现**；`grep -rn "SetPhysicsDriven\|IsPhysicsDriven\|AddCosmosForceWorldCmPerS2" Source` 为空。
- [ ] **Step 4: 全量构建，跑** `StellarEra` 全部测试 → 无 Fail（Task 5 的 `UniverseMapProxiesMigrated` 除外）。
- [ ] **Step 5: 提交** `refactor(飞船): 常开刚体，与天体共用受力路径，删 1× 切换`。

### Task 5: 蓝图改父类、改名与关卡迁移

**Files:**
- Create: `Tools/migration/export_celestial.py`、`Tools/migration/apply_celestial.py`、`Tools/migration/verify_celestial.py`（编辑器 Python，通过 MCP 跑）
- Modify（资产）：`Content/Code/Planet/BP_Celestial` → 改父类 `APlanetProxyActor` 并改名 `BP_PlanetProxy`；新建 `Content/Code/Planet/BP_StarProxy`（父类 `AStarProxyActor`，`StarBodyClass=BP_Star`）；`BP_MassProxy` 改父类 `ACosmosPhysicsActor`；`UniverseMap` 外部 Actor 包；`TestMap`
- Modify: `Config/DefaultEngine.ini`（补 `BP_Celestial_C → BP_PlanetProxy_C`，并把 223–224 两条的 NewName 链到最终类，避免二级跳）
- Modify: `Source/StellarEraCelestial/Planet/Src/Tests/CelestialProxyTests.cpp`（`UniverseMapProxiesMigrated` 改成：行星实例类为 `BP_PlanetProxy_C`、恒星实例为 `BP_StarProxy_C`、数量与迁移前 JSON 一致）
- Modify: `CLAUDE.md`、`docs/ARCHITECTURE.md`（关键类表与 Content 目录）

- [ ] **Step 1: 导出基线**：`export_celestial.py` 把 `UniverseMap` 所有 `BP_Celestial_C` 实例与 `TestMap` 的 `BP_MassProxy_C` 实例写到 `Saved/Migration/celestial-baseline.json`：Actor 名/标签/文件夹/变换、`CosmosOrbit` 全部 UPROPERTY、桥全部 UPROPERTY、被哪些 Actor 引用（`EditorAssetLibrary.find_package_referencers_for_asset` + 关卡内软引用扫描）。核对：JSON 里实例数 = 7（UniverseMap）+ TestMap 数。
- [ ] **Step 2: 改父类**：`BlueprintEditorLibrary.reparent_blueprint`；删除蓝图里与原生组件同名的 SCS 组件前，把 SCS 模板的非默认值写到原生组件的蓝图默认值；处理 `BodyChild` 重复（只留原生那一个）；`BlueprintService.list_components` 校验每个名字唯一。编译、存盘。改名用 `EditorAssetLibrary.rename_asset`（会留 redirector，随后 `fixup_referencers`）。
- [ ] **Step 3: 恒星替换**：`apply_celestial.py` 对 JSON 里 `Kind==Star` 的实例在原变换 spawn `BP_StarProxy`，回填参数/标签/文件夹，`set_editor_property("is_spatially_loaded", False)`，把 Step 1 记录的引用者改指新实例，再删除旧实例；行星实例只回填（防改父类时被重置）。按记忆「增删 Actor 与写属性分两轮」：spawn+delete 一轮存盘，回填属性另一轮存盘。
- [ ] **Step 4: 验证**：重启编辑器后 `verify_celestial.py` 逐项比对 JSON，输出 `mismatch=0`；PIE 里 `BP_StarLight` 数量与方向和迁移前截图一致，云开关关闭时 PIE 无云。
- [ ] **Step 5: 跑** `StellarEra` 全部测试 → 全 Success。
- [ ] **Step 6: 提交**（资产、ini、测试、文档、迁移脚本一起，pathspec 显式列出）`refactor(天体): BP_Celestial→BP_PlanetProxy，新增 BP_StarProxy，关卡实例迁移`。

### Task 6: 弹飞取证与修复

**Files:**
- Modify: `Source/StellarEraCosmos/Src/CosmosSimulationSubsystem.cpp`（诊断日志，`Verbose` 级，CVar `stellarera.ship.contactlog 1` 打开）
- 修复文件按结论定（H2 首选只改子系统 + 飞船）

- [ ] **Step 1: 加诊断**：飞船贴地（`IsLanded()` 为真或 Hull 有接触）时每物理帧记：相对行星速度、飞船位置、行星 `MassBody` 位置、最近 `VoxelProceduralMeshComponent` 位置、本帧该组件位移、Hull `GetPhysicsLinearVelocity` 跳变量。
- [ ] **Step 2: 复现**：UniverseMap PIE，开 CVar，以 ≤0.1 km/s 下降触地，取 5 次触地日志。
- [ ] **Step 3: 判定**：体素网格每帧相对 `MassBody` 有位移、且触地瞬间速度跳变 ≫ 下降速度 → H2；跳变量 ≈ 下降速度量级 → H1；跳变发生在 `SetActorRotation` 那一行之后 → H3 残留。把结论与日志节选写进 spec「弹飞」节。
- [ ] **Step 4: 只修成立的那条**（H2：飞船在行星 Hill 半径内时，每帧物理步后按行星 `MassBody` 本帧位移 `TeleportPhysics` 平移飞船、速度不变；H1：近地相对下降速度上限；H3：姿态写回改 `ETeleportType::TeleportPhysics` 或改为角速度驱动），先写能复现的测试或无头探针再改。
- [ ] **Step 5: 验收**：PIE 触地不弹起，停稳后相对速度 <1 m/s，满推力可起飞；`StellarEra` 全部测试通过。
- [ ] **Step 6: 提交** `fix(飞船): <按结论>`。
