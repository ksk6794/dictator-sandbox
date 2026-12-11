#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyController.h"
#include "SandboxBodyBehaviour.h"

/**
 * What the body feels of its contacts (the controller's audit, point 9): each frame's hit, the press and the reactions they start
 * (Frame, once a tick, was the controller's FeelFrame) and every contact the mesh reports (OnHit, the controller's OnBodyHit forwards to
 * it), with the state only they keep. It reads the rest of the body through the controller, as its behaviours do.
 */
class FSandboxBodyFeel final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("body.feel"); }
	virtual bool IsActive() const override { return true; }

	void Frame(double DeltaTime);
	void OnHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit);
	/** When the contact that is going on (felt within the flinch's window) began, s; -1 with none going on. */
	double ContactUnderWayBeganS() const;
	/** What the contact that is going on has brought as hits so far, N*s. */
	double ContactUnderWayHitNs() const { return EventHitNs.Size(); }

private:
	double FrameSlowNs = 0.0;
	/**
	 * Doubling over: what the contact that is going on has brought into the belly from the front, N*s, when
	 * the belly last felt it, whether that contact has doubled the body over already; until when the pose is
	 * held and how much of it is on now; counts for whoever measures.
	 */
	double BellyHitNs = 0.0;
	double BellyFeltS = 0.0;
	bool bBellyDoubled = false;
	/** A knockdown: what the contact that is going on has brought onto the head, N*s, when the head last felt it, whether it has felled the body already; counts for whoever measures. */
	double HeadHitNs = 0.0;
	double HeadFeltS = 0.0;
	bool bHeadFelled = false;
	/** The felt force smoothed over reactions.pressure_s, N: what an impulse has to exceed to be a hit. */
	FVector PressureN = FVector::ZeroVector;
	TArray<FVector> RecentContactN;
	/** The force and moment of each of the last frames, for SustainedN, oldest overwritten first. */
	TArray<FVector> RecentForceN;
	TArray<FVector2D> RecentMomentNCm;
	int32 RecentNext = 0;
	FString LeadTripWhy;
	/** getup.strict_release: the hit felt while the pull fades after an attempt, not yet judged (summed as a get-up's flinch is), N*s. */
	FVector FadeHitNs = FVector::ZeroVector;
	double FadeHitStartedS = -1.0;
	/** Hits (impulse beyond the pressure) received since HitStartedS, added up: a blow delivered over several frames is one hit. */
	FVector HitImpulseNs = FVector::ZeroVector;
	double HitStartedS = 0.0;
	/** The same sum kept for the stream of events, which counts hits in every state; fear, the brace and the look at a blow read it too. */
	FVector EventHitNs = FVector::ZeroVector;
	/** When something was last felt, whether the hit of that contact has been told, and whether its force has stopped rising since. */
	double EventFeltS = 0.0;
	/** When the contact EventHitNs sums began, s (-1 before the first): one contact is one hit, as the event's sum counts it. */
	double EventBeganS = -1.0;
	bool bEventHitTold = false;
	bool bEventRiseOver = false;
	double DoubledFromS = -1.0;
	FVector ChosenHitNs = FVector::ZeroVector;
	double ChosenFeltS = -1.0e9;
	double ChosenStartS = -1.0e9;
	/** When anything was last felt, and when the contact felt now began: after a window with nothing felt (balance.chosen_step_push). */
	double ChosenTouchS = -1.0e9;
	double ChosenContactS = -1.0e9;
	/** When the last blow that asks for a chosen step landed: a second one within reactions.second_blow_within_s, on a body that staggers, fells it. */
	double LastUpperBlowS = -1.0e9;
	bool bChosenAsked = false;
	double LegFeltS[2] = { -1.0e9, -1.0e9 };
	double LegStartS[2] = { -1.0e9, -1.0e9 };
	/**
	 * L2 (reactions.knee_give; FR-64): a blow from behind at a knee makes that leg give: its hip's and knee's muscles are
	 * weak for a while (KneeGiveScale), by how hard the blow was (KneeGiveAmount, 0 to 1, since KneeGiveS), and the body's
	 * weight does the rest: a dip and a step after a light blow, a fall after a hard one. One contact's sum a leg
	 * (KneeHitNs since KneeFeltS).
	 */
	double KneeHitNs[2] = { 0.0, 0.0 };
	double KneeFeltS[2] = { -1.0e9, -1.0e9 };
	double KneeStartS[2] = { -1.0e9, -1.0e9 };
	/** FR-46 by speed (reactions.sweep_fell_from_mps): the fastest a thing came at each lower leg within one blow, m/s, and when. */
	double LegComesMps[2] = { 0.0, 0.0 };
	double LegComesS[2] = { -1.0e9, -1.0e9 };
	double LegComesStartS[2] = { -1.0e9, -1.0e9 };
	/** A knockdown by speed (reactions.knockdown_head_from_mps): the fastest a thing came at the head within one blow, m/s, and when; the run's largest while upright. */
	double HeadComesMps = 0.0;
	double HeadComesS = -1.0e9;
	double HeadComesStartS = -1.0e9;
	/** A sharp blow on the trunk (reactions.sharp_from_mps): the fastest a thing came at the trunk within one blow, m/s, and when. */
	double TrunkComesMps = 0.0;
	double TrunkComesS = -1.0e9;
	double TrunkComesStartS = -1.0e9;
	/** Decision 501: the fastest a thing with weight came at the head within one blow, m/s, and when. */
	double HeadThingComesMps = 0.0;
	double HeadThingComesS = -1.0e9;
	double HeadThingComesStartS = -1.0e9;
	/** Decision 507: how fast a thing with weight came at a leg, m/s, within the flinch's window, and when. */
	double LegThingComesMps = 0.0;
	double LegThingComesS = -1.0e9;
	double LegThingComesStartS = -1.0e9;
	/** Decision 515: how fast a thing with weight that no hand holds came at the trunk, m/s, within the flinch's window, and when. */
	double TrunkThingComesMps = 0.0;
	double TrunkThingComesS = -1.0e9;
	double TrunkThingComesStartS = -1.0e9;
	/** Decision 519 (reactions.sharp_arm_thing_ns): how fast a free thing came at an arm, when, and when that blow began. */
	double ArmThingComesMps = 0.0;
	double ArmThingComesS = -1.0e9;
	double ArmThingComesStartS = -1.0e9;
	/** Decision 520 (reactions.sharp_trunk_light_ns): how fast a light free thing came at the trunk, when, and when that blow began. */
	double TrunkLightComesMps = 0.0;
	double TrunkLightComesS = -1.0e9;
	double TrunkLightComesStartS = -1.0e9;
};
