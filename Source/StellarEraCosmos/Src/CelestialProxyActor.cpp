#include "CelestialProxyActor.h"

#include "Components/SphereComponent.h"
#include "PlanetBodyChildComponent.h"
#include "PlanetParamBridge.h"
#include "PlanetSunLightComponent.h"

ACelestialProxyActor::ACelestialProxyActor()
{
	BodyChild = CreateDefaultSubobject<UPlanetBodyChildComponent>(TEXT("BodyChild"));
	BodyChild->SetupAttachment(MassBody);
}

AStarProxyActor::AStarProxyActor()
{
	BodyChild->LockKind(ECelestialBodyKind::Star);
}

APlanetProxyActor::APlanetProxyActor()
{
	BodyChild->LockKind(ECelestialBodyKind::Planet);
	SunLightDriver = CreateDefaultSubobject<UPlanetSunLightComponent>(TEXT("SunLightDriver"));
}
