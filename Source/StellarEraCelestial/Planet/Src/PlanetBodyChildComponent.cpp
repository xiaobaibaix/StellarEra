#include "PlanetBodyChildComponent.h"

#include "PlanetParamBridge.h"
#include "VoxelPlanetActor.h"
#include "PlanetSunLightComponent.h"
#include "Engine/World.h"

#if WITH_EDITOR
#include "Editor.h"
#include "TimerManager.h"
#include "UObject/UObjectIterator.h"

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

	// 编辑视口不一定 tick：恒星就位后让世界里所有行星的太阳灯立刻重算，否则方向光停在初始朝向。
	void RefreshAllSunLights(const UWorld* World)
	{
		for (TObjectIterator<UPlanetSunLightComponent> It; It; ++It)
		{
			if (It->GetWorld() == World)
			{
				It->RefreshLightingNow();
			}
		}
	}
}
#endif

UPlanetBodyChildComponent::UPlanetBodyChildComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// 桥只能用 CreateDefaultSubobject 创建：NewObject 出来的实例 archetype 会指向私有对象、存盘失败。
	// 所以行星与恒星共用一个桥类，类型靠桥上的 Kind 切换。
	Bridge = CreateDefaultSubobject<UPlanetParamBridge>(TEXT("PlanetParamBridge"));
}

void UPlanetBodyChildComponent::LockKind(const ECelestialBodyKind Kind)
{
	bKindLocked = true;
	LockedKind = Kind;
	EnforceLockedKind();
}

void UPlanetBodyChildComponent::EnforceLockedKind()
{
	if (!bKindLocked)
	{
		return;
	}
	if (UPlanetParamBridge* CelestialBridge = Cast<UPlanetParamBridge>(Bridge))
	{
		CelestialBridge->Kind = LockedKind;
	}
}

void UPlanetBodyChildComponent::OnRegister()
{
	EnforceLockedKind();
	// 关卡加载、PIE 建实例时 Kind 已随桥读进来，赶在引擎按 ChildActorClass 生成子 Actor 之前换对类。
	if (UClass* BodyClass = GetBodyClass())
	{
		SetChildActorClass(BodyClass);
	}
	Super::OnRegister();

#if WITH_EDITOR
	// 关卡加载时子 Actor 来自存档，不走 CreateChildActor 的定制回调，没人触发 RebuildPlanet，
	// 行星停在「没建世界」。下一帧补一次（内部按哈希与 IsCreated 守卫，重复无害）。
	if (const UWorld* World = GetWorld(); World && World->WorldType == EWorldType::Editor && GetOwner())
	{
		PlanetBodyChildPrivate::ApplyBridgeNextTick(GetOwner(), GetFName());
	}
#endif
}

UClass* UPlanetBodyChildComponent::GetBodyClass() const
{
	const UPlanetParamBridge* CelestialBridge = Cast<UPlanetParamBridge>(Bridge);
	return CelestialBridge && CelestialBridge->IsStar() ? StarBodyClass : PlanetBodyClass;
}

void UPlanetBodyChildComponent::SyncBodyClass()
{
	EnforceLockedKind();
	UClass* BodyClass = GetBodyClass();
	if (BodyClass && BodyClass != GetChildActorClass())
	{
		SetChildActorClass(BodyClass);
	}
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
			AVoxelPlanetActor* Planet = Cast<AVoxelPlanetActor>(Child);
			if (Planet)
			{
				Planet->RebuildPlanet();
			}
#if WITH_EDITOR
			else
			{
				PlanetBodyChildPrivate::RefreshAllSunLights(World);
			}
#endif

			// 编辑视口不一定 tick（实时关着），三盏方向光会停在初始朝向。子 Actor 建好后
			// 立刻驱动一次，灯光方向在关卡打开时就正确。
			if (AActor* OwnerActor = GetOwner())
			{
				if (UPlanetSunLightComponent* SunLight = OwnerActor->FindComponentByClass<UPlanetSunLightComponent>())
				{
					if (Planet)
					{
						SunLight->RefreshLightingNow();
					}
					else
					{
						// 统一代理上恒星也挂着驱动：从行星切过来时，把上一颗行星留下的灯收走。
						SunLight->RebuildSunLights();
					}
				}
#if WITH_EDITOR
				// 关卡加载时同样会被缓存的实例数据盖回（实测 bUpdateInEditorWorld 重开后变回旧值）。
				PlanetBodyChildPrivate::ApplyBridgeNextTick(OwnerActor, GetFName());
#endif
			}
		}
	});

	// 定制回调在 FinishSpawning 之前，子 Actor 的蓝图 SCS 组件（大气、天光）那时还不存在，桥写不进去。
	// PIE 没有编辑器的下一帧补写，必须在生成完成后再套一次，否则 PIE 里用的是蓝图默认值。
	AActor* Child = GetChildActor();
	if (Child && Bridge && Bridge->SupportsChild(Child))
	{
		Bridge->ApplyToChild(Child);
	}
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
	// 改 Kind 走的也是桥的 PostEditChangeProperty：先把子 Actor 换成对应类型，再写参数。
	SyncBodyClass();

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
