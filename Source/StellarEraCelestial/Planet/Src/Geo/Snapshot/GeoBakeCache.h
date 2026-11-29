// 烘焙快照的 Content 资产缓存：命中就跳过烘焙；烘焙后标脏，关编辑器时静默落盘。
#pragma once
#include "CoreMinimal.h"

#include "UObject/Object.h"
#include "GeoBakeCache.generated.h"

class AActor;
struct FPlanetSnapshot;

/** 占位属性类型：编辑器里由属性行定制渲染成「立即烘焙」按钮。 */
USTRUCT()
struct STELLARERACELESTIAL_API FGeoBakeNowAction
{
	GENERATED_BODY()
};

UCLASS()
class STELLARERACELESTIAL_API UGeoBakeCache : public UObject
{
	GENERATED_BODY()

public:
#if WITH_EDITORONLY_DATA
	UPROPERTY() int32 FormatVersion = 0;
	UPROPERTY() int64 ConfigHash = 0;
	UPROPERTY() int32 RadiusVoxels = 0;
	/** SerializePlanetSnapshot 的产物。 */
	UPROPERTY() TArray<uint8> Blob;
#endif
};

namespace GeoBakeCache
{
	/** 每颗星一个包：/Game/Code/Planet/BakeCache/PC_<关卡>_<Actor>。 */
	STELLARERACELESTIAL_API FString PackagePathFor(const AActor& Actor);

	/** 稳定键版本：代理预制体由调用方给定键，避免依赖挂接/命名时机。 */
	STELLARERACELESTIAL_API FString PackagePathFor(const AActor& Actor, const FString& KeyOverride);

	/** 版本、配置哈希、半径全等才命中；命中返回快照，否则 nullptr。 */
	STELLARERACELESTIAL_API TSharedPtr<const FPlanetSnapshot> Load(const FString& PackagePath, int64 ConfigHash, int32 RadiusVoxels);

	/** 只校验版本与半径、不管配置哈希：参数改了还没重烘时拿它顶着显示旧地形。 */
	STELLARERACELESTIAL_API TSharedPtr<const FPlanetSnapshot> LoadStale(const FString& PackagePath, int32 RadiusVoxels);

	/** 写进缓存资产并标脏（不立即落盘）。 */
	STELLARERACELESTIAL_API void Store(const FString& PackagePath, const FPlanetSnapshot& Snapshot, int64 ConfigHash, int32 RadiusVoxels);

	/** 保存所有脏的缓存包（关编辑器时调用）；返回保存数量。 */
	STELLARERACELESTIAL_API int32 SaveDirty();
}
