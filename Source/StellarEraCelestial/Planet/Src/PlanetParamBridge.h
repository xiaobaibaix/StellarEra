#pragma once

#include "CoreMinimal.h"
#include "ChildActorParamBridge.h"
#include "GeoBakeCache.h"
#include "PlanetParamBridge.generated.h"

class UPlanetRecipe;
class UMaterialInterface;

/** 天体代理的子 Actor 类型；存在桥上，逐实例可选。 */
UENUM(BlueprintType)
enum class ECelestialBodyKind : uint8
{
	Planet UMETA(DisplayName = "行星"),
	Star UMETA(DisplayName = "恒星"),
};

/**
 * 天体代理的参数桥，行星与恒星共用：行星是形状 / 地质 / 渲染 / 大气 / 云 / 天光，恒星只有网格缩放。
 * 只做一个桥类：桥必须由 CreateDefaultSubobject 创建，实例上换不了对象，所以类型靠 Kind 切换。
 */
UCLASS(EditInlineNew, DefaultToInstanced)
class STELLARERACELESTIAL_API UPlanetParamBridge : public UChildActorParamBridge
{
	GENERATED_BODY()

public:
	// 只读：类型由代理子类（AStarProxyActor / APlanetProxyActor）决定；字段保留供旧实例反序列化。
	UPROPERTY(VisibleAnywhere, Category = "Celestial")
	ECelestialBodyKind Kind = ECelestialBodyKind::Planet;

	// ── Star ──
	UPROPERTY(EditAnywhere, Category = "Star", meta = (DisplayName = "MeshScale", ClampMin = "0.001", EditCondition = "Kind == ECelestialBodyKind::Star"))
	float MeshScale = 1.f;

