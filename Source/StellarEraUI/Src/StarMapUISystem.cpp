// Copyright Voxel Plugin SAS. All Rights Reserved.

#include "StarMapUISystem.h"

#include "CosmosOrbitComponent.h"
#include "CosmosSimulationSubsystem.h"
#include "CosmosTypes.h"
#include "StarMapPicking.h"
#include "StarMapRigComponent.h"
#include "StellarEraHUD.h"
#include "VoxelPlanetActor.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

bool UStarMapUISystem::BuildBodyInfo(AActor* Body, FStarMapBodyInfo& OutInfo)
{
	OutInfo = FStarMapBodyInfo();
	if (!IsValid(Body))
	{
		return false;
	}

	// 代理预制体下挂着天体：N 体身份在代理上，显示名/半径取天体本体。
	const AActor* Visual = UCosmosSimulationSubsystem::ResolveBodyVisualActor(Body);
	const UCosmosOrbitComponent* Orbit =
		UCosmosSimulationSubsystem::ResolveDrivingOrbit(Body);
	if (!Orbit || !Visual)
	{
		return false;
	}

	OutInfo.Name = Visual->GetActorNameOrLabel();
	OutInfo.MassEarth = Orbit->MassEarth;
	OutInfo.MassSolar = CosmosMass::EarthMassToSolarMass(Orbit->MassEarth);
	OutInfo.SimulatorIndex = Orbit->SimulatorIndex;
	OutInfo.bReceivesForces = Orbit->bReceivesForces;
	OutInfo.bExertsGravity = Orbit->IsGravitySource();

	// 位置/速度按需换算：优先用运行期子系统的标定与求解器速度；编辑器世界
	// 没有子系统，标定退回 CDO 配置，速度退回初速。
	const UCosmosSimulationSubsystem* CosmosSubsystem = nullptr;
	double CmPerAu = 0.0;
	if (const UWorld* World = Body->GetWorld())
	{
		CosmosSubsystem = World->GetSubsystem<UCosmosSimulationSubsystem>();
		if (CosmosSubsystem)
		{
			CmPerAu = CosmosSubsystem->CentimetersPerAu;
		}
	}
	if (CmPerAu <= 0.0)
	{
		CmPerAu = GetDefault<UCosmosSimulationSubsystem>()->CentimetersPerAu;
	}

	OutInfo.PositionAu = CmPerAu > 0.0
		? Body->GetActorLocation() / CmPerAu
		: FVector::ZeroVector;

	OutInfo.VelocityKmPerSecond = Orbit->InitialVelocityKmPerSecond;
	if (CosmosSubsystem && OutInfo.SimulatorIndex != INDEX_NONE)
	{
		OutInfo.VelocityKmPerSecond = CosmosSpeed::AuPerYearToKilometerPerSecond(
			CosmosSubsystem->GetBodyVelocityGameUnits(OutInfo.SimulatorIndex));
	}

	double RadiusCm = 0.0;
	if (const AVoxelPlanetActor* Planet = Cast<AVoxelPlanetActor>(Visual))
	{
		RadiusCm = Planet->GetSurfaceRadiusCm();
	}
	else
	{
		RadiusCm = double(Body->GetSimpleCollisionRadius());
	}

	OutInfo.RadiusKm = RadiusCm / CosmosConstants::CentimetersPerKilometer;
	OutInfo.SurfaceGravityMps2 =
		ComputeSurfaceGravityMps2(OutInfo.MassEarth, OutInfo.RadiusKm);

	if (OutInfo.SimulatorIndex != INDEX_NONE)
	{
		if (const UWorld* World = Body->GetWorld())
		{
			if (const UCosmosSimulationSubsystem* Subsystem =
				World->GetSubsystem<UCosmosSimulationSubsystem>())
			{
				OutInfo.OrbitalPeriodYears =
					Subsystem->GetOrbitalPeriodYears(OutInfo.SimulatorIndex);
			}
		}
	}

	return true;
}

double UStarMapUISystem::ComputeSurfaceGravityMps2(double MassEarth, double RadiusKm)
{
	if (!FMath::IsFinite(MassEarth) || !FMath::IsFinite(RadiusKm) ||
		MassEarth <= 0.0 || RadiusKm <= 0.0)
	{
		return 0.0;
	}

	const double MassKg =
		MassEarth * CosmosMass::EarthMass * CosmosConstants::SolarMassToKilogram;
	const double RadiusCm = RadiusKm * CosmosConstants::CentimetersPerKilometer;

	// G_SI 的单位是 cm³/(kg·s²)；除以 100 换成 m/s²。
	return CosmosConstants::GravitationalConstant_SI * MassKg /
		(RadiusCm * RadiusCm) / 100.0;
}

