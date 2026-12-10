#pragma once

#include "CoreMinimal.h"
#include "Components/PrimitiveComponent.h"
#include "SandboxPropComponent.generated.h"

class UBodySetup;

/**
 * The body of a scenario's thing that is made of several boxes (a table: its top and four legs): one rigid body with
 * the boxes (or a turned thing's capsules) as its collision shapes, whose origin is the thing's own. It has no look of its own (the stage hangs a
 * cube mesh on it for each box). A thing of a single box is a UBoxComponent as before.
 */
UCLASS()
class SANDBOXCHARACTER_API USandboxPropComponent : public UPrimitiveComponent
{
	GENERATED_BODY()

public:
	/** Before the component is registered: the boxes' middles and edges, cm, from the component's origin. */
	void SetBoxes(const TArray<TPair<FVector, FVector>>& InBoxes);
	/** Before the component is registered: a thing turned round its x (decision 495), each point a distance along x and the radius
	 * there, cm; a capsule between each two points, of their mean radius. */
	void SetProfile(const TArray<FVector2D>& InProfile);

	/**
	 * Once the component simulates: a resistance to rolling (item 5 of the owner's list of 8 December 2026, the bounce and the roll),
	 * the coefficient a rolling thing's speed falls by per second, in g (a ball's on a hard floor is about 0.01). While the thing
	 * touches something, a torque of Coefficient * m * g * RadiusCm turns against its spin, less once it turns slower than a probe's
	 * threshold. The solver has none of its own: a thing that rolls on a capsule rolls on until something stops it, and its spin's
	 * damping slows a rolling thing by a share of its speed, which leaves it creeping for seconds. 0: none, and no tick.
	 */
	void SetRollResistance(double Coefficient, double RadiusCm);

	USandboxPropComponent();
	virtual UBodySetup* GetBodySetup() override { return Setup; }
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UFUNCTION()
	void OnTouch(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	double RollResistance = 0.0;
	double RollRadiusCm = 0.0;
	/** A contact event came in the step just ended. */
	bool bTouched = false;

	UPROPERTY(Transient)
	TObjectPtr<UBodySetup> Setup;

	FBox LocalBox = FBox(ForceInit);
};
