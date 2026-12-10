#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"
#include "SandboxPoseRig.h"

/** Decision 202 (getup.table_palms): what an attempt begun with its palms on a tabletop keeps, and decision 212's step under it. */
struct FSandboxTablePalmsRun
{
	/** In the phase before the clip, its palms coming onto the tabletop; the attempt began so (kept while its clip runs). */
	bool bPalming = false;
	bool bTabled = false;
	double StartedS = -1.0;
	/** Each palm: on the tabletop (placed), being let go, the point of the palm's middle on it, the fingers' way, when it was placed. */
	bool bPlaced[2] = { false, false };
	bool bReleasing[2] = { false, false };
	FVector PalmCm[2] = { FVector::ZeroVector, FVector::ZeroVector };
	FVector AlongWorld[2] = { FVector::ZeroVector, FVector::ZeroVector };
	FVector WristCm[2] = { FVector::ZeroVector, FVector::ZeroVector };
	/** How far above the surface each palm comes first. cm. */
	double ApproachCm[2] = { 0.0, 0.0 };
	/** Where each wrist goes first, up clear of the tabletop (decision 209). */
	FVector LiftCm[2] = { FVector::ZeroVector, FVector::ZeroVector };
	/** When each palm first lay on the surface (-1: not yet). */
	double OnS[2] = { -1.0, -1.0 };
	double TopZ = 0.0;
	/** The pose the body lay in (each posed bone's local rotation), held under the palms while they come. */
	TArray<FSandboxPoseBone> Lay;
	bool bLayHeld = false;
	/** Where each body lay as the palms began (world): the carry holds it there while they come. */
	TMap<FName, FTransform> LayBodies;
	/**
	 * Decision 212 (getup.table_step): the foot that steps under the body in the push (-1: none yet), its way from where it stood to
	 * where it is set down flat, when it began, its last target, the trunk's way over the floor, and whether it is placed or let go.
	 */
	int32 StepSide = INDEX_NONE;
	bool bStepPlaced = false;
	bool bStepReleasing = false;
	double StepStartS = -1.0;
	FVector StepFrom = FVector::ZeroVector;
	FVector StepTo = FVector::ZeroVector;
	FVector StepTarget = FVector::ZeroVector;
	FVector StepAlong = FVector::ZeroVector;
	bool Any() const { return bPalming || bPlaced[0] || bPlaced[1] || bReleasing[0] || bReleasing[1] || bLayHeld || bStepPlaced || bStepReleasing; }
};

/**
 * Decisions 202 and 212 (getup.table_palms, getup.table_push, getup.table_step): a body that lies over a surface with its feet on the
 * floor lays its palms on the tabletop under its shoulders and pushes up from them, the back foot stepping under it; the palms placed,
 * lowered, pressed and let go, the pose it lay in held under them while they come, the arms' muscles and the carry's share on those
 * arms. Made always: the get-up, the carry, the tone and the other users of the arms read it.
 */
class FSandboxTablePalms final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("getup.table_palms"); }
	virtual bool IsActive() const override { return Run.Any(); }
	virtual void Tick(double DeltaTime) override {}

	const FSandboxTablePalmsRun& State() const { return Run; }
	/** How much stronger the muscle of an arm whose palm lies on the tabletop is (1 for every other muscle: exact). */
	virtual double StrengthScale(FName ChildBone) const override;
	/**
	 * AQ-14 (getup.table_palm_*): a palming arm's strength: weak on its way (table_palm_travel_strength), up to table_palm_strength over
	 * table_palm_on_s once its palm lies on the table (OnAtS, below 0 not yet), by the arm's placement's weight.
	 */
	static double PalmArmStrength(double ElapsedS, double OnAtS, double OnS, double TravelStrength, double OnStrength, double Weight)
	{
		const double OnShare = OnAtS >= 0.0 && OnS > 0.0 ? FMath::SmoothStep(0.0, 1.0, FMath::Clamp((ElapsedS - OnAtS) / OnS, 0.0, 1.0)) : OnAtS >= 0.0 ? 1.0 : 0.0;
		const double Strength = FMath::Lerp(TravelStrength, OnStrength, OnShare);
		return 1.0 + (Strength - 1.0) * Weight;
	}
	/** The carry's share left to a body of an arm whose palm lies on the tabletop (1 for every other body: exact). */
	double CarryShare(FName Bone) const;
	/**
	 * Where each palm would lie on a fixed surface under its shoulder (false for a side without one), the fingers' way along it, and the
	 * surface's height. Read only. The get-up asks it before a clip.
	 */
	bool Find(double FloorZ, FVector OutPalm[2], FVector OutAlong[2], bool bOutSide[2], double& OutTopZ) const;
	/** The attempt begun with its palms on the tabletop (the state entered, counted as an attempt). */
	bool Begin(const FVector Palms[2], const FVector Alongs[2], const bool bSides[2], double TopZ, FString& OutError);

private:
	/** The palms followed every tick (placed, lowered, pressed, let go), and the phase before the clip ended in time. */
	void Update(double DeltaTime);
	/** A palm on the tabletop let go over getup.table_release_s, its turn with it. */
	void ReleasePalm(int32 Side);
	/** The get-up has ended (stood, given up): every palm still on the tabletop let go, the pose it lay in let go. */
	void End();
	/** Decision 212 (getup.table_step): the step of the back foot under the body in the push, followed every tick; and its release. */
	void TickStep(double DeltaTime);
	void ReleaseFootStep();

	FSandboxTablePalmsRun Run;
	/** Decision 212: each foot's ways in its own frame where the reference pose stands it flat (along toward the ball, the sole down), and the ankle's range; read once. */
	bool FootAxesSet[2] = { false, false };
	FVector FootAlongLocal[2] = { FVector::ZeroVector, FVector::ZeroVector };
	FVector FootDownLocal[2] = { FVector::ZeroVector, FVector::ZeroVector };
	FSandboxJointLimits FootLimits[2];
};