TArray<FString> UStarMapUISystem::FormatBodyInfoLines(const FStarMapBodyInfo& Info)
{
	TArray<FString> Lines;
	Lines.Reserve(9);

	// 第一行是标题（名字），DrawBodyPanel 把它画成金色标题。
	Lines.Add(Info.Name);

	if (FMath::IsFinite(Info.MassEarth) && Info.MassEarth > 0.0)
	{
		Lines.Add(FString::Printf(TEXT("质量        %.4g M⊕（%.4g M☉）"),
			Info.MassEarth, Info.MassSolar));
	}
	else
	{
		Lines.Add(TEXT("质量        —"));
	}

	Lines.Add(FString::Printf(TEXT("位置        (%.4f, %.4f, %.4f) AU"),
		Info.PositionAu.X, Info.PositionAu.Y, Info.PositionAu.Z));

	Lines.Add(FString::Printf(TEXT("速度        %.3f km/s"),
		Info.VelocityKmPerSecond.Size()));

	if (FMath::IsFinite(Info.OrbitalPeriodYears) && Info.OrbitalPeriodYears > 0.0)
	{
		Lines.Add(FString::Printf(TEXT("轨道周期    %.3f 年"),
			Info.OrbitalPeriodYears));
	}
	else
	{
		Lines.Add(TEXT("轨道周期    未知"));
	}

	if (FMath::IsFinite(Info.RadiusKm) && Info.RadiusKm > 0.0)
	{
		Lines.Add(FString::Printf(TEXT("半径        %.1f km"), Info.RadiusKm));
	}
	else
	{
		Lines.Add(TEXT("半径        —"));
	}

	if (FMath::IsFinite(Info.SurfaceGravityMps2) && Info.SurfaceGravityMps2 > 0.0)
	{
		Lines.Add(FString::Printf(TEXT("表面引力    %.3f m/s²（%.3f g）"),
			Info.SurfaceGravityMps2, Info.SurfaceGravityMps2 / 9.80665));
	}
	else
	{
		Lines.Add(TEXT("表面引力    —"));
	}

	Lines.Add(Info.SimulatorIndex == INDEX_NONE
		? TEXT("Simulator   #-1（未注册）")
		: FString::Printf(TEXT("Simulator   #%d"), Info.SimulatorIndex));

	Lines.Add(FString::Printf(TEXT("受力        %s    引力源    %s"),
		Info.bReceivesForces ? TEXT("是") : TEXT("否"),
		Info.bExertsGravity ? TEXT("是") : TEXT("否")));

	return Lines;
}

void UStarMapUISystem::Draw(AStellarEraHUD& Hud, APlayerController& PlayerController)
{
	const FVector2D ViewportSize = Hud.GetViewportSize();
	if (ViewportSize.X <= 0.0 || ViewportSize.Y <= 0.0)
	{
		return;
	}

	const UWorld* World = Hud.GetWorld();
	UCosmosSimulationSubsystem* Subsystem = World
		? World->GetSubsystem<UCosmosSimulationSubsystem>()
		: nullptr;
	if (!Subsystem)
	{
		return;
	}

	// 拾取容差住在星图 rig 上；不在星图 / 没挂 rig 时退回默认值。
	const APawn* ViewedPawn = PlayerController.GetPawn();
	const UStarMapRigComponent* Rig =
		ViewedPawn ? ViewedPawn->FindComponentByClass<UStarMapRigComponent>() : nullptr;

	AActor* Selected = Subsystem->GetSelectedBody();

	FVector2D MousePosition = FVector2D::ZeroVector;
	double MouseX = 0.0;
	double MouseY = 0.0;
	const bool bHasMouse = PlayerController.GetMousePosition(MouseX, MouseY);
	if (bHasMouse)
	{
		MousePosition = FVector2D(MouseX, MouseY);
	}
	const bool bMouseInside = bHasMouse &&
		MousePosition.X >= 0.0 && MousePosition.Y >= 0.0 &&
		MousePosition.X <= ViewportSize.X && MousePosition.Y <= ViewportSize.Y;

	// 拾取本身在 Pawns（星图输入组件与这里共用同一份）；容差取 rig 上的值，
	// 没挂 rig 时退回默认值。
	AActor* Hovered = nullptr;
	if (bMouseInside)
	{
		const float PixelTolerance = Rig
			? Rig->GetSelectionPixelRadius()
			: StarMapPicking::DefaultPixelTolerance;
		Hovered = StarMapPicking::PickBodyUnderScreenPosition(
			World, &PlayerController, MousePosition, PixelTolerance);
	}

	// 选中面板：贴天体投影中心右侧。中心不在视口内就不画。
	if (IsValid(Selected))
	{
		FStarMapScreenCandidate Candidate;
		const bool bProjected =
			StarMapPicking::MakeScreenCandidate(&PlayerController, Selected, Candidate);
		const FVector2D Center = Candidate.ScreenPosition;
		const float RadiusPx = Candidate.ScreenRadiusPx;
		const bool bCenterInside =
			Center.X >= 0.0 && Center.Y >= 0.0 &&
			Center.X <= ViewportSize.X && Center.Y <= ViewportSize.Y;

		if (bProjected && bCenterInside)
		{
			FStarMapBodyInfo Info;
			if (BuildBodyInfo(Selected, Info))
			{
				DrawBodyPanel(Hud, Info, Center, RadiusPx, ViewportSize);
			}
		}
	}

	// 悬停面板：贴鼠标右侧；悬停的正是选中天体时不重复弹。
	if (bMouseInside && IsValid(Hovered) && Hovered != Selected)
	{
		FStarMapBodyInfo Info;
		if (BuildBodyInfo(Hovered, Info))
		{
			DrawBodyPanel(Hud, Info, MousePosition, 0.f, ViewportSize);
		}
	}
}

