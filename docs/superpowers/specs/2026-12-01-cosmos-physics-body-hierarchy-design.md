# N 体物理体继承体系 + 飞船落地弹飞

日期：2026-12-01　状态：草案，待用户确认

## 意图

现在凡是参与 N 体引力的东西，各自挂一份组件、各自写一套受力路径：`BP_MassProxy`、`BP_Celestial`
都直接继承 `AActor`，在蓝图里重复挂 `MassBody` + `CosmosOrbit`；飞船走另一条路，只在 1× 时间倍率下
切成刚体（`ASpaceshipPawn::SetPhysicsDriven`，子系统 `Tick` 里的 1× 分支）。用户要：

1. 一个靠顶层的基类：只有「N 体组件 + 承担运动的刚体」，飞船、陨石、天体代理都建立在它上面；
2. 从它往下派生天体代理（带恒星/行星子 Actor + 带光照驱动的组件）；
3. 飞船一碰星球就剧烈弹飞的问题修掉，飞船能落地、停稳、起飞。

## 目标 / 非目标 / 反目标

- 目标：天体、陨石共用 `AActor` 基类；飞船保持 `APawn`，与基类共用同一套「N 体刚体」受力路径；
  所有物体互相吸引，质量低于下限的只受吸引、不产生引力；飞船落地不弹、能停稳、能起飞。
- 非目标：陨石的内容（模型、生成器、数量）；大气内的飞机式飞行（升力、自动对准）；行星自转；
  飞船姿态改由 Chaos 力矩驱动（姿态仍归求解器）。
- 反目标：关卡里 7 个 `BP_Celestial` 实例的逐实例参数（质量、初速、桥上的地质/大气/云/天光参数、
  Kind）在重构后丢失或回到默认值 —— 即使代码全对也算失败。

## 约束

- 模块依赖：`Celestial` 不能依赖 `Cosmos`；`Cosmos → Celestial` 只能 Private。所以凡同时引用
  `UCosmosOrbitComponent` 与 Celestial 组件（`UPlanetBodyChildComponent`、`UPlanetSunLightComponent`）
  的 Actor 类必须放 `Cosmos`，头文件只前置声明 Celestial 类型（先例：`AStarBodyActor`）。
- 骨架留 C++：缺了就静默坏的组件（刚体根、N 体组件、子 Actor 载体）由 C++ 构造函数创建。
- 飞船必须是 `APawn`（要被 Possess），C++ 单继承，所以飞船不进 `AActor` 树（用户已选方案 B）。
- `Config/DefaultEngine.ini` 的 `[CoreRedirects]` 不删；类改名要补 redirect。
- 改 `StellarEraCelestial` 模块 Live Coding 必崩，构建一律关编辑器全量构建。
- 关卡 `UniverseMap` 是 World Partition；实例在 `__ExternalActors__` 包里，存盘走
  `EditorLoadingAndSavingUtils.save_packages`，验证用重载读回 + 字节扫描。

## 现状（2026-12-01 实测）

| 蓝图 | 父类 | 组件 | 被谁引用 |
|---|---|---|---|
| `BP_MassProxy` | `AActor` | `MassBody`(Sphere) / `CosmosOrbit` | 仅 `TestMap` |
| `BP_Celestial` | `AActor` | `MassBody` / `BodyChild` ×2（同名，待查是否重复）/ `SunLightDriver` / `CosmosOrbit` | `UniverseMap` 7 个外部 Actor 包 |
| `BP_Star` | `AStarBodyActor` | `StarRoot` / `StarMesh` / `StarBody` / `Orbit` | `BP_Celestial` 的子 Actor 类 + 3 个关卡包 |
| `BP_SpaceshipPawn` | `ASpaceshipPawn` | `Hull` 为根 … `CosmosOrbit` | 关卡 1 个包 |

受力路径：天体在 `AddBodyToSimulator` 里 `bPhysicsDriven = true` 并 `BindPhysicsBody`（根组件必须模拟物理，
否则退回求解器积分）；每帧 `SyncPhysicsDrivenBodies` 读回 → 求解器算合力 → `ApplyPhysicsForces`
`AddForce`。飞船注册为 `bRigidBody`，1× 时才 `SetPhysicsDriven(true)`，否则由求解器积分 + `SetActorTransform`。

## 方案（用户已选 B）

- A. 顶层基类是 `APawn`，飞船、天体、陨石一棵树。否决：天体变 Pawn，用户不想要。
- **B. `AActor` 树（天体、陨石）+ 飞船单独 `APawn`，共用同一个 N 体刚体组件与受力路径。← 选定**
- C. 只在蓝图层搭继承（`BP_MassProxy` 当父）。否决：飞船挂不进来，等于没统一。

## 设计

### 类结构

```
UCosmosOrbitComponent（Cosmos，已有）     N 体参数 + 绑定 Owner 根组件的刚体
ACosmosPhysicsActor : AActor（Cosmos，新）  根 = MassBody(USphereComponent，模拟物理、关引擎重力、线性阻尼 0)
│                                           + CosmosOrbit；不 Tick
├─ BP_MassProxy（改父类）                  测试图用
├─ 陨石子类（本期只保证基类可用，不做内容）
└─ ACelestialProxyActor（Cosmos，新，Abstract）  + BodyChild(UPlanetBodyChildComponent)
   ├─ AStarProxyActor（新）                 子 Actor 固定为恒星类（BP_Star）
   │  └─ BP_StarProxy（新蓝图）
   └─ APlanetProxyActor（新）               子 Actor 固定为行星类（BP_VoxelPlanet）+ SunLightDriver
      └─ BP_PlanetProxy（由 BP_Celestial 改父类并改名，补 redirect；用户已同意改名）
```

