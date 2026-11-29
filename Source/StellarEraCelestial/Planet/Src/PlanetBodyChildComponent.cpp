#include "PlanetBodyChildComponent.h"

#include "PlanetParamBridge.h"
#include "VoxelPlanetActor.h"
#include "PlanetSunLightComponent.h"
#include "Engine/World.h"

#if WITH_EDITOR
#include "Editor.h"
#include "TimerManager.h"

namespace PlanetBodyChildPrivate
{
	UPlanetBodyChildComponent* FindByName(AActor* Owner, FName ComponentName)
	{
		TArray<UPlanetBodyChildComponent*> Components;
		Owner->GetComponents<UPlanetBodyChildComponent>(Components);
		for (UPlanetBodyChildComponent* Component : Components)
		{
			if (IsValid(Component) && Component->GetFName() == ComponentName)
			{
				return Component;
			}
		}
		return nullptr;
	}

	// 重跑构造脚本与关卡加载都会在子 Actor 建好后再套一次缓存的组件实例数据，把桥写进去的值
	// 盖回旧值，而且时机在我们任何回调之后。下一帧这些都结束了，再写一次才稳。
	void ApplyBridgeNextTick(AActor* Owner, FName ComponentName)
	{
		if (!GEditor || !IsValid(Owner))
		{
			return;
		}
		TWeakObjectPtr<AActor> WeakOwner(Owner);
		GEditor->GetTimerManager()->SetTimerForNextTick([WeakOwner, ComponentName]()
		{
			AActor* OwnerActor = WeakOwner.Get();
			if (!IsValid(OwnerActor))
			{
				return;
			}
			if (UPlanetBodyChildComponent* Component = FindByName(OwnerActor, ComponentName))
			{
				Component->ApplyBridgeToChild();
			}
		});
	}
}
#endif

UPlanetBodyChildComponent::UPlanetBodyChildComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// 默认行星桥；挂恒星代理时把 Bridge 换成 UStarParamBridge。
	Bridge = CreateDefaultSubobject<UPlanetParamBridge>(TEXT("PlanetParamBridge"));
}

void UPlanetBodyChildComponent::CreateChildActor(TFunction<void(AActor*)> CustomizerFunc)
{
	Super::CreateChildActor([this, CustomizerFunc](AActor* Child)
	{
		if (CustomizerFunc)
		{
			CustomizerFunc(Child);
		}

		if (Bridge && Bridge->SupportsChild(Child))
		{
			Bridge->ApplyToChild(Child);
		}

		// 编辑器里立刻重建预览世界；PIE 里让子 Actor 的 BeginPlay 用新参数建。
		if (const UWorld* World = GetWorld();
			World && World->WorldType == EWorldType::Editor)
		{
			if (AVoxelPlanetActor* Planet = Cast<AVoxelPlanetActor>(Child))
			{
				Planet->RebuildPlanet();
			}

			// 编辑视口不一定 tick（实时关着），三盏方向光会停在初始朝向。子 Actor 建好后
			// 立刻驱动一次，灯光方向在关卡打开时就正确。
			if (AActor* OwnerActor = GetOwner())
			{
				if (UPlanetSunLightComponent* SunLight = OwnerActor->FindComponentByClass<UPlanetSunLightComponent>())
				{
					SunLight->RefreshLightingNow();
				}
#if WITH_EDITOR
				// 关卡加载时同样会被缓存的实例数据盖回（实测 bUpdateInEditorWorld 重开后变回旧值）。
				PlanetBodyChildPrivate::ApplyBridgeNextTick(OwnerActor, GetFName());
#endif
			}
		}
	});
}

#if WITH_EDITOR
void UPlanetBodyChildComponent::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	// 比成员名：细节面板改桥里的字段时 GetPropertyName 是叶子（如 bAtmosphereEnabled）。
	const bool bBridgeChanged =
		PropertyChangedEvent.GetMemberPropertyName() == GET_MEMBER_NAME_CHECKED(UPlanetBodyChildComponent, Bridge);
	AActor* const OwnerActor = GetOwner();
	const FName ComponentName = GetFName();

	Super::PostEditChangeProperty(PropertyChangedEvent);

	// Super 会重跑构造脚本、可能替换本组件，所以按名字找重建后的组件；当场写一次给即时反馈，
	// 下一帧再写一次兜住随后被套回的旧实例数据。
	if (bBridgeChanged && IsValid(OwnerActor))
	{
		if (UPlanetBodyChildComponent* Component = PlanetBodyChildPrivate::FindByName(OwnerActor, ComponentName))
		{
			Component->ApplyBridgeToChild();
		}
		PlanetBodyChildPrivate::ApplyBridgeNextTick(OwnerActor, ComponentName);
	}
}
#endif

void UPlanetBodyChildComponent::ApplyBridgeToChild()
{
	AActor* Child = GetChildActor();
	if (!Child || !Bridge || !Bridge->SupportsChild(Child))
	{
		return;
	}

	Bridge->ApplyToChild(Child);

#if WITH_EDITOR
	if (const UWorld* World = GetWorld();
		World && World->WorldType == EWorldType::Editor)
	{
		if (AVoxelPlanetActor* Planet = Cast<AVoxelPlanetActor>(Child))
		{
			Planet->RebuildPlanet();
		}
	}
#endif
}