	// ── Shape ──
	UPROPERTY(EditAnywhere, Category = "Planet|Shape", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "RadiusMeters", ClampMin = "1.0"))
	float RadiusMeters = 1000.f;

	UPROPERTY(EditAnywhere, Category = "Planet|Shape", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "VoxelSize", ClampMin = "0.01"))
	float VoxelSize = 100.f;

	// ── Geo ──
	/** 占位属性：画成「立即烘焙」按钮，点了才烘焙子行星（改参数只读缓存）。 */
	UPROPERTY(EditAnywhere, Transient, Category = "Planet|Geo", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "立即烘焙"))
	FGeoBakeNowAction BakeNowAction;

	UPROPERTY(EditAnywhere, Category = "Planet|Geo", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "GeoRecipe"))
	TObjectPtr<UPlanetRecipe> GeoRecipe;

	UPROPERTY(EditAnywhere, Category = "Planet|Geo", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "CacheKey"))
	FString CacheKey;

	// ── Surface ──
	/** 地表风格 = M_PlanetSurface 的材质实例；空 = MI_PlanetSurface_Earth。 */
	UPROPERTY(EditAnywhere, Category = "Planet|Surface", meta = (DisplayName = "SurfaceMaterial"))
	TObjectPtr<UMaterialInterface> SurfaceMaterial;

	// ── Render ──
	UPROPERTY(EditAnywhere, Category = "Planet|Render", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "MaxLOD", ClampMin = "0", ClampMax = "26"))
	int32 MaxLOD = 6;

	UPROPERTY(EditAnywhere, Category = "Planet|Render", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "InvokerLODToSet", ClampMin = "0", ClampMax = "26"))
	int32 InvokerLODToSet = 0;

	UPROPERTY(EditAnywhere, Category = "Planet|Render", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "InvokerLODRange", ClampMin = "0"))
	float InvokerLODRange = 1000.f;

	// ── Atmosphere ──
	UPROPERTY(EditAnywhere, Category = "Planet|Atmosphere", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "AtmosphereHeightRatio", ClampMin = "0.0"))
	float AtmosphereHeightRatio = 0.09f;

	UPROPERTY(EditAnywhere, Category = "Planet|Atmosphere", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "RayleighScaleHeightRatio", ClampMin = "0.0"))
	float RayleighScaleHeightRatio = 0.008f;

	UPROPERTY(EditAnywhere, Category = "Planet|Atmosphere", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "MieScaleHeightRatio", ClampMin = "0.0"))
	float MieScaleHeightRatio = 0.0015f;

	UPROPERTY(EditAnywhere, Category = "Planet|Atmosphere", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "AtmosphereAmbient", ClampMin = "0.0"))
	float AtmosphereAmbient = 0.02f;

	UPROPERTY(EditAnywhere, Category = "Planet|Atmosphere", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "SunIntensity"))
	FLinearColor SunIntensity = FLinearColor(14.0f, 14.0f, 14.0f, 1.0f);

	UPROPERTY(EditAnywhere, Category = "Planet|Atmosphere", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "DragAccelerationAtKmPerSecond", ClampMin = "0.0"))
	float DragAccelerationAtKmPerSecond = 10.0f;

	UPROPERTY(EditAnywhere, Category = "Planet|Atmosphere", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "AtmosphereEnabled"))
	bool bAtmosphereEnabled = true;

	// ── Clouds ──
	UPROPERTY(EditAnywhere, Category = "Planet|Clouds", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "CloudsEnabled"))
	bool bCloudsEnabled = true;

	UPROPERTY(EditAnywhere, Category = "Planet|Clouds", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "CloudBaseRatio", ClampMin = "0.0"))
	float CloudBaseRatio = 0.02f;

	UPROPERTY(EditAnywhere, Category = "Planet|Clouds", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "CloudTopRatio", ClampMin = "0.0"))
	float CloudTopRatio = 0.07f;

	UPROPERTY(EditAnywhere, Category = "Planet|Clouds", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "CloudCoverage", ClampMin = "0.0", ClampMax = "1.0"))
	float CloudCoverage = 0.45f;

	UPROPERTY(EditAnywhere, Category = "Planet|Clouds", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "CloudOpticalDepth", ClampMin = "0.0"))
	float CloudOpticalDepth = 6.0f;

	UPROPERTY(EditAnywhere, Category = "Planet|Clouds", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "CloudNoiseScale", ClampMin = "0.0"))
	float CloudNoiseScale = 8.0f;

	UPROPERTY(EditAnywhere, Category = "Planet|Clouds", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "CloudDetailScale", ClampMin = "0.0"))
	float CloudDetailScale = 24.0f;

	UPROPERTY(EditAnywhere, Category = "Planet|Clouds", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "CloudDetailStrength", ClampMin = "0.0", ClampMax = "1.0"))
	float CloudDetailStrength = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Planet|Clouds", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "CloudDriftPerSecond"))
	float CloudDriftPerSecond = 0.02f;

	UPROPERTY(EditAnywhere, Category = "Planet|Clouds", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "CloudBrightness", ClampMin = "0.0"))
	float CloudBrightness = 1.0f;

	// ── SkyLight ──
	UPROPERTY(EditAnywhere, Category = "Planet|SkyLight", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "CubeResolution", ClampMin = "4", ClampMax = "64"))
	int32 CubeResolution = 16;

	UPROPERTY(EditAnywhere, Category = "Planet|SkyLight", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "UpdateIntervalSeconds", ClampMin = "0.0"))
	float UpdateIntervalSeconds = 0.2f;

	UPROPERTY(EditAnywhere, Category = "Planet|SkyLight", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "SpaceSkyRadiance"))
	FLinearColor SpaceSkyRadiance = FLinearColor(0.008f, 0.010f, 0.020f, 1.0f);

	UPROPERTY(EditAnywhere, Category = "Planet|SkyLight", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "BrightnessScale", ClampMin = "0.0"))
	float BrightnessScale = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Planet|SkyLight", meta = (EditCondition = "Kind == ECelestialBodyKind::Planet", DisplayName = "UpdateInEditorWorld"))
	bool bUpdateInEditorWorld = true;

	//~ Begin UChildActorParamBridge Interface
	virtual void ApplyToChild(AActor* Child) override;
	virtual void PullFromChild(AActor* Child) override;
	virtual bool SupportsChild(const AActor* Child) const override;
	//~ End UChildActorParamBridge Interface

	bool IsStar() const { return Kind == ECelestialBodyKind::Star; }
};
