#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CosmosPhysicsActor.generated.h"

class USphereComponent;
class UCosmosOrbitComponent;

/**
 * 参与 N 体的物理体基类（天体代理、陨石）：根是模拟物理的 MassBody，子系统绑定它、AddForce 合力，
 * Transform 归 Chaos。飞船是 Pawn 进不了这棵树，但走同一条 BindPhysicsBody 路径。
 */
UCLASS()
class STELLARERACOSMOS_API ACosmosPhysicsActor : public AActor
{
	GENERATED_BODY()

public:
	ACosmosPhysicsActor();

	/** 承担运动的刚体。引擎重力关掉（引力全由求解器给），阻尼清零（默认 0.01/s 会额外刹车）。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cosmos|Body")
	TObjectPtr<USphereComponent> MassBody;

	/** N 体参数：质量、初速。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cosmos|Body")
	TObjectPtr<UCosmosOrbitComponent> CosmosOrbit;
};
