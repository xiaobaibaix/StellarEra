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
void UPlanetBodyChildComponent::PreEditChange(FProperty* PropertyAboutToChange)
{
	// 改桥参数不走 UActorComponent 的重注册：那条路会 RerunConstructionScripts，
	// 销毁并重建子行星，新体素世界从空网格重新生成 → 画面闪一下。桥自己会推参数。
	if (PropertyAboutToChange && PropertyAboutToChange->GetFName() == GET_MEMBER_NAME_CHECKED(UPlanetBodyChildComponent, Bridge))
	{
		UObject::PreEditChange(PropertyAboutToChange);
		return;
	}
	Super::PreEditChange(PropertyAboutToChange);
}

void UPlanetBodyChildComponent::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	if (PropertyChangedEvent.GetMemberPropertyName() == GET_MEMBER_NAME_CHECKED(UPlanetBodyChildComponent, Bridge))
	{
		UObject::PostEditChangeProperty(PropertyChangedEvent);
		ApplyBridgeToChild();
		return;
	}

	Super::PostEditChangeProperty(PropertyChangedEvent);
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
