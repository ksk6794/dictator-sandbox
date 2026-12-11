#include "SandboxBodyFeel.h"
#include "SandboxBodyGaze.h"
#include "SandboxBodyPalms.h"
#include "SandboxBodyStateFlow.h"
#include "SandboxBodyClips.h"
#include "SandboxBodyController.h"
#include "SandboxBodyProbe.h"
#include "Behaviours/SandboxStir.h"
#include "Behaviours/SandboxStepper.h"
#include "Behaviours/SandboxPullWalk.h"
#include "Behaviours/SandboxCarryAim.h"
#include "Behaviours/SandboxGetUp.h"
#include "Behaviours/SandboxFall.h"
#include "Behaviours/SandboxCover.h"
#include "Behaviours/SandboxFear.h"
#include "Behaviours/SandboxKnockdownFace.h"
#include "SandboxBodyShared.h"
#include "Behaviours/SandboxHurtTrunk.h"
#include "Behaviours/SandboxHurtLeg.h"
#include "Behaviours/SandboxBellyHold.h"
#include "Behaviours/SandboxFaceHold.h"
#include "Behaviours/SandboxVary.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsEngine/BodyInstance.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"
#include "SandboxUnits.h"

using SandboxBodyShared::IsTrunkBone;

void FSandboxBodyFeel::Frame(double DeltaTime)
{
	SANDBOX_SCOPE(FeelFrame);
	const FSandboxReactionTuning& Reactions = Body.Tuning.Reactions;
	const FVector Felt = Body.FrameImpulseNs;
	// Decision 522: a trip felt in this frame's contacts drops the lead here.
	if (Body.bLeadTripDue)
	{
		Body.bLeadTripDue = false;
		if (Body.IsClipLed())
		{
			Body.PartBodyClips->DropClipLead(LeadTripWhy);
		}
	}

	// The hit: what this frame brought beyond the pressure felt so far. A blow is all hit; a hand that keeps
	// pressing is hit only while its force rises, and its pressure alone makes nobody flinch.
	FVector HitNs = Felt - PressureN * DeltaTime;
	// Decision 199 (reactions.hit_by_speed): of it only the share that came at the body fast enough to strike is a hit; the rest is a
	// press (it stays in what is felt, the pressure and the press that holds a get-up back).
	if (Body.Tuning.Reactions.HitBySpeed > 0.5 && Body.FrameSizeNs > 0.0 && FrameSlowNs > 0.0)
	{
		HitNs *= FMath::Clamp(1.0 - FrameSlowNs / Body.FrameSizeNs, 0.0, 1.0);
	}
	// A sharp blow on the trunk (reactions.sharp_from_mps): a thing that came at the trunk fast is felt by the reactions as a hit of at
	// least sharp_ns, graded by its speed; what the body is pushed by stays what the contact gave (only this sum, which the reactions read).
	if (Reactions.SharpFromMps > 0.0 && Reactions.SharpFullMps > Reactions.SharpFromMps && !Felt.IsZero() && (HitNs | Felt) > 0.0 &&
		IsTrunkBone(Body.FrameBone) && Body.ElapsedS - TrunkComesS <= Body.Tuning.Thresholds.FlinchWindowS && TrunkComesMps > Reactions.SharpFromMps)
	{
		const double Grade = FMath::SmoothStep(0.0, 1.0, (TrunkComesMps - Reactions.SharpFromMps) / (Reactions.SharpFullMps - Reactions.SharpFromMps));
		const double Least = Reactions.SharpNs * Grade;
		const FVector Before = Body.ElapsedS - EventFeltS > Body.Tuning.Thresholds.FlinchWindowS ? FVector::ZeroVector : EventHitNs;
		const double Short = Least - (Before + HitNs).Size();
		if (Short > 0.0)
		{
			UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: a sharp blow of %.1f N*s on %s at %.1f m/s, felt as %.1f N*s at %.3f s"), (Before + HitNs).Size(),
				*Body.FrameBone.ToString(), TrunkComesMps, Least, Body.ElapsedS);
			HitNs = HitNs.GetSafeNormal() * (HitNs.Size() + Short);
		}
	}
	// Decision 515 (reactions.sharp_trunk_thing_ns): a thing with weight that no hand drives and that came at the trunk fast is felt as a
	// hit of at least sharp_trunk_thing_ns, graded by its speed as the fist's above; what the body is pushed by stays what the contact gave.
	if (Reactions.SharpTrunkThingNs > 0.0 && Reactions.SharpFullMps > Reactions.SharpFromMps && !Felt.IsZero() && (HitNs | Felt) > 0.0 &&
		IsTrunkBone(Body.FrameBone) && Body.ElapsedS - TrunkThingComesS <= Body.Tuning.Thresholds.FlinchWindowS && TrunkThingComesMps > Reactions.SharpFromMps)
	{
		const double Grade = FMath::SmoothStep(0.0, 1.0, (TrunkThingComesMps - Reactions.SharpFromMps) / (Reactions.SharpFullMps - Reactions.SharpFromMps));
		const double Least = Reactions.SharpTrunkThingNs * Grade;
		const FVector Before = Body.ElapsedS - EventFeltS > Body.Tuning.Thresholds.FlinchWindowS ? FVector::ZeroVector : EventHitNs;
		const double Short = Least - (Before + HitNs).Size();
		if (Short > 0.0)
		{
			UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: a thing's sharp blow of %.1f N*s on %s at %.1f m/s, felt as %.1f N*s at %.3f s"), (Before + HitNs).Size(),
				*Body.FrameBone.ToString(), TrunkThingComesMps, Least, Body.ElapsedS);
			HitNs = HitNs.GetSafeNormal() * (HitNs.Size() + Short);
		}
	}
	// Decision 520 (reactions.sharp_trunk_light_ns): the same for a light thing that no hand drives, with its own least.
	if (Reactions.SharpTrunkLightNs > 0.0 && Reactions.SharpFullMps > Reactions.SharpFromMps && !Felt.IsZero() && (HitNs | Felt) > 0.0 &&
		IsTrunkBone(Body.FrameBone) && Body.ElapsedS - TrunkLightComesS <= Body.Tuning.Thresholds.FlinchWindowS && TrunkLightComesMps > Reactions.SharpFromMps)
	{
		const double Grade = FMath::SmoothStep(0.0, 1.0, (TrunkLightComesMps - Reactions.SharpFromMps) / (Reactions.SharpFullMps - Reactions.SharpFromMps));
		const double Least = Reactions.SharpTrunkLightNs * Grade;
		const FVector Before = Body.ElapsedS - EventFeltS > Body.Tuning.Thresholds.FlinchWindowS ? FVector::ZeroVector : EventHitNs;
		const double Short = Least - (Before + HitNs).Size();
		if (Short > 0.0)
		{
			UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: a light thing's sharp blow of %.1f N*s on %s at %.1f m/s, felt as %.1f N*s at %.3f s"), (Before + HitNs).Size(),
				*Body.FrameBone.ToString(), TrunkLightComesMps, Least, Body.ElapsedS);
			HitNs = HitNs.GetSafeNormal() * (HitNs.Size() + Short);
		}
	}
	// Decision 501 (reactions.sharp_head_thing_ns): a thing with weight that came at the head fast is felt by the reactions as a hit of
	// at least sharp_head_thing_ns, graded by its speed as the trunk's above; what the body is pushed by stays what the contact gave.
	if (Reactions.SharpHeadThingNs > 0.0 && Reactions.SharpHeadFullMps > Reactions.SharpHeadFromMps && !Felt.IsZero() && (HitNs | Felt) > 0.0 &&
		Body.GroupOf(Body.FrameBone) == ESandboxMuscleGroup::Neck && Body.ElapsedS - HeadThingComesS <= Body.Tuning.Thresholds.FlinchWindowS &&
		HeadThingComesMps > Reactions.SharpHeadFromMps)
	{
		const double Grade = FMath::SmoothStep(0.0, 1.0, (HeadThingComesMps - Reactions.SharpHeadFromMps) / (Reactions.SharpHeadFullMps - Reactions.SharpHeadFromMps));
		const double Least = Reactions.SharpHeadThingNs * Grade;
		const FVector Before = Body.ElapsedS - EventFeltS > Body.Tuning.Thresholds.FlinchWindowS ? FVector::ZeroVector : EventHitNs;
		const double Short = Least - (Before + HitNs).Size();
		if (Short > 0.0)
		{
			UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: a thing's sharp blow of %.1f N*s on %s at %.1f m/s, felt as %.1f N*s at %.3f s"), (Before + HitNs).Size(),
				*Body.FrameBone.ToString(), HeadThingComesMps, Least, Body.ElapsedS);
			HitNs = HitNs.GetSafeNormal() * (HitNs.Size() + Short);
		}
	}
	// Decision 507 (reactions.sharp_leg_thing_ns): the same for a thing with weight that came at a leg fast.
	if (Reactions.SharpLegThingNs > 0.0 && Reactions.SharpLegFullMps > Reactions.SharpLegFromMps && !Felt.IsZero() && (HitNs | Felt) > 0.0 &&
		Body.GroupOf(Body.FrameBone) == ESandboxMuscleGroup::Legs && Body.ElapsedS - LegThingComesS <= Body.Tuning.Thresholds.FlinchWindowS &&
		LegThingComesMps > Reactions.SharpLegFromMps)
	{
		const double Grade = FMath::SmoothStep(0.0, 1.0, (LegThingComesMps - Reactions.SharpLegFromMps) / (Reactions.SharpLegFullMps - Reactions.SharpLegFromMps));
		const double Least = Reactions.SharpLegThingNs * Grade;
		const FVector Before = Body.ElapsedS - EventFeltS > Body.Tuning.Thresholds.FlinchWindowS ? FVector::ZeroVector : EventHitNs;
		const double Short = Least - (Before + HitNs).Size();
		if (Short > 0.0)
		{
			UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: a thing's sharp blow of %.1f N*s on %s at %.1f m/s, felt as %.1f N*s at %.3f s"), (Before + HitNs).Size(),
				*Body.FrameBone.ToString(), LegThingComesMps, Least, Body.ElapsedS);
			HitNs = HitNs.GetSafeNormal() * (HitNs.Size() + Short);
		}
	}
	// Decision 519 (reactions.sharp_arm_thing_ns): the same for a free thing with weight that came at an arm fast.
	if (Reactions.SharpArmThingNs > 0.0 && Reactions.SharpArmFullMps > Reactions.SharpArmFromMps && !Felt.IsZero() && (HitNs | Felt) > 0.0 &&
		Body.GroupOf(Body.FrameBone) == ESandboxMuscleGroup::Arms && Body.ElapsedS - ArmThingComesS <= Body.Tuning.Thresholds.FlinchWindowS &&
		ArmThingComesMps > Reactions.SharpArmFromMps)
	{
		const double Grade = FMath::SmoothStep(0.0, 1.0, (ArmThingComesMps - Reactions.SharpArmFromMps) / (Reactions.SharpArmFullMps - Reactions.SharpArmFromMps));
		const double Least = Reactions.SharpArmThingNs * Grade;
		const FVector Before = Body.ElapsedS - EventFeltS > Body.Tuning.Thresholds.FlinchWindowS ? FVector::ZeroVector : EventHitNs;
		const double Short = Least - (Before + HitNs).Size();
		if (Short > 0.0)
		{
			UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: a thing's sharp blow of %.1f N*s on %s at %.1f m/s, felt as %.1f N*s at %.3f s"), (Before + HitNs).Size(),
				*Body.FrameBone.ToString(), ArmThingComesMps, Least, Body.ElapsedS);
			HitNs = HitNs.GetSafeNormal() * (HitNs.Size() + Short);
		}
	}
	// A blow: a frame that by itself brings what makes a standing body flinch.
	const bool bBlowFrame = !Felt.IsZero() && HitNs.Size() >= Body.Tuning.Thresholds.FlinchImpulseNs && (HitNs | Felt) > 0.0;
	if (!Felt.IsZero())
	{
		// For whoever listens: a hit in any state, by the rule of the flinch below, on a sum of its own so that
		// telling changes nothing of what the body does.
		// One contact is one hit: a shove of a tenth of a second, or a hand that lands and keeps pressing, is
		// told once, when it has brought as much as makes a standing body flinch; a hand held against the body
		// presses now more and now less, and that is not a row of hits. A new hit is a contact after nothing was
		// felt for the flinch's window, or a blow that lands while something is pressing already: a frame that is
		// a hit by itself, after the force of the hit told before it has stopped rising.
		if (Body.ElapsedS - EventFeltS > Body.Tuning.Thresholds.FlinchWindowS)
		{
			EventHitNs = FVector::ZeroVector;
			bEventHitTold = false;
			Body.bLookContactTold = false;
			Body.HurtLeg->bTold = false;
			Body.HurtTrunk->bTold = false;
			Body.HurtTrunk->bStruckLyingTold = false;
			Body.bRiseHitTold = false;
			Body.Fear->ContactNs = 0.0;
			if (Body.Stir)
			{
				Body.Stir->NewContact();
			}
		}
		EventFeltS = Body.ElapsedS;
		EventHitNs += HitNs;
		// R4 after decision 248 (balance.clip_lead_yield): a contact whose hit reaches clip_lead_drop_ns ends a lead before anything below
		// answers it, so that the knockdowns, the flinch and the balance of this tick are the body's own.
		if (Body.Tuning.Balance.ClipLeadYield > 0.5 && Body.IsClipLed() && EventHitNs.Size() >= Body.Tuning.Balance.ClipLeadDropNs && (EventHitNs | Felt) > 0.0)
		{
			// Decision 274 (balance.clip_lead_finish): the step the clip has under way is finished first, by what the hit leaves of the lead
			// (once: a lead already finishing is dropped by the next such hit).
			const int32 Swinging = Body.Tuning.Balance.ClipLeadFinish > 0.5 && Body.ClipLead.FinishSide == INDEX_NONE ? Body.PartBodyClips->ClipSwingingFoot() : INDEX_NONE;
			// Decision 450 (balance.pull_walk_hit_ends): a pull's walk ends as every lead does, its step finished and not walked on to its stop.
			const bool bPullWalkHit = Body.Tuning.Balance.PullWalkHitEnds > 0.5 && Body.PullWalker->Run.bActive;
			if (bPullWalkHit && !Body.PullWalker->bPullWalkHitEnded)
			{
				Body.PullWalker->bPullWalkHitEnded = true;
				UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: a hit of %.1f N*s on %s at %.3f s ends the walk after the pull"), EventHitNs.Size(), *Body.FrameBone.ToString(), Body.ElapsedS);
			}
			if (Swinging != INDEX_NONE)
			{
				const double FullNs = Body.Tuning.Balance.ClipLeadFinishFullNs;
				const double Kept = FullNs > 0.0 ? 1.0 - FMath::Clamp(EventHitNs.Size() / FullNs, 0.0, 1.0) : 0.0;
				Body.ClipLead.Share *= Kept;
				Body.ClipLead.FinishSide = Swinging;
				Body.ClipLead.FinishUntilS = Body.ElapsedS + Body.Tuning.Balance.ClipLeadFinishMaxS;
				++Body.ClipLeadFinishes;
				if (Body.ClipLeadFinishedS < 0.0)
				{
					Body.ClipLeadFinishedS = Body.ElapsedS;
				}
				// Through the stop only where the clip is chained to one, or is the stop a chain went on to (a walk that loops is let go as its
				// step is down).
				Body.ClipLead.bFinishToStop = Body.Tuning.Balance.ClipLeadFinishToStop > 0.5 && !bPullWalkHit && (!Body.ClipChain.Path.IsEmpty() || Body.ClipLead.bContinued);
				UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: a hit of %.1f N*s on %s at %.3f s: the lead finishes the step of its %s foot with %.2f of its share"),
					EventHitNs.Size(), *Body.FrameBone.ToString(), Body.ElapsedS, Swinging == 0 ? TEXT("left") : TEXT("right"), Body.ClipLead.Share);
			}
			else
			{
				Body.PartBodyClips->DropClipLead(FString::Printf(TEXT("a hit of %.1f N*s on %s"), EventHitNs.Size(), *Body.FrameBone.ToString()));
			}
		}
		// R10, step 4 (behaviour.fear): a contact that is a hit (as large as makes a standing body flinch) raises fear by its whole hit,
		// counted once as its sum grows. The static world never reaches here (OnBodyHit), so the body's own landing is no such hit.
		// Audit 10 (life.stir): the same hit stirs the body, counted the same way.
		if (Body.Stir)
		{
			Body.Stir->FeelContact(EventHitNs.Size());
		}
		if (Body.Tuning.Behaviour.Fear > 0.5 && EventHitNs.Size() >= Body.Tuning.Thresholds.FlinchImpulseNs && EventHitNs.Size() > Body.Fear->ContactNs)
		{
			const double NewNs = EventHitNs.Size() - Body.Fear->ContactNs;
			Body.BehaviourView.FearHits += Body.Fear->ContactNs <= 0.0 ? 1 : 0;
			Body.Fear->ContactNs = EventHitNs.Size();
			Body.BehaviourView.FearHitNs += NewNs;
			Body.Fear->Add(NewNs * Body.Tuning.Behaviour.FearPerNs, true);
		}
		if (bEventHitTold && (HitNs | Felt) <= 0.0)
		{
			bEventRiseOver = true;
		}
		const bool bFirstOfContact = !bEventHitTold && EventHitNs.Size() >= Body.Tuning.Thresholds.FlinchImpulseNs && (EventHitNs | Felt) > 0.0;
		const bool bBlowIntoContact = bEventHitTold && bBlowFrame && bEventRiseOver;
		// A hit braces the body after the reflex's delay (N3). The brace is a tone, so it comes and goes by the tone's own time.
		if (Body.Tuning.Tone.BraceFromNs > 0.0 && (bBlowIntoContact ? HitNs : EventHitNs).Size() >= Body.Tuning.Tone.BraceFromNs && (bFirstOfContact || bBlowIntoContact) &&
			Body.States.Now != ESandboxBodyState::Lying && Body.States.Now != ESandboxBodyState::Falling)
		{
			if (Body.BraceUntilS < Body.ElapsedS)
			{
				Body.BraceFromS = Body.ElapsedS + FMath::Max(Body.Tuning.Tone.BraceDelayS, Body.Tuning.Reactions.ReflexDelayS);
			}
			Body.BraceUntilS = Body.ElapsedS + Body.Tuning.Tone.BraceDelayS + Body.Tuning.Tone.BraceHoldS;
		}
		// Audit 10 (life.hurt_leg): a hit on a leg of a body on its feet hurts that leg for a while. By a crossing of its own, as the
		// look's below: a hit is told when its contact's sum reaches thresholds.flinch_impulse_ns, and a kick that arrives over several
		// frames is told under hurt_leg_from_ns and not again.
		const bool bHurtContact = !Body.HurtLeg->bTold && EventHitNs.Size() >= Body.Tuning.Life.HurtLegFromNs && (EventHitNs | Felt) > 0.0;
		if (bHurtContact)
		{
			Body.HurtLeg->bTold = true;
		}
		const bool bHurtBlow = bBlowIntoContact && HitNs.Size() >= Body.Tuning.Life.HurtLegFromNs;
		if (Body.Tuning.Life.HurtLeg > 0.5 && (bHurtContact || bHurtBlow) && Body.IsUpright() && Body.States.Now != ESandboxBodyState::GetUp &&
			Body.GroupOf(Body.FrameBone) == ESandboxMuscleGroup::Legs)
		{
			const int32 Side = Body.BoneTable.SideOf(Body.FrameBone);
			const FSandboxSensedBody* Leg = Side >= 0 ? Body.SenseBody(Body.FrameBone) : nullptr;
			if (Leg && Leg->IsValidBodyInstance())
			{
				const FTransform LegNow = Leg->GetUnrealWorldTransform();
				FVector Out = -(bHurtBlow ? HitNs : EventHitNs).GetSafeNormal2D();
				if (Out.IsNearlyZero())
				{
					Out = (Body.FramePointCm - Leg->GetCOMPosition()).GetSafeNormal2D();
				}
				Body.HurtLeg->LegSide = Side;
				Body.HurtLeg->AtS = Body.ElapsedS;
				Body.HurtLeg->StruckBone = Body.FrameBone;
				Body.HurtLeg->PlaceLocal = LegNow.InverseTransformPositionNoScale(Body.FramePointCm);
				Body.HurtLeg->OutLocal = LegNow.InverseTransformVectorNoScale(Out);
				Body.HurtLeg->bTried = false;
				++Body.BehaviourView.HurtLegs;
				UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: a hit of %.1f N*s on %s hurts the %s leg at %.3f s"), (bHurtBlow ? HitNs : EventHitNs).Size(),
					*Body.FrameBone.ToString(), Side == 0 ? TEXT("left") : TEXT("right"), Body.ElapsedS);
			}
		}
		// Audit 10 (life.hurt_trunk): a hit on the chest or a shoulder of a body on its feet is a place a hand goes to afterwards.
		// By a crossing of its own, as the hurt leg's above. From the front only: a hand does not reach its own back.
		const bool bTrunkContact = !Body.HurtTrunk->bTold && EventHitNs.Size() >= Body.Tuning.Life.HurtTrunkFromNs && (EventHitNs | Felt) > 0.0;
		if (bTrunkContact)
		{
			Body.HurtTrunk->bTold = true;
		}
		const bool bTrunkBlow = bBlowIntoContact && HitNs.Size() >= Body.Tuning.Life.HurtTrunkFromNs;
		if (Body.Tuning.Life.HurtTrunk > 0.5 && (bTrunkContact || bTrunkBlow) && Body.IsUpright() && Body.States.Now != ESandboxBodyState::GetUp)
		{
			static const FName Places[] = { FName(TEXT("spine_03")), FName(TEXT("spine_04")), FName(TEXT("spine_05")), FName(TEXT("clavicle_l")),
				FName(TEXT("clavicle_r")), FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
			const FSandboxSensedBody* Place = MakeArrayView(Places).Contains(Body.FrameBone) ? Body.SenseBody(Body.FrameBone) : nullptr;
			const FVector Out = -(bTrunkBlow ? HitNs : EventHitNs).GetSafeNormal2D();
			// Fixed: "from the front" is a blow that came from within about 70 degrees of where the trunk faces.
			constexpr double FrontMost = 0.35;
			if (Place && Place->IsValidBodyInstance() && (Out | Body.TrunkForward().GetSafeNormal2D()) > FrontMost)
			{
				const FTransform PlaceNow = Place->GetUnrealWorldTransform();
				Body.HurtTrunk->StruckBone = Body.FrameBone;
				Body.HurtTrunk->AtS = Body.ElapsedS;
				Body.HurtTrunk->PlaceLocal = PlaceNow.InverseTransformPositionNoScale(Body.FramePointCm);
				Body.HurtTrunk->OutLocal = PlaceNow.InverseTransformVectorNoScale(Out);
				Body.HurtTrunk->bTried = false;
				Body.HurtTrunk->bStruckLying = false;
			}
		}
		// Decision 517 (life.hurt_trunk_lying): a lying body struck on the belly or the chest from above, by a crossing of its own at a
		// line of its own (under the cover's, so that the hits the cover does not answer are answered). The way out of the place is the
		// blow's back along it, not flattened: a body on its back is struck from above. Nothing but the crossing's flag with the switch at 0.
		// Fixed: a light thing's blow is lifted to be felt as exactly reactions.sharp_trunk_light_ns (decision 520), the same 15 N*s as
		// this line, and the lifted figure comes out a rounding either side of it: the box thrown at a lying chest laid a hand on it or
		// not by a friction 0.00001 apart (AQ-22's two failing scenarios, 10 December 2026). A thousandth of a newton-second is no blow.
		constexpr double LyingFromRoundingNs = 1.0e-3;
		const double LyingFromNs = Body.Tuning.Life.HurtTrunkLyingFromNs - LyingFromRoundingNs;
		const bool bLyingTrunkContact = !Body.HurtTrunk->bStruckLyingTold && EventHitNs.Size() >= LyingFromNs && (EventHitNs | Felt) > 0.0;
		if (bLyingTrunkContact)
		{
			Body.HurtTrunk->bStruckLyingTold = true;
		}
		const bool bLyingTrunkBlow = bBlowIntoContact && HitNs.Size() >= LyingFromNs;
		if (Body.Tuning.Life.HurtTrunkLying > 0.5 && (bLyingTrunkContact || bLyingTrunkBlow) && Body.States.Now == ESandboxBodyState::Lying && Body.HurtTrunk->HandSide < 0)
		{
			static const FName Places[] = { FName(TEXT("spine_02")), FName(TEXT("spine_03")), FName(TEXT("spine_04")), FName(TEXT("spine_05")) };
			const FSandboxSensedBody* Place = MakeArrayView(Places).Contains(Body.FrameBone) ? Body.SenseBody(Body.FrameBone) : nullptr;
			const FVector Out = -(bLyingTrunkBlow ? HitNs : EventHitNs).GetSafeNormal();
			// Fixed: "from above the front" is a blow that came from within about 70 degrees of where the trunk faces (the standing
			// one's figure); a hand does not reach its own back on the floor either.
			constexpr double LyingFrontMost = 0.35;
			if (Place && Place->IsValidBodyInstance() && (Out | Body.TrunkForward().GetSafeNormal()) > LyingFrontMost)
			{
				const FTransform PlaceNow = Place->GetUnrealWorldTransform();
				Body.HurtTrunk->StruckBone = Body.FrameBone;
				Body.HurtTrunk->AtS = Body.ElapsedS;
				Body.HurtTrunk->PlaceLocal = PlaceNow.InverseTransformPositionNoScale(Body.FramePointCm);
				Body.HurtTrunk->OutLocal = PlaceNow.InverseTransformVectorNoScale(Out);
				Body.HurtTrunk->bTried = false;
				Body.HurtTrunk->bStruckLying = true;
				UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: a hit of %.1f N*s on the lying body's %s at %.3f s: a hand is to go to it"),
					(bLyingTrunkBlow ? HitNs : EventHitNs).Size(), *Body.FrameBone.ToString(), Body.ElapsedS);
			}
		}
		// Audit 10 (life.rise_hit): a rising body stops for a hit it feels, by a crossing of its own too (the independent reading of
		// the night's diff: judged in the frame the hit is told, a punch told at 5 to 8 N*s never stopped the rise). A hit while the
		// clip is stopped or coming back goes on down from the pace it has: begun again from its full pace, the clip ran for a tick.
		const bool bRiseContact = !Body.bRiseHitTold && EventHitNs.Size() >= Body.Tuning.Life.RiseHitFromNs && (EventHitNs | Felt) > 0.0;
		if (bRiseContact)
		{
			Body.bRiseHitTold = true;
		}
		if (Body.Tuning.Life.RiseHit > 0.5 && Body.States.Now == ESandboxBodyState::GetUp && (bRiseContact || (bBlowIntoContact && HitNs.Size() >= Body.Tuning.Life.RiseHitFromNs)))
		{
			Body.RiseHitS = Body.ElapsedS - Body.RiseHitStopInS * (1.0 - Body.RiseHitPace);
			++Body.BehaviourView.RiseHits;
		}
		if (bFirstOfContact || bBlowIntoContact)
		{
			Body.LastHitS = Body.ElapsedS;
			if (Body.GroupOf(Body.FrameBone) == ESandboxMuscleGroup::Neck)
			{
				Body.LastHeadHitS = Body.ElapsedS;
			}
			{
				// N7: what felled the body, for how long it lies (getup.rest_per_ns_s) and the fall's curl (fall.curl_from_ns).
				const double HitSizeNs = (bBlowIntoContact ? HitNs : EventHitNs).Size();
				// (L5: when the largest hit of the chain came, read by fall.plain_blow_ns.)
				if (Body.ElapsedS - Body.RecentHitS > 1.0 || HitSizeNs >= Body.RecentHitNs)
				{
					Body.RecentHitPeakS = Body.ElapsedS;
				}
				Body.RecentHitNs = Body.ElapsedS - Body.RecentHitS > 1.0 ? HitSizeNs : FMath::Max(Body.RecentHitNs, HitSizeNs);
				Body.RecentHitS = Body.ElapsedS;
				if (Body.States.Now == ESandboxBodyState::Falling || Body.States.Now == ESandboxBodyState::Lying)
				{
					Body.FellByNs = FMath::Max(Body.FellByNs, HitSizeNs);
				}
			}
			FSandboxBodyEvent Event;
			Event.Type = ESandboxBodyEventType::Hit;
			Event.TimeS = Body.ElapsedS;
			Event.Bone = Body.FrameBone;
			Event.ImpulseNs = bBlowIntoContact ? HitNs : EventHitNs;
			Event.State = Body.States.Now;
			Event.PreviousState = Body.States.Now;
			bEventHitTold = true;
			bEventRiseOver = false;
			Body.TellEvent(Event);
		}
		{
			// R5 (behaviour.look_at_blow): after a hit an upright body looks toward who struck, the player's head if one is near, else
			// back along the blow from where it landed, at the head's height. A new hit while it looks turns it to the new one. Once a
			// contact's sum reaches look_from_ns, as the face hold's does (the hit is told when it reaches flinch_impulse_ns, 5 N*s: a
			// punch over several frames was told at 5 to 8 and never looked at; the fifth window's reading of its claims), or a blow
			// into a contact that is as large by itself.
			// The contact counts as told at the crossing, whatever the body is doing then: told only when a look was made, a hand that
			// crossed it on a lying body and kept pressing through the get-up started a look seconds later (the reading of `c65bd47`).
			// Decision 525 (behaviour.look_thing_ns): a thing thrown at it is looked at from a lighter sum than a touch.
			const bool bLookThing = Body.Tuning.Behaviour.LookThingNs > 0.0 && Body.ElapsedS - Body.LookThingComesS <= Body.Tuning.Thresholds.FlinchWindowS &&
				Body.LookThingComesMps >= Body.Tuning.Behaviour.LookThingFromMps && EventHitNs.Size() >= Body.Tuning.Behaviour.LookThingNs;
			const bool bLookContact = !Body.bLookContactTold && (EventHitNs.Size() >= Body.Tuning.Behaviour.LookFromNs || bLookThing) && (EventHitNs | Felt) > 0.0;
			if (bLookContact)
			{
				Body.bLookContactTold = true;
			}
			const bool bLookBlow = bBlowIntoContact && HitNs.Size() >= Body.Tuning.Behaviour.LookFromNs;
			const FVector LookNs = bLookBlow ? HitNs : EventHitNs;
			const FVector BlowWay = LookNs.GetSafeNormal2D();
			const FSandboxSensedBody* LookHead = Body.SenseBody(Body.Tuning.Rig.Head);
			// Decision 530 (behaviour.look_down_struck): a blow more down than across on a leg or a foot, from a thing that touched it within the
			// flinch's window, is looked at where it struck.
			const ESandboxMuscleGroup StruckGroup = Body.GroupOf(Body.FrameBone);
			const bool bLookDown = Body.Tuning.Behaviour.LookDownStruck > 0.5 && (StruckGroup == ESandboxMuscleGroup::Legs || StruckGroup == ESandboxMuscleGroup::Toes) &&
				-LookNs.Z > LookNs.Size2D() && Body.ElapsedS - Body.DownThingS <= Body.Tuning.Thresholds.FlinchWindowS;
			// Decision 533 (behaviour.look_lying_struck): such a blow on a body that lies on its back is looked at too (on its front the look
			// down the body would bow the face into the floor; the back read as behaviour.palm_lower_lying reads it).
			constexpr double LookLyingFrontZ = 0.3;
			const bool bLookLying = bLookDown && Body.States.Now == ESandboxBodyState::Lying && Body.Tuning.Behaviour.LookLyingStruck > 0.5 &&
				Body.TrunkForward().Z >= LookLyingFrontZ;
			if (Body.Tuning.Behaviour.LookAtBlow > 0.5 && (bLookContact || bLookBlow) && (Body.PartBodyGaze->CanLookAtBlow() || bLookLying) && (!BlowWay.IsNearlyZero() || bLookDown) && LookHead &&
				LookHead->IsValidBodyInstance())
			{
				FVector Point = Body.FramePointCm - BlowWay * Body.Tuning.Behaviour.LookReachCm;
				Point.Z = LookHead->GetCOMPosition().Z;
				FVector ViewerCm;
				bool bAtViewer = Body.PartBodyGaze->NearestViewer(Body.Tuning.Behaviour.LookViewerCm, ViewerCm);
				if (bLookDown)
				{
					Point = Body.FramePointCm;
					bAtViewer = false;
					// Decision 532 (life.pull_foot_out_cm): a foot or its toes struck from above is pulled out from under the thing.
					// Only on a body that stands or flinches (a look down while getting up is no pull), and the first contact's: a thing that
					// rocks on the foot does not put the pull off.
					if (Body.Tuning.Life.PullFootOutCm > 0.0 && Body.PullFootSide < 0 && (Body.States.Now == ESandboxBodyState::Standing || Body.States.Now == ESandboxBodyState::Flinch) &&
						(StruckGroup == ESandboxMuscleGroup::Toes || Body.BoneTable.Of(Body.FrameBone).bFootPrefix))
					{
						const FSandboxSensedBody* Feet[2] = { Body.SenseBody(Body.FootBoneName[0]), Body.SenseBody(Body.FootBoneName[1]) };
						if (Feet[0] && Feet[1] && Feet[0]->IsValidBodyInstance() && Feet[1]->IsValidBodyInstance())
						{
							const double Away[2] = { FVector::DistSquared2D(Feet[0]->GetCOMPosition(), Body.FramePointCm),
								FVector::DistSquared2D(Feet[1]->GetCOMPosition(), Body.FramePointCm) };
							Body.PullFootSide = Away[0] <= Away[1] ? 0 : 1;
							Body.PullFootDueS = Body.ElapsedS + Body.Tuning.Life.PullFootOutAfterS;
							Body.PullFootFromCm = Body.FramePointCm;
						}
					}
				}
				// Looking already: the head stays on the last one until the new look is due (with the start put off, it swung back toward
				// the front for the delay and then turned again; the fifth window's last reading).
				const bool bLookingNow = Body.LookBlowDueS >= 0.0 && Body.ElapsedS >= Body.LookBlowDueS && Body.ElapsedS < Body.LookBlowUntilS;
				// (A lying body's look and an upright one's do not follow each other as the next look: one of them begins afresh.)
				if (bLookingNow && bLookLying == Body.bLookBlowLying)
				{
					Body.LookBlowNextCm = Point;
					Body.bLookBlowNextAtViewer = bAtViewer;
					Body.bLookBlowNextDown = bLookDown;
					Body.LookBlowNextDueS = Body.ElapsedS + Body.Tuning.Behaviour.LookDelayS * Body.VaryDelay();
				}
				else
				{
					Body.LookBlowPointCm = Point;
					Body.bLookBlowAtViewer = bAtViewer;
					Body.bLookBlowDown = bLookDown;
					Body.bLookBlowLying = bLookLying;
					Body.LookBlowDueS = Body.ElapsedS + Body.Tuning.Behaviour.LookDelayS * Body.VaryDelay();
					Body.LookBlowNextDueS = -1.0;
					Body.bLookBlowMade = false;
				}
				// Audit 10 (life.vary): sooner or later, shorter or longer, by this answer's factors.
				Body.LookBlowUntilS = Body.ElapsedS + Body.Tuning.Behaviour.LookDelayS * Body.VaryDelay() + Body.Tuning.Behaviour.LookHoldS * Body.VaryHold();
				// Audit 10 (life.stir): where it came from is remembered, for the glances back while the body is stirred.
				if (Body.Stir)
				{
					Body.Stir->RememberBlow(Point, bAtViewer);
				}
				UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: looks toward who struck (%s) after a hit of %.1f N*s at %.3f s"),
					bLookDown ? TEXT("down at the struck place") : bAtViewer ? TEXT("the player's head") : TEXT("back along the blow"), LookNs.Size(), Body.ElapsedS);
			}
		}

		// Doubling over: a hit from the front into the belly or the solar plexus, as a sum over one contact of
		// its own (a punch with weight behind it brings its impulse over a tenth of a second and more). Only an
		// upright body doubles over; one that falls, lies or gets up feels the hit as it feels any other.
		if (Body.ElapsedS - BellyFeltS > Body.Tuning.Thresholds.FlinchWindowS)
		{
			BellyHitNs = 0.0;
			bBellyDoubled = false;
		}
		if ((HitNs | Felt) > 0.0 && Body.IsIntoBelly(Body.FrameBone, Body.FramePointCm, HitNs))
		{
			BellyFeltS = Body.ElapsedS;
			BellyHitNs += HitNs.Size();
			Body.Telemetry.MaxBellyHitNs = FMath::Max(Body.Telemetry.MaxBellyHitNs, BellyHitNs);
			const bool bUpright = Body.States.Now == ESandboxBodyState::Standing || Body.States.Now == ESandboxBodyState::Flinch || Body.States.Now == ESandboxBodyState::Stagger;
			// R5/R10, C38's strong half (behaviour.belly_curl; FR-54): a blow of belly_curl_from_ns or more into the belly or the groin of an
			// upright body: once it lies, it curls up covering the struck place (R10's cover of the trunk or the groin).
			// A later strong blow while one waits renews the wait from itself (kept from the first, a second kick that felled the body
			// 3.9 s later found the wait over before it lay; the fifth window's last reading).
			if (Body.Tuning.Behaviour.BellyCurl > 0.5 && bUpright && BellyHitNs >= Body.Tuning.Behaviour.BellyCurlFromNs)
			{
				static const FName PelvisBone(TEXT("pelvis"));
				Body.bBellyCurlPending = true;
				Body.BellyCurlS = Body.ElapsedS;
				Body.BellyCurlNs = BellyHitNs;
				Body.BellyCurlBone = Body.FrameBone;
				Body.BellyCurlPlace = Body.FrameBone == PelvisBone && Body.IsFromFront(HitNs) ? USandboxBodyController::ECoverPlace::Groin : USandboxBodyController::ECoverPlace::Trunk;
			}
			if (Reactions.DoubleOverNs > 0.0 && !bBellyDoubled && bUpright && BellyHitNs >= Reactions.DoubleOverNs)
			{
				bBellyDoubled = true;
				// After the reflex's delay (N4), counted from the hit that started the clocks.
				DoubledFromS = Reactions.ReflexDelayS > 0.0 ? (Body.InMechanics() ? Body.MechanicsUntilS : Body.ElapsedS + Reactions.ReflexDelayS) : Body.ElapsedS;
				Body.DoubledUntilS = DoubledFromS + Reactions.DoubleOverS;
				++Body.Telemetry.DoubleOvers;
				// R5, C38 (behaviour.belly_hold; FR-54): both hands to the struck place while doubled over, held on the struck body.
				const FSandboxSensedBody* Struck = Body.SenseBody(Body.FrameBone);
				// L3 (behaviour.palm_hold): a blow that doubles the body over takes the hand from a face it holds, and both hands go
				// to the belly once that one is free (the owner, of a blow to the face and then one into the belly: the hand to the
				// face, then both to the belly). Without it the hand stayed on the face of a body that folded under it.
				if (Body.Tuning.Behaviour.PalmHold > 0.5 && Body.Tuning.Behaviour.BellyHold > 0.5 && !Body.BellyHold->bOn && Body.GuardSide < 0 && (Body.FaceHold->HandSide >= 0 || Body.FaceHold->DueS >= 0.0))
				{
					Body.FaceHold->DueS = -1.0;
					Body.FaceHold->UntilS = FMath::Min(Body.FaceHold->UntilS, Body.ElapsedS);
				}
				if (Body.Tuning.Behaviour.BellyHold > 0.5 && !Body.BellyHold->bOn && (Body.FaceHold->HandSide < 0 || Body.Tuning.Behaviour.PalmHold > 0.5) && Body.GuardSide < 0 && Struck && Struck->IsValidBodyInstance())
				{
					Body.BellyHold->bOn = true;
					Body.BellyHold->bPlaced = false;
					Body.BellyHold->StruckBone = Body.FrameBone;
					Body.BellyHold->PlaceLocal = Struck->GetUnrealWorldTransform().InverseTransformPositionNoScale(Body.FramePointCm);
					// The way the blow came from, in the struck body's frame: the hands stay at the front of a body that turns (kept in the
					// world, a body that turned 90 degrees put one hand's point inside its trunk).
					Body.BellyHold->AwayLocal = Struck->GetUnrealWorldTransform().InverseTransformVectorNoScale((-HitNs).GetSafeNormal());
					Body.BellyHold->FromS = DoubledFromS + Body.Tuning.Behaviour.FaceHoldDelayS;
				}
				UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: doubled over at %.3f s (hit of %.1f N*s into the belly, on %s)"), Body.ElapsedS, BellyHitNs, *Body.FrameBone.ToString());
				FSandboxBodyEvent Event;
				Event.Type = ESandboxBodyEventType::DoubledOver;
				Event.TimeS = Body.ElapsedS;
				Event.Bone = Body.FrameBone;
				Event.ImpulseNs = HitNs.GetSafeNormal() * BellyHitNs;
				Event.State = Body.States.Now;
				Event.PreviousState = Body.States.Now;
				Body.TellEvent(Event);
			}
		}

		// L2 (balance.chosen_step; decision 96): a blow into the upper trunk, or into the face, asks for a step the way of the
		// push: the level part of one contact's sum, as the belly's and the head's are summed (a punch brings its impulse over
		// a tenth of a second). Asked for once a contact, of an upright body; UpdateState and FSandboxStepper::Update make it.
		if (Body.Tuning.Balance.ChosenStep > 0.5)
		{
			// A sum of one blow: begun anew after the flinch's window without a contact, and also that long after it began,
			// so that a hand that keeps pressing, now more and now less, does not add up to a blow over seconds.
			// A new contact: nothing at all was felt for a window before this frame, wherever on the body. (Kept as a time: a
			// flag set where the sum begins anew was lost by a hand that brushed a forearm first, for the sum begins anew on
			// every frame that is not on the upper trunk or the face; a reader's find.)
			if (Body.ElapsedS - ChosenTouchS > Body.Tuning.Thresholds.FlinchWindowS)
			{
				ChosenContactS = Body.ElapsedS;
			}
			ChosenTouchS = Body.ElapsedS;
			if (Body.ElapsedS - ChosenFeltS > Body.Tuning.Thresholds.FlinchWindowS || Body.ElapsedS - ChosenStartS > Body.Tuning.Thresholds.FlinchWindowS)
			{
				ChosenHitNs = FVector::ZeroVector;
				bChosenAsked = false;
				ChosenStartS = Body.ElapsedS;
			}
			// balance.chosen_step_push: a new contact's first window is counted whole. A hand's shove brings its impulse over a
			// tenth of a second, and after its first frame what it brings is felt as pressure: of 30 N*s the hit is 6, and the
			// body stood through a shove it steps off as a blow. A hand that has been pressing longer than a window is counted by
			// its hits alone, as before: a hold is leaned into, not stepped away from. (Whatever simulated thing touches counts:
			// the player's capsule too. A light touch within a window before the shove uses the window up.)
			const bool bPush = Body.Tuning.Balance.ChosenStepPush > 0.5;
			const bool bWhole = bPush && Body.ElapsedS - ChosenContactS <= Body.Tuning.Thresholds.FlinchWindowS;
			const FVector CountNs = bWhole ? Felt : HitNs;
			const int32 Place = (CountNs | Felt) > 0.0 ? Body.Stepper->ChosenPlace(Body.FrameBone, Body.FramePointCm, CountNs) : 0;
			if (Place != 0)
			{
				ChosenFeltS = Body.ElapsedS;
				ChosenHitNs += CountNs;
				const double FromNs = Place == 1 ? Body.Tuning.Balance.ChosenStepFromNs : Body.Tuning.Balance.ChosenStepHeadFromNs;
				const FVector2D Level(ChosenHitNs.X, ChosenHitNs.Y);
				const bool bUpright = Body.States.Now == ESandboxBodyState::Standing || Body.States.Now == ESandboxBodyState::Flinch || Body.States.Now == ESandboxBodyState::Stagger;
				// (R4, balance.clip_lead_drop_needed_s: not on a body just let go in the middle of a led step; it still carries the step's
				// speed, and a step the way of the blow went against it.)
				if (!bChosenAsked && bUpright && FromNs > 0.0 && Level.Size() >= FromNs - 1.0e-6 && !Body.IsNeededStepsOnly())
				{
					bChosenAsked = true;
					// A second such blow while the body still catches its balance from the first fells it (the owner, 29
					// November 2026, of two blows of 30 N*s into the chest 0.4 s apart: "it must fall"): the body staggers,
					// and the first came no longer than reactions.second_blow_within_s ago.
					// With balance.chosen_step_push a second blow is one of another contact: one long shove, whose first window
					// asked for the step, is not two blows when its later hits add up again.
					const bool bSecond = Body.Tuning.Reactions.SecondBlowWithinS > 0.0 && Body.States.Now == ESandboxBodyState::Stagger &&
						Body.ElapsedS - LastUpperBlowS <= Body.Tuning.Reactions.SecondBlowWithinS && (!bPush || ChosenContactS > LastUpperBlowS);
					const double SinceS = Body.ElapsedS - LastUpperBlowS;
					LastUpperBlowS = Body.ElapsedS;
					if (bSecond)
					{
						Body.PartBodyStateFlow->EnterState(ESandboxBodyState::Falling, FString::Printf(TEXT("a second blow of %.1f N*s into %s %.2f s after the first, while it caught its balance"),
							Level.Size(), Place == 1 ? TEXT("the upper trunk") : TEXT("the face"), SinceS));
					}
					else
					{
						Body.StepChosen.bPending = true;
						Body.StepChosen.bBegun = false;
						Body.StepChosen.bAgain = false;
						Body.StepChosen.bLed = false;
						Body.StepChosen.Way = Level.GetSafeNormal();
						Body.StepChosen.Ns = Level.Size();
						Body.StepChosen.LeastCm = FMath::Max(Body.Tuning.Balance.ChosenStepMinCm, Body.Tuning.Balance.ChosenStepCmPerNs * Body.StepChosen.Ns);
						Body.StepChosen.AskedS = Body.ElapsedS;
						UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: a blow of %.1f N*s into %s at %.3f s asks for a step of %.1f cm or more toward (%.2f, %.2f)"),
							Body.StepChosen.Ns, Place == 1 ? TEXT("the upper trunk") : TEXT("the face"), Body.ElapsedS, Body.StepChosen.LeastCm, Body.StepChosen.Way.X, Body.StepChosen.Way.Y);
					}
				}
			}
		}

		// L2 (balance.leg_step, decision 97; reactions.knee_give, FR-64): a blow on a leg from the front or from behind. The leg
		// is remembered, to make the step that follows; struck from behind at the knee, it gives.
		if ((Body.Tuning.Balance.LegStep > 0.5 || Body.Tuning.Reactions.KneeGive > 0.5 || Body.Tuning.Reactions.SweepFellFromNs > 0.0 || Body.Tuning.Reactions.SweepFellFromMps > 0.0) &&
			(HitNs | Felt) > 0.0 &&
			Body.GroupOf(Body.FrameBone) == ESandboxMuscleGroup::Legs)
		{
			const int32 Side = Body.BoneTable.SideOf(Body.FrameBone) == 1 ? 1 : 0;
			const FVector Ahead = Body.TrunkForward();
			const bool bUpright = Body.States.Now == ESandboxBodyState::Standing || Body.States.Now == ESandboxBodyState::Flinch || Body.States.Now == ESandboxBodyState::Stagger;
			// One blow's sum, as the chosen step's and the knee's: begun anew after the flinch's window without a contact, and
			// also that long after it began (a thing that keeps pressing on a shin added up to a blow in half a second and
			// named that leg for every step; found by the reading of 29 November, night).
			if (Body.ElapsedS - LegFeltS[Side] > Body.Tuning.Thresholds.FlinchWindowS || Body.ElapsedS - LegStartS[Side] > Body.Tuning.Thresholds.FlinchWindowS)
			{
				Body.LegHitNs[Side] = FVector::ZeroVector;
				LegStartS[Side] = Body.ElapsedS;
			}
			LegFeltS[Side] = Body.ElapsedS;
			Body.LegHitNs[Side] += HitNs;
			const FVector2D Level(Body.LegHitNs[Side].X, Body.LegHitNs[Side].Y);
			// Along the trunk's forward: -1 a blow from the front, +1 one from behind.
			const double Along = Ahead.IsZero() || Level.IsNearlyZero() ? 0.0 : FVector2D::DotProduct(Level.GetSafeNormal(), FVector2D(Ahead.X, Ahead.Y).GetSafeNormal());
			// Below the knee: there the blow carries the foot off its place, and the leg's own step puts it back under the
			// body (after a kick at the shin the other foot crossed over instead, and nine steps followed). A thigh struck
			// from the front leaves its foot where it stood; made to step first, that leg took a step of 39 cm with its
			// muscles still weak from the blow and six more followed, where the other foot's step and this leg's follow do.
			if (Body.Tuning.Balance.LegStep > 0.5 && bUpright && FMath::Abs(Along) > 0.5 && Level.Size() >= Body.Tuning.Balance.LegStepFromNs &&
				Body.FrameBone != Body.ThighBoneName[Side])
			{
				Body.StruckLeg = Side;
				Body.StruckLegS = Body.ElapsedS;
			}
			// FR-46 (reactions.sweep_fell_from_ns; window 8): a lower leg struck from a side while its foot carries the body is swept from
			// under it, and the body falls, as FR-64's knee from behind does. By the mechanics alone no kick from a side felled it: up to 153
			// N*s at the knee and 115 at the shin were stepped off (the sweep table, Tools\kick-table.ps1, 1 December).
			// (Or by how fast the thing came at it, reactions.sweep_fell_from_mps: the player's foot brings a sum that does not tell a weak
			// kick from a strong one.)
			const bool bSweptBySum = Body.Tuning.Reactions.SweepFellFromNs > 0.0 && Level.Size() >= Body.Tuning.Reactions.SweepFellFromNs;
			// (A blow, not a touch: at least a flinch's sum, so that the blow's way is told; with a sum near nothing the way reads as across.)
			const bool bSweptBySpeed = Body.Tuning.Reactions.SweepFellFromMps > 0.0 && Body.ElapsedS - LegComesS[Side] <= Body.Tuning.Thresholds.FlinchWindowS &&
				LegComesMps[Side] >= Body.Tuning.Reactions.SweepFellFromMps && Level.Size() >= Body.Tuning.Thresholds.FlinchImpulseNs;
			if ((bSweptBySum || bSweptBySpeed) && bUpright && FMath::Abs(Along) <= 0.5 && (Body.FrameBone == Body.CalfBoneName[Side] || Body.IsFootBone(Body.FrameBone)) &&
				Body.Sense.Balance.bValid && Body.WeightN > 0.0 && Body.Sense.Balance.FootForceN[Side] >= Body.Tuning.Reactions.SweepLoadShare * Body.WeightN)
			{
				++Body.Telemetry.SweepFells;
				Body.PartBodyStateFlow->EnterState(ESandboxBodyState::Falling, FString::Printf(TEXT("the %s leg swept from under it by a blow of %.1f N*s at %.1f m/s from the side on %s"),
					Side == 0 ? TEXT("left") : TEXT("right"), Level.Size(), LegComesMps[Side], *Body.FrameBone.ToString()));
			}
			const FSandboxSensedBody* Knee = Body.SenseBody(Body.CalfBoneName[Side]);
			if (Body.Tuning.Reactions.KneeGive > 0.5 && bUpright && Along > 0.5 && !Body.IsFootBone(Body.FrameBone) && Knee && Knee->IsValidBodyInstance() &&
				FMath::Abs(Body.FramePointCm.Z - Knee->GetUnrealWorldTransform().GetLocation().Z) <= Body.Tuning.Reactions.KneeGiveReachCm)
			{
				// One blow's sum, as the chosen step's: not a press that goes on.
				if (Body.ElapsedS - KneeFeltS[Side] > Body.Tuning.Thresholds.FlinchWindowS || Body.ElapsedS - KneeStartS[Side] > Body.Tuning.Thresholds.FlinchWindowS)
				{
					KneeHitNs[Side] = 0.0;
					KneeStartS[Side] = Body.ElapsedS;
				}
				KneeFeltS[Side] = Body.ElapsedS;
				KneeHitNs[Side] += HitNs.Size();
				const double Amount = FMath::Clamp(KneeHitNs[Side] / Body.Tuning.Reactions.KneeGiveFullNs, 0.0, 1.0);
				// What is left of an earlier give: a later, weaker blow does not make the leg stronger.
				const double LeftNow = Body.KneeGiveAmount[Side] > 0.0
					? Body.KneeGiveAmount[Side] * FMath::Clamp(1.0 - (Body.ElapsedS - Body.KneeGiveS[Side]) / (Body.Tuning.Reactions.KneeGiveS * Body.KneeGiveAmount[Side]), 0.0, 1.0) : 0.0;
				if (KneeHitNs[Side] >= Body.Tuning.Reactions.KneeGiveFromNs && Amount > LeftNow)
				{
					if (LeftNow <= 0.0)
					{
						++Body.Telemetry.KneeGives;
						UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: the %s knee gives at %.3f s (a blow of %.1f N*s from behind on %s)"),
							Side == 0 ? TEXT("left") : TEXT("right"), Body.ElapsedS, KneeHitNs[Side], *Body.FrameBone.ToString());
					}
					Body.KneeGiveAmount[Side] = Amount;
					Body.KneeGiveS[Side] = Body.ElapsedS;
				}
				// A hard blow there takes the leg from under the body: it falls (FR-64), as a blow to the head knocks it down. By
				// its weight alone the body did not: with the leg limp for up to 1.8 s after 80 to 120 N*s the pelvis sank 13 to
				// 20 cm, the other leg stepped two to five times and the body stood.
				if (Body.Tuning.Reactions.KneeFellFromNs > 0.0 && KneeHitNs[Side] >= Body.Tuning.Reactions.KneeFellFromNs && Body.IsUpright())
				{
					++Body.Telemetry.KneeFells;
					Body.PartBodyStateFlow->EnterState(ESandboxBodyState::Falling, FString::Printf(TEXT("the %s leg knocked from under it by a blow of %.1f N*s from behind at the knee"),
						Side == 0 ? TEXT("left") : TEXT("right"), KneeHitNs[Side]));
				}
			}
		}

		// getup.strict_release (a): what of this hit the get-up's flinch below has not judged yet, its sum so far and this frame (read only
		// here): a cover that gives the attempt up takes the world's pull by it first.
		const double UnjudgedNs = ((Body.ElapsedS - HitStartedS > Body.Tuning.Thresholds.FlinchWindowS ? FVector::ZeroVector : HitImpulseNs) + HitNs).Size();
		// getup.strict_release (b): while the world's pull fades after an attempt (over the get-up's own release, or lower_release_s after
		// one given up afraid), a hit takes it as it does while led, in any state: summed as the get-up's flinch sums a hit, and judged once
		// it is as large as makes a standing body flinch. Before the covers below, so that a hit that gives an attempt up in this frame
		// (judged there, by UnjudgedNs) is not taken twice.
		if (Body.Tuning.GetUp.StrictRelease > 0.5)
		{
			if (Body.IsLed() || Body.CarryAim->CarryShare <= 0.0)
			{
				FadeHitNs = FVector::ZeroVector;
				FadeHitStartedS = -1.0;
			}
			else
			{
				if (FadeHitStartedS < 0.0 || Body.ElapsedS - FadeHitStartedS > Body.Tuning.Thresholds.FlinchWindowS)
				{
					FadeHitNs = FVector::ZeroVector;
					FadeHitStartedS = Body.ElapsedS;
				}
				FadeHitNs += HitNs;
				if (FadeHitNs.Size() >= Body.Tuning.Thresholds.FlinchImpulseNs && (FadeHitNs | Felt) > 0.0)
				{
					// R4 after decision 248 (balance.clip_lead_yield): a hit that a lead answers frees the struck part as a hit in the get-up does.
					const bool bLeadAnswers = Body.Tuning.Balance.ClipLeadYield > 0.5 && Body.IsClipLed();
					const double HitFreeBefore = Body.HitFree;
					Body.CarryAim->TakeByHit(FadeHitNs.Size(), bLeadAnswers ? TEXT("while a clip leads") : TEXT("as the world's pull fades"), bLeadAnswers ? Body.FrameBone : NAME_None);
					// (Decision 274: a lead that finishes its step after a hit has the share the hit left it, ClipLead.Share; the struck part is
					// let go all the same.)
					if (bLeadAnswers && Body.ClipLead.FinishSide != INDEX_NONE)
					{
						Body.HitFree = HitFreeBefore;
					}
					FadeHitNs = FVector::ZeroVector;
					FadeHitStartedS = -1.0;
				}
			}
		}

		// A knockdown: a hit on the head, from any side, summed over one contact as the belly's is. A kick that
		// meets the head throws it back on its neck, and the legs go from under the body: it falls. (By momentum
		// alone a kick felled the body from three points of the head out of nine: the foot slides off.) Only an
		// upright body is knocked down.
		if (Body.ElapsedS - HeadFeltS > Body.Tuning.Thresholds.FlinchWindowS)
		{
			HeadHitNs = 0.0;
			bHeadFelled = false;
			Body.Cover->bHeadCounted = false;
		}
		if ((HitNs | Felt) > 0.0 && Body.GroupOf(Body.FrameBone) == ESandboxMuscleGroup::Neck)
		{
			HeadFeltS = Body.ElapsedS;
			HeadHitNs += HitNs.Size();
			Body.Telemetry.MaxHeadHitNs = FMath::Max(Body.Telemetry.MaxHeadHitNs, HeadHitNs);
			// R10, step 6 in part (behaviour.protect; decision 45): a hit on the head of protect_from_head_ns or more in one contact, while
			// the body lies or gets up (or goes down from an attempt it gave up so), gives the attempt up and covers the head.
			const bool bDownOrRising = Body.States.Now == ESandboxBodyState::Lying || Body.States.Now == ESandboxBodyState::GetUp ||
				(Body.States.Now == ESandboxBodyState::Falling && (Body.bProtectGivenUp || Body.bAfraidGivenUp || Body.bOfferedGivenUp));
			if (Body.Tuning.Behaviour.Protect > 0.5 && !Body.Cover->bHeadCounted && bDownOrRising && HeadHitNs >= Body.Tuning.Behaviour.ProtectFromHeadNs)
			{
				Body.Cover->bHeadCounted = true;
				Body.Cover->Start(USandboxBodyController::ECoverPlace::Head, HeadHitNs, Body.FrameBone, UnjudgedNs);
			}
			const bool bUpright = Body.States.Now == ESandboxBodyState::Standing || Body.States.Now == ESandboxBodyState::Flinch || Body.States.Now == ESandboxBodyState::Stagger;
			// (Or by how fast the thing came at the head, reactions.knockdown_head_from_mps: a fist's sum on the head does not grow with its
			// speed. A blow, not a touch: at least a flinch's sum.)
			const bool bFelledBySum = Reactions.KnockdownHeadNs > 0.0 && HeadHitNs >= Reactions.KnockdownHeadNs;
			// (Decision 501, reactions.knockdown_head_speed_hands_only: by a hand's speed only; a thing with weight fells by its sum.)
			const bool bHandsOnly = Reactions.KnockdownHeadSpeedHandsOnly > 0.5;
			const double ComesS = bHandsOnly ? HeadHandComesS : HeadComesS;
			const double ComesMps = bHandsOnly ? HeadHandComesMps : HeadComesMps;
			const bool bFelledBySpeed = Reactions.KnockdownHeadFromMps > 0.0 && Body.ElapsedS - ComesS <= Body.Tuning.Thresholds.FlinchWindowS &&
				ComesMps >= Reactions.KnockdownHeadFromMps && HeadHitNs >= Body.Tuning.Thresholds.FlinchImpulseNs;
			if ((bFelledBySum || bFelledBySpeed) && !bHeadFelled && bUpright)
			{
				bHeadFelled = true;
				++Body.Telemetry.Knockdowns;
				Body.Telemetry.KnockdownsBySpeed += bFelledBySum ? 0 : 1;
				Body.KnockdownFallS = Body.ElapsedS;
				// Decision 540 (fall.knockout_back): a blow that pushes the head back against the way the trunk faces, the face's or the
				// chin's from ahead.
				Body.KnockoutBackS = -1.0;
				if (Body.Tuning.FallAim.KnockoutBack > 0.5)
				{
					const FVector Facing = Body.TrunkForward().GetSafeNormal2D();
					const FVector Level = HitNs.GetSafeNormal2D();
					if (!Facing.IsZero() && !Level.IsZero() && -(Level | Facing) >= Body.Tuning.FallAim.KnockoutFrontShare)
					{
						Body.KnockoutBackS = Body.ElapsedS;
					}
				}
				// (A run begun at the sign is under way already: the knockdown is left as it is from now on, fall.plain_falls.)
				if (Body.FallRunner->Run.bActive && Body.Tuning.FallAim.PlainFalls > 0.5)
				{
					// (The turn and the head's raise ease out over their own time: TurnSide is kept, the second reading.)
					Body.FallRunner->Run.bPlainFall = true;
				}
				Body.PartBodyStateFlow->EnterState(ESandboxBodyState::Falling, bFelledBySum ? FString::Printf(TEXT("knocked down by a hit of %.1f N*s on the head"), HeadHitNs)
					: FString::Printf(TEXT("knocked down by a hit of %.1f N*s on the head at %.1f m/s"), HeadHitNs, ComesMps));
				// L3, C44 (behaviour.knockdown_face): once it lies it takes its face in both palms.
				if (Body.Tuning.Behaviour.KnockdownFace > 0.5 && Body.Tuning.Behaviour.PalmHold > 0.5)
				{
					Body.KnockdownFace->bPending = true;
					Body.KnockdownFace->PendingS = Body.ElapsedS;
					Body.KnockdownFace->bByFall = false;
				}
			}
			// R5, C37 (behaviour.face_hold; FR-55): a moderate hit to the face of a body that stays up is held by a hand for a moment, the
			// hand of the side the blow came from, after a reflex's delay; a knockdown or anything that takes the arm first cancels it.
			// Not a blow from behind (the hand would reach behind its own head) and not one with no level part. With such holds allowed,
			// the far hand allowed and the guard's elbow, the arm's target turned 160 degrees in a frame (the fifth window measured the
			// three changes together, not one by one: 15 degrees after them).
			const FVector TrunkAhead = Body.TrunkForward();
			const bool bFromBehind = !TrunkAhead.IsZero() && FVector::DotProduct(HitNs.GetSafeNormal(), TrunkAhead) > 0.3;
			// L3 (behaviour.palm_hold, palm_hold_behind): by the palm the back of the head is held too, the elbow up and out.
			const bool bByPalm = Body.Tuning.Behaviour.PalmHold > 0.5;
			if (Body.Tuning.Behaviour.FaceHold > 0.5 && bUpright && !bHeadFelled && Body.FaceHold->DueS < 0.0 && Body.FaceHold->HandSide < 0 && !Body.BellyHold->bOn && HeadHitNs >= Body.Tuning.Behaviour.FaceHoldFromNs &&
				(!bFromBehind || (bByPalm && Body.Tuning.Behaviour.PalmHoldBehind > 0.5)))
			{
				Body.FaceHold->DueS = Body.ElapsedS + Body.Tuning.Behaviour.FaceHoldDelayS * Body.VaryDelay();
				// The side the blow came from, level, in the world as it landed (the reading's eighth finding had it kept in the head's
				// frame; taken back with the changes above, measured together with them).
				Body.FaceHold->FromWay = (-HitNs).GetSafeNormal2D();
				Body.FaceHold->HitNs = HeadHitNs;
				if (bByPalm)
				{
					// L3, item 3: the place on the head's surface and the hand are taken now, at the hit (0.15 s later the head has swung
					// away from the blow and the far shoulder is the nearer): the hand of the side the blow came from, by the level share
					// of its way across the trunk; either hand for a blow from straight ahead or behind, the one whose shoulder is nearer.
					static const FName Shoulders[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
					const FSandboxSensedBody* HeadBody = Body.SenseBody(Body.Tuning.Rig.Head);
					FVector On;
					FVector Way;
					Body.FaceHold->PalmSide = -1;
					// An impulse given at the head's middle has no place of its own on it (a fist's blow has: where it met the head). A
					// blow from a side or the front then has the face's side at the jaw's height, 7 cm lower and 4 cm forward: the palm
					// on the cheek, which the arm of that side reaches, where the ear's height asks for an elbow above the shoulder.
					FVector Near = Body.FramePointCm;
					if (HeadBody && HeadBody->IsValidBodyInstance() && !bFromBehind && FVector::DistSquared(Body.FramePointCm, HeadBody->GetCOMPosition()) < 4.0)
					{
						Near += TrunkAhead * 4.0 - FVector::UpVector * 7.0;
					}
					const bool bFound = HeadBody && HeadBody->IsValidBodyInstance() && Body.PartBodyPalms->FindSurface(*HeadBody->Engine, Near, -HitNs, On, Way);
					if (bFound)
					{
						const FTransform HeadNow = HeadBody->GetUnrealWorldTransform();
						Body.FaceHold->PointLocal = HeadNow.InverseTransformPositionNoScale(On);
						Body.FaceHold->OutLocal = HeadNow.InverseTransformVectorNoScale(Way);
						// C41 (decision 457; behaviour.palm_head_high_cm): a place as high as the ear or over it is held as the back of
						// the head is, the elbow up and out. With the cheek's elbow, forward and down, the arm of that side does not reach
						// the side of its own head at the ear's height (docs/pitfalls.md): a fist there 2.1 cm over the head's middle had the
						// hand stand over the head with its fingers spread, the palm 1.4 cm off at best.
						const bool bAtEar = On.Z > HeadBody->GetCOMPosition().Z + Body.Tuning.Behaviour.PalmHeadHighCm;
						Body.FaceHold->bBehind = bFromBehind || bAtEar;
						UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: the struck place of the head %.1f cm over its middle%s"), On.Z - HeadBody->GetCOMPosition().Z, bAtEar ? TEXT(", held with the elbow up") : TEXT(""));
						const FVector Right = FVector::CrossProduct(FVector::UpVector, TrunkAhead).GetSafeNormal();
						const double Across = FVector::DotProduct(Body.FaceHold->FromWay, Right);
						const FSandboxSensedBody* Left = Body.SenseBody(Shoulders[0]);
						const FSandboxSensedBody* RightArm = Body.SenseBody(Shoulders[1]);
						const bool bShoulders = Left && RightArm;
						Body.FaceHold->PalmSide = FSandboxFaceHold::PalmSideOf(Across, Body.Tuning.Behaviour.PalmSideShare, bShoulders,
							bShoulders ? FVector::DistSquared(Left->GetUnrealWorldTransform().GetLocation(), On) : 0.0,
							bShoulders ? FVector::DistSquared(RightArm->GetUnrealWorldTransform().GetLocation(), On) : 0.0);
					}
				}
			}
		}

		// R10, step 6 (behaviour.protect; decision 45): the trunk, the groin (the pelvis struck from the front) and the legs, each a sum of
		// one contact as the head's is, from protect_from_ns; while lying or getting up the struck place is covered.
		if (Body.Tuning.Behaviour.Protect > 0.5)
		{
			static const FName PelvisName(TEXT("pelvis"));
			for (int32 Place = 0; Place < 3; ++Place)
			{
				if (Body.ElapsedS - Body.Cover->PlaceFeltS[Place] > Body.Tuning.Thresholds.FlinchWindowS)
				{
					Body.Cover->PlaceHitNs[Place] = 0.0;
					Body.Cover->bPlaceCounted[Place] = false;
				}
			}
			const ESandboxMuscleGroup Group = Body.GroupOf(Body.FrameBone);
			const int32 Place = Body.FrameBone == PelvisName ? (Body.IsFromFront(HitNs) ? 1 : 0) : Group == ESandboxMuscleGroup::Spine ? 0 :
				Group == ESandboxMuscleGroup::Legs ? 2 : INDEX_NONE;
			if (Place != INDEX_NONE && (HitNs | Felt) > 0.0)
			{
				Body.Cover->PlaceFeltS[Place] = Body.ElapsedS;
				Body.Cover->PlaceHitNs[Place] += HitNs.Size();
				const bool bDownOrRising = Body.States.Now == ESandboxBodyState::Lying || Body.States.Now == ESandboxBodyState::GetUp ||
					(Body.States.Now == ESandboxBodyState::Falling && (Body.bProtectGivenUp || Body.bAfraidGivenUp || Body.bOfferedGivenUp));
				if (!Body.Cover->bPlaceCounted[Place] && bDownOrRising && Body.Cover->PlaceHitNs[Place] >= Body.Tuning.Behaviour.ProtectFromNs)
				{
					Body.Cover->bPlaceCounted[Place] = true;
					if (Place == 2 && Body.Tuning.Behaviour.ProtectHeldLeg > 0.5)
					{
						// R10's gate (behaviour.protect_held_leg): a leg waits, in case what struck it is a hand that takes hold of it. A second
						// hit while one waits keeps the first's time and holds (the third reading), its sum the larger.
						if (!Body.Cover->bLegPending)
						{
							Body.Cover->bLegPending = true;
							Body.Cover->LegDueS = Body.ElapsedS + Body.Tuning.Behaviour.ProtectLegWaitS;
							Body.Cover->LegHitS = Body.ElapsedS;
							Body.Cover->LegHitNs = Body.Cover->PlaceHitNs[Place];
							Body.Cover->LegBone = Body.FrameBone;
							Body.Cover->LegHoldsAtHit = Body.Cover->LegHoldsNow();
						}
						else
						{
							Body.Cover->LegHitNs = FMath::Max(Body.Cover->LegHitNs, Body.Cover->PlaceHitNs[Place]);
						}
					}
					else
					{
						Body.Cover->Start(Place == 0 ? USandboxBodyController::ECoverPlace::Trunk : Place == 1 ? USandboxBodyController::ECoverPlace::Groin : USandboxBodyController::ECoverPlace::Leg, Body.Cover->PlaceHitNs[Place], Body.FrameBone,
							Body.States.Now == ESandboxBodyState::GetUp ? UnjudgedNs : 0.0);
					}
				}
			}
		}

		// What is felt is the hit as a whole: hits that follow each other closely are added up.
		if (Body.ElapsedS - HitStartedS > Body.Tuning.Thresholds.FlinchWindowS)
		{
			HitImpulseNs = FVector::ZeroVector;
			HitStartedS = Body.ElapsedS;
		}
		HitImpulseNs += HitNs;
		// A pressure that falls away is no hit, however fast: only what pushes along with this frame counts.
		if (Body.States.Now == ESandboxBodyState::Standing && HitImpulseNs.Size() >= Body.Tuning.Thresholds.FlinchImpulseNs && (HitImpulseNs | Felt) > 0.0)
		{
			Body.FlinchGroup = Body.GroupOf(Body.FrameBone);
			Body.FlinchBone = Body.FrameBone;
			Body.FlinchImpulseNs = HitImpulseNs;
			Body.FlinchStartedS = Body.ElapsedS;
			// Audit 10 (life.vary): this flinch's size and arms; the delays and holds drawn here are the next hit's (this one's
			// were set above, from the draw before).
			if (Body.Vary)
			{
				Body.Vary->Draw();
			}
			if (Reactions.ReflexDelayS > 0.0)
			{
				// Mechanics first (N4): the flinch's pose and weakening, new goals of the strategies and a decision to step wait
				// for the reflex. The state is a flinch at once, so that the assist lets go of the body as in any flinch: held
				// by it while the body waits, a blow was taken back and the step it called for was not needed.
				Body.MechanicsUntilS = Body.ElapsedS + Reactions.ReflexDelayS;
				Body.FlinchStartedS = Body.MechanicsUntilS;
				UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: hit of %.1f N*s on %s at %.3f s; mechanics alone until %.3f s"), HitImpulseNs.Size(), *Body.FrameBone.ToString(), Body.ElapsedS, Body.MechanicsUntilS);
			}
			Body.bFlinchWeakeningOver = false;
			if (Body.Tuning.Balance.RegroupAlways > 0.5)
			{
				// L2 (decision 97): whatever a hit does to the feet, they are brought back to a stance after it (a kick under
				// the knee left them 38 cm apart and 37 fore and aft: no stagger, so no regrouping step was allowed).
				Body.RegroupLeft = FMath::RoundToInt32(Body.Tuning.Balance.RegroupMaxSteps);
			}
			Body.PartBodyStateFlow->EnterState(ESandboxBodyState::Flinch, FString::Printf(TEXT("hit of %.1f N*s on %s"), HitImpulseNs.Size(), *Body.FrameBone.ToString()));
			HitImpulseNs = FVector::ZeroVector;
		}
		else if (Body.States.Now == ESandboxBodyState::GetUp && HitImpulseNs.Size() >= Body.Tuning.Thresholds.FlinchImpulseNs && (HitImpulseNs | Felt) > 0.0)
		{
			// Getting up, a hit is felt as it is standing: the struck part gives way and its muscles are weak for a
			// moment (the flinch's pose offset and weakening, each by its own clock). The body does not leave the
			// get-up for it: it goes on if it can, and is given up if the hit has thrown it off (FSandboxGetUp::Update).
			Body.FlinchGroup = Body.GroupOf(Body.FrameBone);
			Body.FlinchBone = Body.FrameBone;
			Body.FlinchImpulseNs = HitImpulseNs;
			Body.FlinchStartedS = Body.ElapsedS;
			Body.GetUpRunner->Run.bEased = false;
			++Body.GetUpView.Hits;
			UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: hit of %.1f N*s on %s while getting up, at %.3f s"), HitImpulseNs.Size(), *Body.FrameBone.ToString(), Body.ElapsedS);
			HitImpulseNs = FVector::ZeroVector;
		}
		else if (Body.MayBeginDownFlinch() && HitImpulseNs.Size() >= Body.Tuning.Thresholds.FlinchImpulseNs && (HitImpulseNs | Felt) > 0.0)
		{
			// L4, on the floor (reactions.lying_flinch): lying, a hit is felt as it is standing: the struck part gives way and its
			// muscles are weak for a moment, under a cover too. The body does not leave its state for it; what else a hit does to a
			// lying body (a cover, fear, a get-up put off) is decided where it was.
			// One contact is one flinch (the sixth reading: with the sum set back in the frame it was told, a push spread over
			// frames was a new flinch every second frame, each of a few N*s): while the same contact lasts, its sum grows and
			// the flinch grows with it, on the clock it began by. A new contact takes the place of one that still recovers
			// only if what it asks for now is no less (a later, weaker blow does not hand the first part its strength back).
			const double Full = FMath::Max(Reactions.FlinchPoseFullNs, KINDA_SMALL_NUMBER);
			const double LeftNow = Body.LyingFlinches > 0 && Reactions.FlinchRecoveryS > 0.0
				? FMath::Clamp(Body.LyingFlinchNs.Size() / Full, 0.0, 1.0) * FMath::Clamp(1.0 - (Body.ElapsedS - Body.LyingFlinchS) / Reactions.FlinchRecoveryS, 0.0, 1.0) : 0.0;
			if (HitStartedS == LyingFlinchContactS)
			{
				if (HitImpulseNs.Size() > Body.LyingFlinchNs.Size())
				{
					// (The part that gives is the one this frame struck when this frame brought more than all before it: a tap on
					// an arm and then a kick into the belly within the window is the belly's flinch; the seventh reading.)
					if (HitNs.Size() >= Body.LyingFlinchNs.Size())
					{
						Body.LyingFlinchGroup = Body.GroupOf(Body.FrameBone);
						Body.LyingFlinchBone = Body.FrameBone;
					}
					Body.LyingFlinchNs = HitImpulseNs;
				}
			}
			else if (FMath::Clamp(HitImpulseNs.Size() / Full, 0.0, 1.0) >= LeftNow)
			{
				Body.LyingFlinchGroup = Body.GroupOf(Body.FrameBone);
				Body.LyingFlinchBone = Body.FrameBone;
				Body.LyingFlinchNs = HitImpulseNs;
				Body.LyingFlinchS = Body.ElapsedS;
				LyingFlinchContactS = HitStartedS;
				++Body.LyingFlinches;
				UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: hit of %.1f N*s on %s while lying, at %.3f s: the struck part gives"), HitImpulseNs.Size(), *Body.FrameBone.ToString(), Body.ElapsedS);
			}
		}
	}

	// How much of the doubled-over pose is on: it comes in and goes out by its own clock, never in one step (a
	// target that jumps puts energy into the body). A body that lies or gets up lets it go.
	if (DeltaTime > 0.0)
	{
		const bool bHeld = Body.ElapsedS < Body.DoubledUntilS && Body.ElapsedS >= DoubledFromS && Body.States.Now != ESandboxBodyState::Lying && Body.States.Now != ESandboxBodyState::GetUp;
		Body.DoubledWeight = bHeld
			? FMath::Min(Body.DoubledWeight + DeltaTime / Reactions.DoubleOverInS, 1.0)
			: FMath::Max(Body.DoubledWeight - DeltaTime / Reactions.DoubleOverOutS, 0.0);
	}

	// The pressure follows the felt force.
	if (DeltaTime > 0.0)
	{
		const double Follow = Reactions.PressureS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / Reactions.PressureS) : 1.0;
		PressureN += (Felt / DeltaTime - PressureN) * Follow;
		if (PressureN.Size() < 1.0e-6)
		{
			PressureN = FVector::ZeroVector;
		}

		// The sustained force: the least of the last frames, so that only a push felt in all of them counts.
		const int32 Frames = FMath::Max(FMath::CeilToInt32(Reactions.HeldPushS / DeltaTime), 1);
		if (RecentForceN.Num() != Frames)
		{
			RecentForceN.Init(FVector::ZeroVector, Frames);
			RecentMomentNCm.Init(FVector2D::ZeroVector, Frames);
			RecentContactN.Init(FVector::ZeroVector, Frames);
			RecentNext = 0;
		}
		RecentForceN[RecentNext] = Felt / DeltaTime;
		RecentMomentNCm[RecentNext] = Body.FrameMomentNsCm / DeltaTime;
		// The press from contacts alone, apart from the holds (read only; the led get-up takes it, decision 14).
		RecentContactN[RecentNext] = Felt / DeltaTime;
		if (Reactions.HoldFelt > 0.5)
		{
			// A hold reaches the body through a joint and no contact tells of it: what the hands pull with is told
			// (TellHolds) and counts as a push that is kept up, for the lean, for the step and for a get-up that is pressed.
			for (const FSandboxBodyHold& Hold : Body.Sense.Holds)
			{
				RecentForceN[RecentNext] += Hold.PullN;
				RecentMomentNCm[RecentNext] += FVector2D(Hold.PullN.X, Hold.PullN.Y) * (Hold.PointCm.Z - Body.LastSupportHeightCm);
			}
		}
		RecentNext = (RecentNext + 1) % Frames;
		int32 Least = 0;
		int32 LeastContact = 0;
		for (int32 Index = 1; Index < Frames; ++Index)
		{
			if (RecentForceN[Index].SizeSquared() < RecentForceN[Least].SizeSquared())
			{
				Least = Index;
			}
			if (RecentContactN[Index].SizeSquared() < RecentContactN[LeastContact].SizeSquared())
			{
				LeastContact = Index;
			}
		}
		Body.SustainedN = RecentForceN[Least];
		Body.SustainedMomentNCm = RecentMomentNCm[Least];
		Body.SustainedContactN = RecentContactN[LeastContact];
	}

	Body.FrameImpulseNs = FVector::ZeroVector;
	Body.FrameSizeNs = 0.0;
	FrameSlowNs = 0.0;
	Body.FrameMomentNsCm = FVector2D::ZeroVector;
	Body.FrameBone = NAME_None;
	Body.FrameBoneImpulseNs = 0.0;
}


