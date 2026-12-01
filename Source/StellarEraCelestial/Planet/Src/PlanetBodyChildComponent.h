#pragma once

#include "CoreMinimal.h"
#include "Components/ChildActorComponent.h"
#include "ChildActorParamBridge.h"
#include "PlanetParamBridge.h"
#include "PlanetBodyChildComponent.generated.h"

/**
 * 天体代理的子 Actor 载体，行星与恒星共用：只持有一个参数桥，桥上的 Kind 决定子 Actor 是哪一种。
 * 桥是 Instanced 的、随实例保存；ChildActorClass 是类级模板、实例改不了，所以类由 Kind 推出来。
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class STELLARERACELESTIAL_API UPlanetBodyChildComponent : public UChildActorComponent
{
	GENERATED_BODY()

public:
	UPlanetBodyChildComponent();

	/** 子 Actor 的参数桥；Instanced，逐实例可调，天体类型（Kind）也在这里选。 */
	UPROPERTY(EditAnywhere, Instanced, Category = "Celestial",
		meta = (DisplayName = "Bridge", ShowInnerProperties))
	TObjectPtr<UChildActorParamBridge> Bridge;

	/** Kind = 行星时生成的子 Actor 类（类默认值）。 */
	UPROPERTY(EditDefaultsOnly, Category = "Celestial")
	TSubclassOf<AActor> PlanetBodyClass;

	/** Kind = 恒星时生成的子 Actor 类（类默认值）。 */
	UPROPERTY(EditDefaultsOnly, Category = "Celestial")
	TSubclassOf<AActor> StarBodyClass;

	/** 把子 Actor 换成 Kind 对应的类，再把桥上的参数写进去；编辑器里同时重建世界。 */
	UFUNCTION(BlueprintCallable, Category = "Celestial")
	void ApplyBridgeToChild();

	/** 只在子 Actor 类与 Kind 不一致时重建子 Actor。 */
	void SyncBodyClass();

	/** 由代理子类构造时调用：子 Actor 类型固定为 Kind，之后桥上的 Kind 被改也会被拉回。 */
	void LockKind(ECelestialBodyKind Kind);

	bool IsKindLocked() const { return bKindLocked; }

	//~ Begin UChildActorComponent Interface
	virtual void CreateChildActor(TFunction<void(AActor*)> CustomizerFunc = nullptr) override;
	virtual void OnRegister() override;
#if WITH_EDITOR
	virtual void PreEditChange(FProperty* PropertyAboutToChange) override;
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
	//~ End UChildActorComponent Interface

private:
	UClass* GetBodyClass() const;

	/** 锁定时把桥上的 Kind 改回 LockedKind；旧实例反序列化可能带着别的值。 */
	void EnforceLockedKind();

	UPROPERTY()
	bool bKindLocked = false;

	UPROPERTY()
	ECelestialBodyKind LockedKind = ECelestialBodyKind::Planet;
};
