// 按高程分色：验收大陆形状用，不是最终美术。海陆分界、陆架、高地一眼可辨。
#pragma once
#include "CoreMinimal.h"

namespace PlanetDebugColor
{
	/** E：高程（体素，相对 R0）；ShelfBottom：陆架底部高程（负数）。 */
	inline FColor FromElevation(float E, float OceanDepth, float LandHeight, float ShelfBottom)
	{
		const auto Mix = [](const FLinearColor& A, const FLinearColor& B, float T)
		{
			return FMath::Lerp(A, B, FMath::Clamp(T, 0.f, 1.f)).ToFColor(false);
		};
		static const FLinearColor Abyss(0.02f, 0.05f, 0.25f), Deep(0.05f, 0.15f, 0.45f), Shallow(0.25f, 0.6f, 0.85f);
		static const FLinearColor Sand(0.85f, 0.8f, 0.55f), Plain(0.25f, 0.55f, 0.2f), High(0.5f, 0.35f, 0.2f), Peak(0.9f, 0.9f, 0.9f);
		if (E < ShelfBottom)
		{
			return Mix(Deep, Abyss, (ShelfBottom - E) / FMath::Max(OceanDepth + ShelfBottom, 1.f));
		}
		if (E <= 0.f)
		{
			return Mix(Shallow, Deep, E / FMath::Min(ShelfBottom, -1.f));
		}
		const float T = E / FMath::Max(LandHeight, 1.f);
		if (T < 0.04f) { return Mix(Sand, Plain, T / 0.04f); }
		if (T < 0.6f) { return Mix(Plain, High, (T - 0.04f) / 0.56f); }
		return Mix(High, Peak, (T - 0.6f) / 0.4f);
	}

	/** 地表格带（绝对高程，米）：色带按真实高度切，不随星球起伏等比放大。
	 *  本关陆地中位约 15 km、p90 约 35 km，砂/岩/雪按这几个分位定；换星球只改这几个常数。 */
	namespace SurfaceBandsM
	{
		constexpr float SandTop = 600.f;
		constexpr float RockStart = 25000.f;
		constexpr float RockEnd = 40000.f;
		constexpr float SnowStart = 40000.f;
		constexpr float SnowEnd = 55000.f;
	}

	/** 地表正式配色（绝对高程，米）。海陆/海深的分带与调试色一致。 */
	inline FColor FromElevationMeters(float E, float OceanDepth, float ShelfBottom)
	{
		const auto Mix = [](const FLinearColor& A, const FLinearColor& B, float T)
		{
			return FMath::Lerp(A, B, FMath::Clamp(T, 0.f, 1.f)).ToFColor(false);
		};
		static const FLinearColor Abyss(0.02f, 0.05f, 0.25f), Deep(0.05f, 0.15f, 0.45f), Shallow(0.25f, 0.6f, 0.85f);
		static const FLinearColor Sand(0.85f, 0.8f, 0.55f), Plain(0.25f, 0.55f, 0.2f), High(0.5f, 0.35f, 0.2f), Peak(0.9f, 0.9f, 0.9f);
		if (E < ShelfBottom)
		{
			return Mix(Deep, Abyss, (ShelfBottom - E) / FMath::Max(OceanDepth + ShelfBottom, 1.f));
		}
		if (E <= 0.f)
		{
			return Mix(Shallow, Deep, E / FMath::Min(ShelfBottom, -1.f));
		}
		if (E < SurfaceBandsM::SandTop) { return Mix(Sand, Plain, E / SurfaceBandsM::SandTop); }
		if (E < SurfaceBandsM::RockStart) { return Plain.ToFColor(false); }
		if (E < SurfaceBandsM::RockEnd)
		{
			return Mix(Plain, High, (E - SurfaceBandsM::RockStart) / FMath::Max(SurfaceBandsM::RockEnd - SurfaceBandsM::RockStart, 1.f));
		}
		if (E < SurfaceBandsM::SnowEnd)
		{
			return Mix(High, Peak, (E - SurfaceBandsM::SnowStart) / FMath::Max(SurfaceBandsM::SnowEnd - SurfaceBandsM::SnowStart, 1.f));
		}
		return Peak.ToFColor(false);
	}
}