void FSandboxBodyFeel::OnHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit)
{
	SANDBOX_TIMED_SCOPE(OnBodyHit, BodyHit);
	// An arm resting against the character's own side is neither a hit nor support.
	if (!Body.bStarted || !OtherComponent || OtherComponent == Body.Mesh)
	{
		// L3 (behaviour.palm_hold): but what a hand that lays its palm presses on the struck body with is summed, for the hold's own
		// use (nothing at all while no palm holds).
		if (Body.bStarted && OtherComponent == Body.Mesh && (Body.PalmRun[0].bPlaced || Body.PalmRun[1].bPlaced))
		{
			static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
			for (int32 Side = 0; Side < 2; ++Side)
			{
				// Counted from the hand's side only: a contact between two of the body's parts is told to both of them (the
				// reading of 29 November: taken from either side, every press was summed twice). A hand that lies on the other
				// hand of the same hold touches too.
				const FName Other = Hit.MyBoneName == Hands[Side] ? Hit.BoneName : NAME_None;
				const bool bOnOtherHand = Other == Hands[1 - Side] && Body.PalmRun[1 - Side].bPlaced &&
					(Body.PalmRun[1 - Side].Bone == Body.PalmRun[Side].Bone || (IsTrunkBone(Body.PalmRun[1 - Side].Bone) && IsTrunkBone(Body.PalmRun[Side].Bone)));
				if (Body.PalmRun[Side].bPlaced && !Other.IsNone() && (Other == Body.PalmRun[Side].Bone || (IsTrunkBone(Other) && IsTrunkBone(Body.PalmRun[Side].Bone))))
				{
					Body.PalmRun[Side].FrameNs += NormalImpulse.Size() * 0.01;
				}
				else if (Body.PalmRun[Side].bPlaced && bOnOtherHand)
				{
					// Kept apart (the second reading of 29 November): summed with the body's, every hold of two palms read the
					// hands' press on each other as a press on the trunk, the same figure for both hands.
					Body.PalmRun[Side].FrameHandNs += NormalImpulse.Size() * 0.01;
				}
			}
		}
		return;
	}
	// One report per pair of bodies and substep, in kg*cm/s. The impulse vector's sign follows the order
	// the solver holds the pair in; the normal is always given from this body's side, so the two together
	// give impulses that add up properly when one hand touches several of the character's bodies.
	const FVector ImpulseNs = Hit.ImpactNormal * (NormalImpulse.Size() * 0.01);

	// A hit is a contact with another body that moves under physics: a hand, a thrown prop. The floor
	// under the feet pushes back with the character's whole weight in every step and is no hit: it is what
	// the body stands on, and is kept for the sense of balance.
	// With reactions.thing_support, so is a thing with mass that pushes up on the body no harder in a substep
	// than standing or lying on it does (the owner's rule: a steady force from below is support, a sharp
	// impulse from the side or above is a hit). The body does not know what the thing is; a hand under a foot
	// reads the same.
	const bool bSimulated = OtherComponent->IsSimulatingPhysics(Hit.BoneName);
	const double SizeNs = ImpulseNs.Size();
	// What supports has a weight of its own and is not itself on its way up: a thing that stands, lies or is shoved aside
	// does, a hand has no weight (its gravity is off) and a thing thrown from below comes up at more than this. How hard
	// it pushes does not tell them apart: a fall onto a table is a hard push, and so is an uppercut.
	const bool bHasWeight = bSimulated && OtherComponent->IsGravityEnabled();
	// Decision 504 (reactions.fell_by_speed_min_kg): a light thing's speed fells nothing by itself.
	const bool bLightThing = Body.Tuning.Reactions.FellBySpeedMinKg > 0.0 && bHasWeight && OtherComponent->GetMass() < Body.Tuning.Reactions.FellBySpeedMinKg;
	const bool bThingSupports = bSimulated && Body.Tuning.Reactions.ThingSupport > 0.5 && SizeNs > 0.0 && bHasWeight && ImpulseNs.Z >= 0.7 * SizeNs &&
		OtherComponent->GetPhysicsLinearVelocityAtPoint(Hit.ImpactPoint, Hit.BoneName).Z <= Body.Tuning.Reactions.ThingSupportMaxUpMps * 100.0;
	if (!bSimulated || bThingSupports)
	{
		if (Body.IsFootBone(Hit.MyBoneName))
		{
			const FVector ThingCmS = bThingSupports ? OtherComponent->GetPhysicsLinearVelocityAtPoint(Hit.ImpactPoint, Hit.BoneName) : FVector::ZeroVector;
			const double PushNs = FMath::Max(ImpulseNs.Z, 0.0);
			Body.SupportVelocitySum += FVector2D(ThingCmS.X, ThingCmS.Y) * PushNs;
			Body.SupportVelocityWeight += PushNs;
		}
		Body.bWorldTouched = true;
		// The trunk or the head on the floor: what a fall ends with (UpdateState lets the muscles go after it).
		const ESandboxMuscleGroup Group = Body.GroupOf(Hit.MyBoneName);
		// L2 (balance.regroup_always), a sum only: what the world presses on besides the feet and the shins (a wall against
		// a shoulder, a table's edge against a thigh).
		if ((Group != ESandboxMuscleGroup::Legs && Group != ESandboxMuscleGroup::Toes) || Hit.MyBoneName == Body.ThighBoneName[0] || Hit.MyBoneName == Body.ThighBoneName[1])
		{
			Body.HeldFrameNs += SizeNs;
		}
		Body.bTrunkTouched = Body.bTrunkTouched || Group == ESandboxMuscleGroup::Spine || Group == ESandboxMuscleGroup::Neck;
		// R3: a hand or a forearm that meets the world while the body falls (kept apart from N6's, which only its reach reads).
		if (Group == ESandboxMuscleGroup::Arms && Body.FallRunner->Run.bActive)
		{
			const FSandboxBoneFacts Bone = Body.BoneTable.Of(Hit.MyBoneName);
			if (Bone.bHandOrForearm)
			{
				Body.FallRunner->Run.bTouchFrame[Bone.Side == 1 ? 1 : 0] = true;
			}
		}
		const FSandboxSensedBody* SensedBody = Body.SenseBody(Hit.MyBoneName);
		if (SensedBody && Body.Sense.SupportImpulseNs.IsValidIndex(SensedBody->InstanceBodyIndex))
		{
			Body.Sense.SupportImpulseNs[SensedBody->InstanceBodyIndex] += ImpulseNs;
		}
		return;
	}
	// Decision 199 (reactions.hit_by_speed): what of this contact the thing brought coming at the body too slowly to strike it is a press.
	if (Body.Tuning.Reactions.HitBySpeed > 0.5 && SizeNs > 0.0)
	{
		const double ShareNow = Body.HitShareBySpeed(OtherComponent, Hit.ImpactPoint, ImpulseNs / SizeNs);
		// One contact, by how it began: within the flinch's window after it began, the speed it came at then holds.
		USandboxBodyController::FComingContact* Contact = Body.ComingContacts.FindByPredicate([OtherComponent](const USandboxBodyController::FComingContact& Seen) { return Seen.Component.Get() == OtherComponent; });
		if (!Contact)
		{
			Contact = &Body.ComingContacts.AddDefaulted_GetRef();
			Contact->Component = OtherComponent;
			Contact->LastS = -1.0e9;
		}
		if (Body.ElapsedS - Contact->LastS > Body.Tuning.Thresholds.FlinchWindowS)
		{
			Contact->StartS = Body.ElapsedS;
			Contact->StartShare = ShareNow;
		}
		Contact->LastS = Body.ElapsedS;
		// Decision 506 (reactions.fell_by_speed_driven_share): a light thing that has brought more than that share of its own momentum
		// has a hand behind it and keeps the rules of speed; only a free one loses them (decision 504).
		bool bLightFree = bLightThing;
		if (bLightThing && Body.Tuning.Reactions.FellBySpeedDrivenShare > 0.0)
		{
			// One blow: begun anew with the contact, and also the flinch's window after it began (a thing that rests on the body and
			// presses would otherwise add up to a driven one).
			if (Contact->BlowStartS < Contact->StartS || Body.ElapsedS - Contact->BlowStartS > Body.Tuning.Thresholds.FlinchWindowS)
			{
				Contact->BlowStartS = Body.ElapsedS;
				Contact->BlowNs = 0.0;
				Contact->ComesMps = 0.0;
				Contact->HeadMps = 0.0;
				Contact->LegMps[0] = 0.0;
				Contact->LegMps[1] = 0.0;
			}
			const double ThingMps = Body.ComesMpsOf(OtherComponent, Hit.ImpactPoint, ImpulseNs / SizeNs);
			Contact->BlowNs += SizeNs;
			Contact->ComesMps = FMath::Max(Contact->ComesMps, ThingMps);
			if (Body.GroupOf(Hit.MyBoneName) == ESandboxMuscleGroup::Neck)
			{
				Contact->HeadMps = FMath::Max(Contact->HeadMps, ThingMps);
			}
			for (int32 Side = 0; Side < 2; ++Side)
			{
				if (Hit.MyBoneName == Body.CalfBoneName[Side] || Hit.MyBoneName == Body.FootBoneName[Side] || (Body.IsFootBone(Hit.MyBoneName) && Body.BoneTable.SideOf(Hit.MyBoneName) == Side))
				{
					Contact->LegMps[Side] = FMath::Max(Contact->LegMps[Side], ThingMps);
				}
			}
			bLightFree = Contact->BlowNs <= Body.Tuning.Reactions.FellBySpeedDrivenShare * OtherComponent->GetMass() * Contact->ComesMps;
		}
		const double Share = Body.ElapsedS - Contact->StartS <= Body.Tuning.Thresholds.FlinchWindowS ? FMath::Max(Contact->StartShare, ShareNow) : ShareNow;
		FrameSlowNs += SizeNs * (1.0 - Share);
		// FR-46 by speed (reactions.sweep_fell_from_mps): how fast the thing came at a lower leg (read here, judged with the leg's blow; read
		// in every run for the sweep table, which reports it: nothing here moves a body).
		{
			for (int32 Side = 0; Side < 2; ++Side)
			{
				if (Hit.MyBoneName == Body.CalfBoneName[Side] || Hit.MyBoneName == Body.FootBoneName[Side] || (Body.IsFootBone(Hit.MyBoneName) && Body.BoneTable.SideOf(Hit.MyBoneName) == Side))
				{
					const double Mps = Body.ComesMpsOf(OtherComponent, Hit.ImpactPoint, ImpulseNs / SizeNs);
					// One blow's speed, as the leg's sum: begun anew after the flinch's window without a contact, and also that long after
					// it began (a foot that keeps pressing on a shin would otherwise keep the speed it came with for good; the second reading).
					if (Body.ElapsedS - LegComesS[Side] > Body.Tuning.Thresholds.FlinchWindowS || Body.ElapsedS - LegComesStartS[Side] > Body.Tuning.Thresholds.FlinchWindowS)
					{
						LegComesMps[Side] = 0.0;
						LegComesStartS[Side] = Body.ElapsedS;
					}
					LegComesMps[Side] = FMath::Max(LegComesMps[Side], bLightFree ? 0.0 : bLightThing ? FMath::Max(Mps, Contact->LegMps[Side]) : Mps);
					LegComesS[Side] = Body.ElapsedS;
					Body.Telemetry.LegComesMaxMps[Side] = FMath::Max(Body.Telemetry.LegComesMaxMps[Side], Mps);
				}
			}
			// Decision 507 (reactions.sharp_leg_thing_ns): how fast a thing with weight came at a leg (read only while the switch is on).
			if (Body.Tuning.Reactions.SharpLegThingNs > 0.0 && bHasWeight && Body.GroupOf(Hit.MyBoneName) == ESandboxMuscleGroup::Legs)
			{
				if (Body.ElapsedS - LegThingComesS > Body.Tuning.Thresholds.FlinchWindowS || Body.ElapsedS - LegThingComesStartS > Body.Tuning.Thresholds.FlinchWindowS)
				{
					LegThingComesMps = 0.0;
					LegThingComesStartS = Body.ElapsedS;
				}
				LegThingComesMps = FMath::Max(LegThingComesMps, Body.ComesMpsOf(OtherComponent, Hit.ImpactPoint, ImpulseNs / SizeNs));
				LegThingComesS = Body.ElapsedS;
			}
			// Decision 525 (behaviour.look_thing_ns): how fast a thing with weight that no hand holds came at the body (read only while on).
			if (Body.Tuning.Behaviour.LookThingNs > 0.0 && bHasWeight && !OtherComponent->ComponentHasTag(TEXT("SandboxHeld")))
			{
				if (Body.ElapsedS - Body.LookThingComesS > Body.Tuning.Thresholds.FlinchWindowS || Body.ElapsedS - Body.LookThingComesStartS > Body.Tuning.Thresholds.FlinchWindowS)
				{
					Body.LookThingComesMps = 0.0;
					Body.LookThingComesStartS = Body.ElapsedS;
				}
				Body.LookThingComesMps = FMath::Max(Body.LookThingComesMps, Body.ComesMpsOf(OtherComponent, Hit.ImpactPoint, ImpulseNs / SizeNs));
				Body.LookThingComesS = Body.ElapsedS;
			}
			// Decision 530 (behaviour.look_down_struck): a thing with weight that no hand holds on a leg or a foot (a hand has no gravity; a
			// bat the player swings down on a thigh is his blow, looked at as his).
			if (Body.Tuning.Behaviour.LookDownStruck > 0.5 && bHasWeight && !OtherComponent->ComponentHasTag(TEXT("SandboxHeld")) &&
				(Body.GroupOf(Hit.MyBoneName) == ESandboxMuscleGroup::Legs || Body.GroupOf(Hit.MyBoneName) == ESandboxMuscleGroup::Toes))
			{
				Body.DownThingS = Body.ElapsedS;
			}
			// Decision 522 (balance.lead_trip_ns): a led leg that runs into a thing with weight, not a light one, trips the body: the lead is
			// dropped at once, the step under way not finished (the thing is in its way), and the body is its own.
			// (A thing in the way, not one thrown at the leg: one that comes at it faster than a person's foot meets a thing that lies still is a
			// hit, answered by the hit's rules. Fixed: it only tells "lying in the way" from "thrown".)
			// (Not a thing the player holds, SandboxHeld: that is a push of the player's, not a thing lying in the way. A toe counts as the leg.)
			constexpr double TripThingMaxMps = 1.0;
			const ESandboxMuscleGroup TripGroup = Body.GroupOf(Hit.MyBoneName);
			if (Body.Tuning.Balance.LeadTripNs > 0.0 && bHasWeight && !bLightThing && Body.IsClipLed() && !OtherComponent->ComponentHasTag(TEXT("SandboxHeld")) &&
				(TripGroup == ESandboxMuscleGroup::Legs || TripGroup == ESandboxMuscleGroup::Toes) &&
				Body.ComesMpsOf(OtherComponent, Hit.ImpactPoint, ImpulseNs / SizeNs) < TripThingMaxMps)
			{
				// (Summed over the window from its first contact, as every sum here: a foot that keeps pushing a thing slowly along is not
				// tripped by the push's length.)
				if (Body.ElapsedS - Body.LeadTripLastS > Body.Tuning.Thresholds.FlinchWindowS || Body.ElapsedS - Body.LeadTripStartS > Body.Tuning.Thresholds.FlinchWindowS)
				{
					Body.LeadTripSumNs = 0.0;
					Body.LeadTripStartS = Body.ElapsedS;
				}
				Body.LeadTripSumNs += SizeNs;
				Body.LeadTripLastS = Body.ElapsedS;
				if (Body.LeadTripSumNs >= Body.Tuning.Balance.LeadTripNs)
				{
					++Body.LeadTrips;
					Body.bLeadTripped = true;
					UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: the led %s runs into %s with %.1f N*s at %.3f s: the body is tripped"),
						*Hit.MyBoneName.ToString(), *GetNameSafe(OtherComponent), Body.LeadTripSumNs, Body.ElapsedS);
					Body.LeadTripSumNs = 0.0;
					// (Dropped in the tick, as a hit's drop is: changing the body's state inside the contact's dispatch let the contacts
					// after it in the same dispatch see a body no longer led; the night's last reading.)
					Body.bLeadTripDue = true;
					LeadTripWhy = FString::Printf(TEXT("its %s ran into a thing on its way"), *Hit.MyBoneName.ToString());
				}
			}
			// Decision 519 (reactions.sharp_arm_thing_ns): how fast a free thing with weight came at an arm (read only while the switch is on).
			if (Body.Tuning.Reactions.SharpArmThingNs > 0.0 && bHasWeight && !OtherComponent->ComponentHasTag(TEXT("SandboxHeld")) &&
				Body.GroupOf(Hit.MyBoneName) == ESandboxMuscleGroup::Arms)
			{
				if (Body.ElapsedS - ArmThingComesS > Body.Tuning.Thresholds.FlinchWindowS || Body.ElapsedS - ArmThingComesStartS > Body.Tuning.Thresholds.FlinchWindowS)
				{
					ArmThingComesMps = 0.0;
					ArmThingComesStartS = Body.ElapsedS;
				}
				ArmThingComesMps = FMath::Max(ArmThingComesMps, Body.ComesMpsOf(OtherComponent, Hit.ImpactPoint, ImpulseNs / SizeNs));
				ArmThingComesS = Body.ElapsedS;
			}
			// A knockdown by speed (reactions.knockdown_head_from_mps): how fast the thing came at the head, as at a lower leg above (read in
			// every run, control.head_comes_upright_mps).
			if (Body.GroupOf(Hit.MyBoneName) == ESandboxMuscleGroup::Neck)
			{
				const double Mps = Body.ComesMpsOf(OtherComponent, Hit.ImpactPoint, ImpulseNs / SizeNs);
				if (Body.ElapsedS - HeadComesS > Body.Tuning.Thresholds.FlinchWindowS || Body.ElapsedS - HeadComesStartS > Body.Tuning.Thresholds.FlinchWindowS)
				{
					HeadComesMps = 0.0;
					HeadComesStartS = Body.ElapsedS;
				}
				HeadComesMps = FMath::Max(HeadComesMps, bLightFree ? 0.0 : bLightThing ? FMath::Max(Mps, Contact->HeadMps) : Mps);
				HeadComesS = Body.ElapsedS;
				// Decision 501 (reactions.sharp_head_thing_ns, knockdown_head_speed_hands_only): the same, kept apart for a thing with
				// weight and for a hand (read only while either switch is on).
				if (Body.Tuning.Reactions.SharpHeadThingNs > 0.0 || Body.Tuning.Reactions.KnockdownHeadSpeedHandsOnly > 0.5)
				{
					double& ComesMps = bHasWeight ? HeadThingComesMps : HeadHandComesMps;
					double& ComesS = bHasWeight ? HeadThingComesS : HeadHandComesS;
					double& ComesStartS = bHasWeight ? HeadThingComesStartS : HeadHandComesStartS;
					if (Body.ElapsedS - ComesS > Body.Tuning.Thresholds.FlinchWindowS || Body.ElapsedS - ComesStartS > Body.Tuning.Thresholds.FlinchWindowS)
					{
						ComesMps = 0.0;
						ComesStartS = Body.ElapsedS;
					}
					ComesMps = FMath::Max(ComesMps, Mps);
					ComesS = Body.ElapsedS;
				}
				if (Body.States.Now == ESandboxBodyState::Standing || Body.States.Now == ESandboxBodyState::Flinch || Body.States.Now == ESandboxBodyState::Stagger)
				{
					Body.Telemetry.HeadComesMaxMps = FMath::Max(Body.Telemetry.HeadComesMaxMps, Mps);
				}
			}
			// A sharp blow on the trunk (reactions.sharp_from_mps): how fast the thing came at the trunk, as at the head above (read only
			// while the switch is on).
			// Decision 515: a thing with weight that no hand holds is kept apart while reactions.sharp_trunk_thing_ns is over 0. A hand that
			// holds a thing tags it "SandboxHeld", once a hand (FSandboxGrabJoint); the body reads the tag as it reads the thing's gravity.
			if (Body.Tuning.Reactions.SharpFromMps > 0.0 && IsTrunkBone(Hit.MyBoneName))
			{
				const double Mps = Body.ComesMpsOf(OtherComponent, Hit.ImpactPoint, ImpulseNs / SizeNs);
				// Decision 520 (reactions.sharp_trunk_light_ns): a light thing no hand drives is kept apart from both, first.
				const bool bLight = Body.Tuning.Reactions.SharpTrunkLightNs > 0.0 && bLightFree && !OtherComponent->ComponentHasTag(TEXT("SandboxHeld"));
				const bool bFreeThing = !bLight && Body.Tuning.Reactions.SharpTrunkThingNs > 0.0 && bHasWeight && !OtherComponent->ComponentHasTag(TEXT("SandboxHeld"));
				double& ComesMps = bLight ? TrunkLightComesMps : bFreeThing ? TrunkThingComesMps : TrunkComesMps;
				double& ComesS = bLight ? TrunkLightComesS : bFreeThing ? TrunkThingComesS : TrunkComesS;
				double& ComesStartS = bLight ? TrunkLightComesStartS : bFreeThing ? TrunkThingComesStartS : TrunkComesStartS;
				if (Body.ElapsedS - ComesS > Body.Tuning.Thresholds.FlinchWindowS || Body.ElapsedS - ComesStartS > Body.Tuning.Thresholds.FlinchWindowS)
				{
					ComesMps = 0.0;
					ComesStartS = Body.ElapsedS;
				}
				ComesMps = FMath::Max(ComesMps, Mps);
				ComesS = Body.ElapsedS;
			}
		}
	}
	Body.Telemetry.ContactImpulseNs += ImpulseNs.Size();
	++Body.Telemetry.ContactReports;
	Body.FeelImpulse(Hit.MyBoneName, ImpulseNs, Hit.ImpactPoint);
}

