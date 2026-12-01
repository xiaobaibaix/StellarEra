#pragma once

#include "CoreMinimal.h"
#include "CosmosPhysicsActor.h"
#include "CelestialProxyActor.generated.h"

class UPlanetBodyChildComponent;
class UPlanetSunLightComponent;

/**
 * 天体代理：MassBody 承担运动，BodyChild 挂着恒星或行星子 Actor。放在 Cosmos 是因为要同时引用
 * Cosmos 与 Celestial 的类型，而 Celestial 不能依赖 Cosmos；Celestial 类型在这里只前置声明。
 */
UCLASS(Abstract)
class STELLARERACOSMOS_API ACelestialProxyActor : public ACosmosPhysicsActor
{
	GENERATED_BODY()

public:
	ACelestialProxyActor();

	/** 子 Actor 载体；具体类由 PlanetBodyClass / StarBodyClass（蓝图默认值）给出，类型由子类锁定。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cosmos|Celestial")
	TObjectPtr<UPlanetBodyChildComponent> BodyChild;
};

/** 恒星代理：子 Actor 固定是恒星。 */
UCLASS()
class STELLARERACOSMOS_API AStarProxyActor : public ACelestialProxyActor
{
	GENERATED_BODY()

public:
	AStarProxyActor();
};

/** 行星代理：子 Actor 固定是行星，另带驱动方向光的组件。 */
UCLASS()
class STELLARERACOSMOS_API APlanetProxyActor : public ACelestialProxyActor
{
	GENERATED_BODY()

public:
	APlanetProxyActor();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cosmos|Celestial")
	TObjectPtr<UPlanetSunLightComponent> SunLightDriver;
};
