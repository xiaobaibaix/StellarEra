// Copyright Voxel Plugin SAS. All Rights Reserved.

#include "CosmosOrbitComponent.h"

#include "CosmosSimulationSubsystem.h"
#include "CosmosTypes.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

UCosmosOrbitComponent::UCosmosOrbitComponent()
{
	// 组件只存参数、不 Tick：位置/速度由读取方按需从 Actor 与求解器换算。
	PrimaryComponentTick.bCanEverTick = false;
}

bool UCosmosOrbitComponent::IsGravitySource() const
{
	return IsGravitySourceMass(MassEarth, bExertsGravity,
		GetDefault<UCosmosSimulationSubsystem>()->GravitySourceMinMassEarth);
}

void UCosmosOrbitComponent::PostLoad()
{
	Super::PostLoad();

	// 旧字段非零 = 这份数据存于单位变更之前（2026-10-19）。
	// 新字段仍是构造默认值 → 还没迁移过。两者都查，保证重复 PostLoad 幂等。
	if (MassSolar > 0.0)
	{
		if (MassEarth == 1.0)
		{
			MassEarth = CosmosMass::SolarMassToEarthMass(MassSolar);
		}
		MassSolar = 0.0;
	}

	if (!InitialVelocity.IsZero())
	{
		if (InitialVelocityKmPerSecond.IsZero())
		{
			InitialVelocityKmPerSecond =
				CosmosSpeed::AuPerYearToKilometerPerSecond(InitialVelocity);
		}
		InitialVelocity = FVector::ZeroVector;
	}
}

void UCosmosOrbitComponent::BeginPlay()
{
	Super::BeginPlay();

	// 挂在别的 Actor 下的天体（代理预制体的 BodyChild）由父级的物理体驱动，不重复注册。
	if (const AActor* OwnerActor = GetOwner(); OwnerActor && OwnerActor->GetAttachParentActor())
	{
		return;
	}

	// 组件自己注册，而不是让子系统遍历全关卡：遍历既慢又会漏掉运行期生成的 Actor。
	if (bRegistersWithSimulation)
	{
		if (const UWorld* OwningWorld = GetWorld())
		{
			if (UCosmosSimulationSubsystem* CosmosSubsystem = OwningWorld->GetSubsystem<UCosmosSimulationSubsystem>())
			{
				CosmosSubsystem->RegisterBody(this);
			}
		}
	}
}

void UCosmosOrbitComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UWorld* OwningWorld = GetWorld())
	{
		if (UCosmosSimulationSubsystem* CosmosSubsystem = OwningWorld->GetSubsystem<UCosmosSimulationSubsystem>())
		{
			CosmosSubsystem->UnregisterBody(this);
		}
	}

	Super::EndPlay(EndPlayReason);
}
