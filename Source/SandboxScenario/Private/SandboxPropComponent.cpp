#include "SandboxPropComponent.h"

#include "Engine/World.h"
#include "PhysicsEngine/BodySetup.h"

USandboxPropComponent::USandboxPropComponent()
{
	// Ticks only with a rolling resistance, before the physics step that the resistance's torque is for.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void USandboxPropComponent::SetRollResistance(double Coefficient, double RadiusCm)
{
	RollResistance = FMath::Max(0.0, Coefficient);
	RollRadiusCm = FMath::Max(0.0, RadiusCm);
	if (RollResistance > 0.0 && RollRadiusCm > 0.0)
	{
		// Its contact events, which a prop asks for already (FScenarioStage::SpawnProps).
		OnComponentHit.AddUniqueDynamic(this, &USandboxPropComponent::OnTouch);
		SetComponentTickEnabled(true);
	}
}

void USandboxPropComponent::OnTouch(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	bTouched = true;
}

void USandboxPropComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const bool bWasTouched = bTouched;
	bTouched = false;
	FBodyInstance* Body = GetBodyInstance();
	const UWorld* World = GetWorld();
	if (!bWasTouched || !World || !Body || !Body->IsValidBodyInstance() || !Body->IsInstanceSimulatingPhysics() || DeltaTime <= 0.0f)
	{
		return;
	}
	const FVector Spin = Body->GetUnrealWorldAngularVelocityInRadians();
	const double Rate = Spin.Size();
	// Under this the torque fades with the spin, so that it slows a thing to rest and does not turn it back (a probe's threshold,
	// not tuning: a thing that turns this slowly on a radius of 3 cm moves 1.5 cm/s).
	constexpr double FadeBelowRadS = 0.5;
	if (Rate < UE_KINDA_SMALL_NUMBER)
	{
		return;
	}
	double Torque = RollResistance * Body->GetBodyMass() * FMath::Abs(World->GetGravityZ()) * RollRadiusCm * FMath::Min(1.0, Rate / FadeBelowRadS);
	// Never more than stops the spin in this frame about the thing's easiest axis.
	const FVector Inertia = Body->GetBodyInertiaTensor();
	Torque = FMath::Min(Torque, Inertia.GetMin() * Rate / DeltaTime);
	Body->AddTorqueInRadians(-Spin / Rate * Torque, /*bAllowSubstepping*/ true, /*bAccelChange*/ false);
}

void USandboxPropComponent::SetBoxes(const TArray<TPair<FVector, FVector>>& InBoxes)
{
	Setup = NewObject<UBodySetup>(this);
	Setup->CollisionTraceFlag = CTF_UseSimpleAsComplex;
	Setup->bNeverNeedsCookedCollisionData = true;
	LocalBox = FBox(ForceInit);
	for (const TPair<FVector, FVector>& Each : InBoxes)
	{
		FKBoxElem Box(Each.Value.X, Each.Value.Y, Each.Value.Z);
		Box.Center = Each.Key;
		Setup->AggGeom.BoxElems.Add(Box);
		LocalBox += FBox(Each.Key - Each.Value * 0.5, Each.Key + Each.Value * 0.5);
	}
	Setup->InvalidatePhysicsData();
	Setup->CreatePhysicsMeshes();
}

void USandboxPropComponent::SetProfile(const TArray<FVector2D>& InProfile)
{
	Setup = NewObject<UBodySetup>(this);
	Setup->CollisionTraceFlag = CTF_UseSimpleAsComplex;
	Setup->bNeverNeedsCookedCollisionData = true;
	LocalBox = FBox(ForceInit);
	for (int32 Index = 0; Index + 1 < InProfile.Num(); ++Index)
	{
		const FVector2D& A = InProfile[Index];
		const FVector2D& B = InProfile[Index + 1];
		const float Radius = static_cast<float>(0.5 * (A.Y + B.Y));
		// A capsule's own axis is its z: turned onto the thing's x.
		FKSphylElem Capsule(Radius, static_cast<float>(FMath::Abs(B.X - A.X)));
		Capsule.Center = FVector(0.5 * (A.X + B.X), 0.0, 0.0);
		Capsule.Rotation = FRotator(90.0, 0.0, 0.0);
		Setup->AggGeom.SphylElems.Add(Capsule);
	}
	for (const FVector2D& Point : InProfile)
	{
		LocalBox += FBox(FVector(Point.X - Point.Y, -Point.Y, -Point.Y), FVector(Point.X + Point.Y, Point.Y, Point.Y));
	}
	Setup->InvalidatePhysicsData();
	Setup->CreatePhysicsMeshes();
}

FBoxSphereBounds USandboxPropComponent::CalcBounds(const FTransform& LocalToWorld) const
{
	return FBoxSphereBounds(LocalBox.IsValid ? LocalBox : FBox(FVector(-1.0), FVector(1.0))).TransformBy(LocalToWorld);
}
