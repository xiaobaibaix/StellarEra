#include "Misc/AutomationTest.h"
#include "PlanetShapeEval.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace PlanetSurfaceDetailTestsPrivate
{
	FGeoSurfaceDetail MakeEarthDetail()
	{
		// 地球尺寸：R = 12756200 体素（50 cm），默认配方参数。
		return FGeoSurfaceDetail::Make(5.0e-5f, 1.5e-3f, 8, 12756200.0, 1337);
	}

	FVector3f RandomDir(FRandomStream& Rng)
	{
		return FVector3f(Rng.GetUnitVector());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetSurfaceDetailBoundedTest, "StellarEra.Geo.SurfaceDetail.BoundedAndDeterministic",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPlanetSurfaceDetailBoundedTest::RunTest(const FString& Parameters)
{
	using namespace PlanetSurfaceDetailTestsPrivate;
	const FGeoSurfaceDetail D = MakeEarthDetail();
	const double R0 = 12756200.0;
	FRandomStream Rng(7);
	double MaxAbs = 0.0;
	for (int32 i = 0; i < 2000; ++i)
	{
		const FVector3f Dir = RandomDir(Rng);
		const double H = PlanetShapeEval::DetailHeight(D, Dir, R0, 0);
		MaxAbs = FMath::Max(MaxAbs, FMath::Abs(H));
		if (H != PlanetShapeEval::DetailHeight(D, Dir, R0, 0))
		{
			AddError(TEXT("同一方向两次求值结果不同"));
			return false;
		}
	}
	// 值域填充（ValueRange 的 Pad）依赖这条上界，越界会被插件判空跳块。
	TestTrue(TEXT("细节高度不超过振幅"), MaxAbs <= double(D.Amplitude) + 1e-3);
	TestTrue(TEXT("细节确实有起伏（不是空转）"), MaxAbs > double(D.Amplitude) * 0.1);
	TestEqual(TEXT("关掉后为 0"), PlanetShapeEval::DetailHeight(FGeoSurfaceDetail(), FVector3f::UpVector, R0, 0), 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetSurfaceDetailLODFadeTest, "StellarEra.Geo.SurfaceDetail.FadesAtCoarseLOD",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPlanetSurfaceDetailLODFadeTest::RunTest(const FString& Parameters)
{
	using namespace PlanetSurfaceDetailTestsPrivate;
	const FGeoSurfaceDetail D = MakeEarthDetail();
	const double R0 = 12756200.0;
	// 最粗波长 ≈ 19134 体素；LOD 14 步长 16384 > 波长/2，所有层都该淡出。
	FRandomStream Rng(11);
	for (int32 i = 0; i < 200; ++i)
	{
		const FVector3f Dir = RandomDir(Rng);
		if (PlanetShapeEval::DetailHeight(D, Dir, R0, 14) != 0.0)
		{
			AddError(TEXT("比采样步长细的层没有淡出"));
			return false;
		}
	}
	// 相邻方向（隔 1 体素）高度差应远小于振幅：噪声连续，不会拼出台阶。
	double MaxJump = 0.0;
	for (int32 i = 0; i < 500; ++i)
	{
		const FVector3f Dir = RandomDir(Rng);
		const FVector3f Tan = FVector3f::CrossProduct(Dir, FVector3f(0.3f, 0.7f, 0.1f)).GetSafeNormal();
		// 64 体素：再小就低于 float 方向的分辨率，两点重合会让测试空转。
		const FVector3f Dir2 = (Dir + Tan * float(64.0 / R0)).GetSafeNormal();
		MaxJump = FMath::Max(MaxJump, FMath::Abs(PlanetShapeEval::DetailHeight(D, Dir, R0, 0) - PlanetShapeEval::DetailHeight(D, Dir2, R0, 0)));
	}
	TestTrue(FString::Printf(TEXT("64 体素间距的高度跳变 %.3f 应 < 振幅的 10%%"), MaxJump), MaxJump < double(D.Amplitude) * 0.1);
	TestTrue(TEXT("相邻点确实不同（不是空转）"), MaxJump > 0.0);
	return true;
}

#endif
