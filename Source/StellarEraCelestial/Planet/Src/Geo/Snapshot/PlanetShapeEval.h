// 密度求值核：体素线程每次挖掘调用 ~10⁹ 次，只许 inline 算术，不许虚函数、分配、日志。
#pragma once
#include "CoreMinimal.h"
#include "GeoNoise.h"
#include "PlanetSnapshot.h"

namespace PlanetShapeEval
{
	FORCEINLINE double SurfaceRadius(const FPlanetSnapshot& S, const FVector3f& Dir)
	{
		return S.R0 + (S.Elevation.Res > 0 ? double(S.Elevation.Sample(Dir)) : 0.0);
	}

	/** 细节噪声高度（体素），∈ [-Amplitude, Amplitude]。比 2 个采样步长还细的层淡出：
	 *  粗 LOD 采不到它们，硬加只会在网格上走样。 */
	FORCEINLINE double DetailHeight(const FGeoSurfaceDetail& D, const FVector3f& Dir, double R0, int32 LOD)
	{
		if (!D.IsActive()) { return 0.0; }
		const double Step = double(1ll << FMath::Clamp(LOD, 0, 40));
		// 噪声坐标 = 球面点 / 最粗波长：单位球上的 3D 噪声没有立方体面接缝。
		const FVector3d Base = FVector3d(Dir) * (R0 / double(D.Wavelength));
		double Sum = 0.0, Norm = 0.0, Amp = 1.0, Lambda = double(D.Wavelength), Freq = 1.0;
		for (int32 i = 0; i < D.Octaves; ++i)
		{
			Norm += Amp;
			const double W = FMath::Clamp((Lambda / Step - 2.0) * 0.5, 0.0, 1.0);
			if (W > 0.0)
			{
				Sum += Amp * W * double(GeoNoise::Value3(GeoHash::Combine(D.Seed, uint64(i)), FVector3f(Base * Freq)));
			}
			Amp *= 0.5; Lambda *= 0.5; Freq *= 2.0;
		}
		return Norm > 0.0 ? double(D.Amplitude) * Sum / Norm : 0.0;
	}

	FORCEINLINE double SurfaceRadius(const FPlanetSnapshot& S, const FGeoSurfaceDetail& D, const FVector3f& Dir, int32 LOD)
	{
		return SurfaceRadius(S, Dir) + DetailHeight(D, Dir, S.R0, LOD);
	}

	FORCEINLINE float Value(const FPlanetSnapshot& S, const FVector3d& P)
	{
		const double D = P.Size();
		const FVector3f Dir = D > 1e-6 ? FVector3f(P / D) : FVector3f::UpVector;
		return float((D - SurfaceRadius(S, Dir)) / double(S.DensityScale));
	}

	FORCEINLINE float Value(const FPlanetSnapshot& S, const FGeoSurfaceDetail& Detail, const FVector3d& P, int32 LOD)
	{
		const double D = P.Size();
		const FVector3f Dir = D > 1e-6 ? FVector3f(P / D) : FVector3f::UpVector;
		return float((D - SurfaceRadius(S, Detail, Dir, LOD)) / double(S.DensityScale));
	}

	/** 盒内到球心的最近 / 最远距离分别配地表上 / 下界，得到保守区间。Pad = 细节噪声振幅。 */
	FORCEINLINE FGeoRange ValueRange(const FPlanetSnapshot& S, const FVector3d& BoxMin, const FVector3d& BoxMax, double Pad = 0.0)
	{
		const FVector3d Near(FMath::Clamp(0.0, BoxMin.X, BoxMax.X), FMath::Clamp(0.0, BoxMin.Y, BoxMax.Y), FMath::Clamp(0.0, BoxMin.Z, BoxMax.Z));
		const FVector3d Far(FMath::Max(FMath::Abs(BoxMin.X), FMath::Abs(BoxMax.X)),
			FMath::Max(FMath::Abs(BoxMin.Y), FMath::Abs(BoxMax.Y)), FMath::Max(FMath::Abs(BoxMin.Z), FMath::Abs(BoxMax.Z)));
		const double Scale = double(S.DensityScale);
		return { float((Near.Size() - S.MaxSurfaceRadius - Pad) / Scale), float((Far.Size() - S.MinSurfaceRadius + Pad) / Scale) };
	}
}
