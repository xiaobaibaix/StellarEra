# 统一天体代理 BP_Celestial：设计

日期：2026-11-30　分支：`master`（主检出，不在 worktree 里做）

## 意图

`UniverseMap` 里的行星和恒星现在靠两个代理蓝图区分：`BP_PlanetProxy_U`（4 个实例）与
`BP_StarProxy_U`（3 个实例）。目标是一个代理 `BP_Celestial`，拖进关卡就是一颗天体，
行星还是恒星在实例上选。之后天体相关的蓝图只剩三个：`BP_Celestial`、`BP_VoxelPlanet`、`BP_Star`。

## 目标 / 非目标

- 目标：一个代理类；逐实例选天体类型；现有 7 个实例的参数不丢；旧行为不变
  （恒星就位后通知其它行星重算星灯、桥改参数不重建子行星、烘焙只由按钮触发）。
- 非目标：`TestMap` 与 `Content/Code/Test/` 下的测试代理（`Test/BP_MassProxy`、`Test/BP_PlanetProxy`、
  `Test/BP_SunProxy`）不在本次范围；`Planet/BP_MassProxy` 被 `TestMap` 引用，本次不删。
- 反目标：为了合并而改 `BP_VoxelPlanet` / `BP_Star` 的骨架；恒星实例上多出生效的星灯或体素调用器。

## 现状（2026-11-30 核实）

两个代理的组件名完全对齐，只有一处不同：

| | `BP_PlanetProxy_U` | `BP_StarProxy_U` |
|---|---|---|
| `MassBody`（球体根）+ `CosmosOrbit` | 有 | 有 |
| `BodyChild` | `UPlanetBodyChildComponent`，子 Actor `BP_VoxelPlanet` | `UStarBodyChildComponent`，子 Actor `BP_Star` |
| 桥 | `UPlanetParamBridge`（Instanced） | `UStarParamBridge`（Instanced） |
| `SunLightDriver` + `LODInvoker` | 有 | 无 |

- 桥的子类由组件子类在构造函数里定；`UStarBodyChildComponent` 继承 `UPlanetBodyChildComponent`，
  只换默认桥，并在编辑器里子 Actor 建好后让世界里所有 `UPlanetSunLightComponent` 立即刷新。
- 引擎 5.8：`UChildActorComponent::ChildActorClass` 是 `EditAnywhere`；对已注册的实例调
  `SetChildActorClass` 会销毁并重建子 Actor（`ChildActorComponent.cpp`）。
- 未核实：关卡实例上换子 Actor 类，在保存、重开关卡、PIE 三条路径上是否都稳。
  `PlanetBodyChildComponent.h` 的注释写的是「模板属于类、关卡实例不可编辑」。
- 未核实：烘焙缓存名 `PC_<关卡>_<Actor>` 是否含蓝图名（决定换类后 4 颗行星要不要重烘）。

## 走过的路

1. **选定：一个组件类 + 逐实例的「天体类型」。** 把恒星子组件并进行星子组件；组件上加逐实例的类型，
   切换时换子 Actor 类，并把桥换成对应的子类。
2. 纯蓝图、不改 C++：`BP_Celestial` 里放两个子 Actor 组件，行星和恒星各一个。不选 ——
   两个组件都会生成子 Actor，没用到的那个要逐实例把类清空，漏一个就多一颗有质量的恒星。
3. 只抽公共基类、保留两个放置类。不选 —— 关卡里仍是两种 Actor，没有达到「一个」。

## 怎么做

```text
BP_Celestial（拖进关卡就是一颗天体）
├─ MassBody       球体根，N 体物理体
├─ CosmosOrbit    质量、初速
├─ BodyChild      子天体：「天体类型」逐实例选
│                  行星 → BP_VoxelPlanet + 行星桥（配方、半径、大气）
│                  恒星 → BP_Star     + 恒星桥（大小）
├─ SunLightDriver 行星实例上驱动星灯
└─ LODInvoker
```

- **组件**：类型存在桥上（`UPlanetParamBridge::Kind`，行星 / 恒星），不另设组件属性。
  桥只能由 `CreateDefaultSubobject` 创建、实例上换不了对象，所以行星与恒星共用**一个桥类**，
  `UStarParamBridge`、`UStarBodyChildComponent` 删除。C++ 类名沿用行星那套
  （`UPlanetBodyChildComponent` / `UPlanetParamBridge`），不再改名，旧类名由 `CoreRedirects` 兜底。
- **子 Actor 类**：组件的两个类默认值 `PlanetBodyClass` / `StarBodyClass`（`BP_Celestial` 里填
  `BP_VoxelPlanet` / `BP_Star`）；`OnRegister` 时先按 `Kind` 换对类再生成子 Actor，PIE 与关卡加载同一条路。
- **恒星实例上多出的组件**：`SunLightDriver` 在没有行星子 Actor 时清完旧灯就返回，不生成也不驱动灯。
  代理上本来就没有体素调用器，无需处理。
- **关卡迁移**：`UniverseMap` 里 1 个行星代理 + 3 个恒星代理靠 Actor 类重定向换成 `BP_Celestial`，
  包路径、Actor 名、体素存档名、烘焙缓存名都不变。
- **恒星的原类默认值**：半径 69633998848、质量 332946.0837 M⊕、`MeshScale` 1392679936 原先写在
  `BP_StarProxy_U` 的类默认值里，现在逐实例写回。**新建一颗恒星后这三个值要手填。**
- **枚举**：`ECelestialBodyKind` 必须是 `UENUM(BlueprintType)`，否则 Python 插件不给它生成包装，脚本读写不了 `Kind`。
- **文档**：`CLAUDE.md` 目录树里的 `BP_*Proxy` 字样同步。

## 顺序

1. 编辑器里最小验证：实例上换子 Actor 类 → 存盘 → 重开关卡 → PIE，四步都成立才继续。
2. C++：合并组件、加类型、给多出的两件组件加判据；自动化测试覆盖「切换类型换桥」「恒星不生成灯」。
3. 建 `BP_Celestial`，迁移 7 个实例，保存后用新进程重读比对参数。
4. 删旧资产、清重定向、跑全量 `StellarEra` 测试、PIE 看 `UniverseMap`。

## 范围更正

`UniverseMap` 里是 1 个行星代理 + 3 个恒星代理；文件扫描里另外 3 个引用 `BP_PlanetProxy_U` 的包是
三盏 `BP_StarLight` 自己的 Actor 包。代理上没有体素调用器组件。
