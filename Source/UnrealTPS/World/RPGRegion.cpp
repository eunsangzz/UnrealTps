#include "RPGRegion.h"
#include "Components/BoxComponent.h"

ARPGRegion::ARPGRegion()
{
	Bounds = CreateDefaultSubobject<UBoxComponent>(TEXT("RegionBounds"));
	SetRootComponent(Bounds);
	Bounds->SetBoxExtent(FVector(2500, 5000, 2000));
	Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bounds->SetGenerateOverlapEvents(false);
}
bool ARPGRegion::ContainsPosition(FVector Position) const
{
	const FVector Local = Bounds->GetComponentTransform().InverseTransformPosition(Position).GetAbs();
	const FVector Extent = Bounds->GetUnscaledBoxExtent();
	return Local.X <= Extent.X && Local.Y <= Extent.Y && Local.Z <= Extent.Z;
}
