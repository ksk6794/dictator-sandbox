#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyController.h"
#include "SandboxBodyBehaviour.h"

/**
 * The muscles as the solver gets them (the controller's audit, point 9): their strength and damping from the tuning, the tone asked of
 * them, the eases of strength, the weight each joint carries and its torque, the knee that gives, the surface the feet stand on and the
 * pushes collected and given to the bodies. The controller's RequestTone forwards to it.
 */
class FSandboxBodyMuscles final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("body.muscles"); }
	virtual bool IsActive() const override { return true; }

	/**
	 * The weight torques (FSandboxWeightTorques): what the world pushes each body with is collected from the solver's own
	 * contacts after every substep, and each tick every muscle whose group has a share is asked for its torque on top of
	 * its spring. A muscle's drive acts between two bodies of the character: nothing is added to the body as a whole.
	 */
	void UpdateWeight(double DeltaTime);
	/**
	 * What the assist wants of an upright body, as the legs and the trunk can give it: the horizontal force on the pelvis
	 * (N), the torque on the pelvis, the chest and the head together (N*m), and each trunk joint's part of it by muscle.
	 */
	void InternalAssist(FVector& OutForceN, FVector& OutTorqueNm, TMap<int32, FVector>& OutJointNm) const;
	/** Follows the level asked for, and hands the controls the strengths while they change. */
	void UpdateTone(double DeltaTime);
	void RequestTone(ESandboxTone Level, double Seconds);
	void PushTuningToControls();
	/** Hands a muscle's weight torque to its drive. */
	void GiveWeightTorque(const USandboxBodyController::FMuscle& Muscle);
	/** How much of the swinging leg's own strength is left in a leg that has landed (balance.land_ease_s): 1 at the landing to 0. */
	double LandShare(FName ChildBone) const;
	/** How far the muscles have gone over from the strengths they had to those of the fall (balance.fall_ease_s). */
	double FallEaseShare() const;
	/** Hands the controls the strengths that go over in time, while they do. */
	void UpdateStrengthEases();
	/** bAtOnce: as a state is entered, the share as it is now (a stagger a hit began has its hold from its first frame); else it comes back over assist.stagger_hold_fade_s. */
	void UpdateStaggerHold(bool bAtOnce);
	/** Strength of a muscle group right now, as a fraction of its tuning: below 1 while a hit's weakening runs (a flinch, the stagger after it, a lying flinch, a hit while getting up) and while the get-up's muscles come up. */
	double MuscleScale(ESandboxMuscleGroup Group) const;
	/** The share of its strength a muscle has left for a knee that gives: 1 (exactly) for every muscle but the hip's and the knee's of a leg that gives now. */
	double KneeGiveScale(FName ChildBone) const;
	/** Audit 10 (life.neck_reflex): how far the head is turned from where the target pose has it, both seen from the chest, degrees. */
	double HeadOffTargetDeg() const;
	/** Collects the world's pushes of one substep; called by the solver after it. */
	void AddPushes(double SubstepS);
	void StartCollectingPushes();
	void StopCollectingPushes();
	void ApplySurface();

private:
	/** The head held steady (reactions.head_steady_damping): whether the neck's damping was raised last tick, so that a hit drops it at once. */
	bool bHeadSteadied = false;
	/**
	 * The surface of the body's bodies (surface.*): one physical material for the feet and one for the rest, made
	 * here and given to every body as its override. Held here because nothing else keeps them alive.
	 */
	UPROPERTY(Transient)
	TObjectPtr<UPhysicalMaterial> SurfaceMaterial;
	UPROPERTY(Transient)
	TObjectPtr<UPhysicalMaterial> FeetSurfaceMaterial;
	/** The surface values the bodies have now; nothing is touched while the tuning's are the same. */
	FSandboxSurfaceTuning AppliedSurface;
	bool bSurfaceApplied = false;
	/** AQ-4: the solver's iteration counts PushTuningToControls last set on every body (position, velocity, projection); -1 none. */
	int32 PushedIterations[3] = { -1, -1, -1 };
	/** AQ-4: how many controls PushTuningToControls handed new values in its last pass, and over the run: its passes, those that
	 *  handed nothing and the controls handed. */
	int32 LastPushedControls = 0;
	/** What PushTuningToControls last handed each muscle's and assist's control (Physics Control's types are the source's alone). */
	TSharedPtr<struct FSandboxPushedControls> PushedData;
	/**
	 * The tone each group has now (stiffness and damping factors), what it goes to, and a level asked for from outside
	 * until a time (RequestTone). It follows with tone.rise_s up and tone.fall_s down: no strength jumps.
	 */
	double ToneStiffness[5] = { 1.0, 1.0, 1.0, 1.0, 1.0 };
	double ToneDamping[5] = { 1.0, 1.0, 1.0, 1.0, 1.0 };
	double AskedToneUntilS = 0.0;
	bool bToneMoving = false;
	/**
	 * R4, the arms and the neck (tone.relaxed_joints.*): how far each group's joints are a person's relaxed ones now, 0 to 1,
	 * following the tone's times; stays 0 while every factor is 1.
	 */
	double RelaxShare[5] = { 0.0, 0.0, 0.0, 0.0, 0.0 };
	/** Collected since the last tick, by body instance: the impulse (N*s), and its place times its size (N*s*cm). */
	TArray<FVector> PushImpulseNs;
	TArray<FVector> PushMomentNsCm;
	TArray<double> PushSizeNs;
	FDelegateHandle PushHandle;
	/** Each group's share as it is now: it follows the tuning's with the smoothing, and never jumps with a state. */
	double WeightShareNow[5] = { 0.0, 0.0, 0.0, 0.0, 0.0 };
	double StaggerHoldAtS = 0.0;
	/** The weight's share on each foot and its place under it (weight_legs_by 1), smoothed. */
	double FootPushN[2] = { 0.0, 0.0 };
	FVector2D FootPushAt[2] = { FVector2D::ZeroVector, FVector2D::ZeroVector };
	/** R4 (assist.internal_hips): each standing leg's share of the upright torque given by the legs, following the floor's push on its foot. */
	double HipShare[2] = { 0.0, 0.0 };
};
