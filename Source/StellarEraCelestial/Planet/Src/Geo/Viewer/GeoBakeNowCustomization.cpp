#if WITH_EDITOR
#include "GeoBakeNowCustomization.h"
#include "DetailWidgetRow.h"
#include "IPropertyUtilities.h"
#include "PlanetBodyChildComponent.h"
#include "VoxelPlanetActor.h"
#include "Widgets/Input/SButton.h"

TSharedRef<IPropertyTypeCustomization> FGeoBakeNowCustomization::MakeInstance()
{
	return MakeShareable(new FGeoBakeNowCustomization);
}

void FGeoBakeNowCustomization::CustomizeHeader(TSharedRef<IPropertyHandle> PropertyHandle,
	FDetailWidgetRow& HeaderRow, IPropertyTypeCustomizationUtils& CustomizationUtils)
{
	// 属性可能挂在行星 Actor 上，也可能挂在代理的参数桥上。桥的子 Actor 改参数就会重建，
	// 所以只存桥，点击时再顺 桥 → 组件 → 子 Actor 现找。
	TArray<UObject*> Outers;
	PropertyHandle->GetOuterObjects(Outers);
	TWeakObjectPtr<UObject> Owner = Outers.Num() > 0 ? Outers[0] : nullptr;
	const auto ResolvePlanet = [Owner]() -> AVoxelPlanetActor*
	{
		UObject* Object = Owner.Get();
		if (AVoxelPlanetActor* Actor = Cast<AVoxelPlanetActor>(Object))
		{
			return Actor;
		}
		if (const UPlanetBodyChildComponent* Component = Object ? Object->GetTypedOuter<UPlanetBodyChildComponent>() : nullptr)
		{
			return Cast<AVoxelPlanetActor>(Component->GetChildActor());
		}
		return nullptr;
	};

	HeaderRow
	.NameContent()[PropertyHandle->CreatePropertyNameWidget()]
	.ValueContent().HAlign(HAlign_Fill)
	[
		SNew(SButton)
		.HAlign(HAlign_Center)
		.Text(FText::FromString(TEXT("立即烘焙")))
		.ToolTipText(FText::FromString(TEXT("忽略磁盘缓存，强制重跑一遍地质烘焙")))
		.IsEnabled_Lambda([ResolvePlanet]() { return ResolvePlanet() != nullptr; })
		.OnClicked_Lambda([ResolvePlanet]()
		{
			if (AVoxelPlanetActor* Actor = ResolvePlanet())
			{
				Actor->BakeNow();
			}
			return FReply::Handled();
		})
	];
}
#endif