void UStarMapUISystem::DrawBodyPanel(
	AStellarEraHUD& Hud,
	const FStarMapBodyInfo& Info,
	const FVector2D& AnchorPx,
	float AnchorRadiusPx,
	const FVector2D& ViewportSizePx)
{
	UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
	if (!Font)
	{
		return;
	}

	const TArray<FString> Lines = FormatBodyInfoLines(Info);
	if (Lines.Num() == 0)
	{
		return;
	}

	constexpr float TextScale = 1.f;
	constexpr float Padding = 10.f;
	constexpr float LineSpacing = 4.f;
	constexpr float SeparatorSpacing = 6.f;
	constexpr float Gap = 12.f;
	constexpr float Margin = 8.f;

	const FString& Title = Lines[0];

	float TitleWidth = 0.f;
	float TitleHeight = 0.f;
	Hud.GetTextSize(Title, TitleWidth, TitleHeight, Font, TextScale);

	float ContentWidth = TitleWidth;
	float LineHeight = 0.f;
	for (int32 Index = 1; Index < Lines.Num(); ++Index)
	{
		float LineWidth = 0.f;
		float ThisHeight = 0.f;
		Hud.GetTextSize(Lines[Index], LineWidth, ThisHeight, Font, TextScale);
		ContentWidth = FMath::Max(ContentWidth, LineWidth);
		LineHeight = FMath::Max(LineHeight, ThisHeight);
	}

	const int32 BodyLineCount = Lines.Num() - 1;
	const float PanelWidth = ContentWidth + Padding * 2.f;
	const float PanelHeight = Padding * 2.f + TitleHeight
		+ SeparatorSpacing * 2.f + 1.f
		+ BodyLineCount * (LineHeight + LineSpacing);

	const FStarMapPanelRect Rect = StarMapPanelLayout::PlacePanelBesideAnchor(
		AnchorPx, AnchorRadiusPx,
		FVector2D(PanelWidth, PanelHeight), ViewportSizePx, Gap, Margin);

	const FLinearColor Background(0.f, 0.f, 0.f, 0.65f);
	const FLinearColor Gold(1.f, 0.85f, 0.30f, 1.f);
	const FLinearColor White(1.f, 1.f, 1.f, 1.f);

	Hud.DrawRect(Background, Rect.X, Rect.Y, Rect.W, Rect.H);
	Hud.DrawRect(Gold, Rect.X, Rect.Y, Rect.W, 1.f);
	Hud.DrawRect(Gold, Rect.X, Rect.Y + Rect.H - 1.f, Rect.W, 1.f);
	Hud.DrawRect(Gold, Rect.X, Rect.Y, 1.f, Rect.H);
	Hud.DrawRect(Gold, Rect.X + Rect.W - 1.f, Rect.Y, 1.f, Rect.H);

	float CursorY = Rect.Y + Padding;
	Hud.DrawText(Title, Gold, Rect.X + Padding, CursorY, Font, TextScale);
	CursorY += TitleHeight + SeparatorSpacing;

	Hud.DrawRect(Gold, Rect.X + Padding, CursorY, Rect.W - Padding * 2.f, 1.f);
	CursorY += 1.f + SeparatorSpacing;

	for (int32 Index = 1; Index < Lines.Num(); ++Index)
	{
		Hud.DrawText(Lines[Index], White, Rect.X + Padding, CursorY, Font, TextScale);
		CursorY += LineHeight + LineSpacing;
	}
}