恒星/行星拆成两个子类（用户 2026-12-01 选定，取代 `1b3ac4e` 的「一个代理靠 Kind 切换」）：
- 子 Actor 类型由子类决定，`Kind` 不再逐实例切换：子类构造时写死，细节面板隐藏；桥类与 `Kind` 字段
  先保留（反序列化旧实例要用），代码不再根据它切换类型。
- 行星实例：`BP_Celestial` 改父类，Actor 不替换，参数原地保留。
- 恒星实例（`Kind == Star` 的那几个，含 `Star_A/B/C`）：在原位置生成 `BP_StarProxy`，按迁移 JSON
  回填变换、`CosmosOrbit`、`MeshScale` 等参数和 Actor 标签，确认无误后删除旧实例。别的东西若引用旧实例
  （如星灯、星图焦点），要一起改过去。

```
ASpaceshipPawn : APawn（已有）              根 = Hull；BeginPlay 起就一直模拟物理，走同一条受力路径
```

- 共用件就是现有 `UCosmosOrbitComponent`，不另起组件、不改名（避免 redirect 与实例数据迁移）。
- 天体与飞船都走 `BindPhysicsBody` → `SyncPhysicsDrivenBodies` → `ApplyPhysicsForces`。飞船额外的
  推力 / 阻尼 / 角向输入仍由 `ICosmosBody` 提供，在求解器里合成进同一份合力。
- 删掉：`ICosmosBody::SetPhysicsDriven` / `IsPhysicsDriven` / `AddCosmosForceWorldCmPerS2`、子系统 `Tick`
  里的 1× 切换分支、飞船 `GetVelocity` 的双来源。飞船姿态仍由求解器积分、子系统写回旋转（现状不变）。
- 非 1× 时间倍率下飞船怎么走：与行星保持一致（行星在非 1× 时怎么处理，飞船就怎么处理），由实现者
  先读清现状再定，不得让飞船与行星分属两种驱动方式。

### 引力下限

- 子系统新增 Config `GravitySourceMinMassEarth`（我的取值：`1e-6` M⊕ ≈ 6e18 kg，约公里级小天体）。
- 注册时 `MassEarth < 阈值` → `bTestParticle = true`（只受吸引）。`bExertsGravity = false` 仍可强制关。
- 飞船 300 t ≈ 5e-20 M⊕，自动成为测试粒子，与现在手动关掉的效果一致。

### 实例数据迁移（反目标的护栏）

1. 改父类前，脚本把 7 个 `BP_Celestial` 实例与 `TestMap` 里 `BP_MassProxy` 实例的变换、`CosmosOrbit`
   全部参数、`BodyChild.Bridge` 全部 UPROPERTY 导出到 `Saved/Migration/*.json`；
2. C++ 组件名与蓝图 SCS 组件名一致（`MassBody`、`CosmosOrbit`、`BodyChild`、`SunLightDriver`），改父类后
   删除蓝图里的同名 SCS 组件，把 SCS 上的非默认值搬到原生组件的蓝图默认值；
3. 按 JSON 回填实例、存外部 Actor 包；重开编辑器后重读比对 JSON，逐项一致才算完成。

### 弹飞：先取证再修

原因还没证实，先在飞船贴地时逐物理帧记录：飞船相对行星速度、飞船位置、行星 `MassBody` 位置、
体素碰撞块所在组件位置、Chaos 碰撞冲量。三个候选：

- H1（用户判断）下降速度太快 → 近地限速 / 落地辅助减速；
- H2 体素碰撞块不在 `MassBody` 刚体里，物理步后才被瞬移，地面每帧相对船错开一段且不带速度 →
  飞船进入行星参考系（相对速度 + 跟随平移）或把碰撞焊到 `MassBody`；
- H3 旧逻辑：1× 切换时 `SetPhysicsLinearVelocity`、每帧对模拟中的刚体 `SetActorRotation` → 随本次重构删除。

先做结构重构（顺带消掉 H3），再按日志结论只修实证成立的那一条。

### 成功判据

- `UniverseMap` PIE：以 ≤0.1 km/s 相对速度触地不弹起，停稳后相对速度 <1 m/s，满推力可起飞；
- 7 个实例参数与迁移前 JSON 逐项一致；云开关等桥参数在 PIE 里生效；
- 全量自动化测试通过（`StellarEra.*`），新增：阈值判测试粒子、基类根组件契约、迁移前后参数一致。

## 已定的细节（审阅后补）

- `AStarBodyActor` / `BP_Star` 不进这棵树。它作为 `BodyChild` 子 Actor 时，自己的 `Orbit` 按
  `bRegistersWithSimulation` 的现有规则不注册（挂在别的 Actor 下永远不注册），不会重复成两个 N 体；
  关卡里引用 `BP_Star` 的 3 个包就是 `BP_Celestial` 实例，随它一起迁移。（我的决定）
- H2 若成立，先做「飞船进入行星参考系」（只改飞船与子系统）；不行再试把碰撞焊到 `MassBody`，
  后者要先开小实验，且不得改 VoxelFree。（我的决定）
- 起飞判据：现在 HUD 推力上限 0.5 km/s²，表面重力 10 m/s²，推力富余 50 倍，不需要调参。
- 迁移基线 = 迁移当时的工作区状态（含未提交的关卡改动和飞船调用器范围），不是 HEAD。（我的决定）

## 留给实现者

具体函数拆分、日志格式与频率、测试文件归属（按依赖放下游模块）、`BP_Celestial` 两个同名
`BodyChild` 是否重复的核实与清理。
