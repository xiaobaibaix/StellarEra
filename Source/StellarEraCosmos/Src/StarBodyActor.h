#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StarBodyActor.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class UStarBodyComponent;

/**
 * 恒星的外观：自发光球 + UStarBodyComponent（大气、星灯靠它认出恒星）。
 * 作为 BP_StarProxy 的子 Actor 使用，N 体身份与运动都在代理上，这里不挂轨道组件。
 * 放在 Cosmos 是历史原因：本头文件只前置声明 Celestial 的 UStarBodyComponent。
 */
UCLASS()
class STELLARERACOSMOS_API AStarBodyActor : public AActor
{
	GENERATED_BODY()

public:
	AStarBodyActor();

	/**
	 * 空场景根。不能是网格：恒星的视觉缩放（×200000）会沿层级传给挂在根下的星图
	 * 相机（BP 的 ChildActor）与轨迹线组件。缩放只让 StarMesh 吃。
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "StellarEra|Star")
	TObjectPtr<USceneComponent> StarRoot;

	/** 恒星本体。挂在 StarRoot 下，相对缩放决定恒星的物理外观大小。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "StellarEra|Star")
	TObjectPtr<UStaticMeshComponent> StarMesh;

	/** 视觉 / 大气身份：大气组件靠它认出「这是一颗恒星」。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "StellarEra|Star")
	TObjectPtr<UStarBodyComponent> StarBody;
};
