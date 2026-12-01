#include "CosmosPhysicsActor.h"

#include "Components/SphereComponent.h"
#include "CosmosOrbitComponent.h"

ACosmosPhysicsActor::ACosmosPhysicsActor()
{
	// 位移由 Chaos 积分、力由子系统施加，本 Actor 无事可做。
	PrimaryActorTick.bCanEverTick = false;

	MassBody = CreateDefaultSubobject<USphereComponent>(TEXT("MassBody"));
	SetRootComponent(MassBody);
	MassBody->SetMobility(EComponentMobility::Movable);
	MassBody->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	MassBody->SetSimulatePhysics(true);
	MassBody->SetEnableGravity(false);
	MassBody->SetLinearDamping(0.f);
	MassBody->SetAngularDamping(0.f);

	CosmosOrbit = CreateDefaultSubobject<UCosmosOrbitComponent>(TEXT("CosmosOrbit"));
}
