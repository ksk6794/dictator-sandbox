#include "SandboxStayDown.h"

#include "SandboxBodyController.h"
#include "SandboxGetUp.h"
#include "SandboxCover.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"
#include "SandboxOffer.h"

void FSandboxStayDown::Tick(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateStayDown);
	const FSandboxBehaviourTuning& Limits = Body.Tuning.Behaviour;
	// Near, and with the margin once near (so that the line is not crossed back and forth); measured by MeasureViewer this tick.
	const double ViewerCm = Body.BehaviourView.ViewerLastCm;
	bNear = ViewerCm >= 0.0 && ViewerCm < Limits.NearCm + (bNear ? Limits.NearMarginCm : 0.0);
	// get_up (step 8 in part) and give_hand (its rest) set the disposition aside: in the tick they are told, or with
	// behaviour.command_cover_react command_react_s after (a person answers a spoken word in 0.2 to 1.0 s, C39; the cover was let go in the
	// command's own tick, and the get-up that followed waited for the body to lie still after it: 1.1 to 1.7 s in four of the 150).
	// The wish to stay down is set aside at once (no get-up is turned back or held back for it: the second reading found a get-up the command
	// had stopped lowering turned back again 0.15 s later); only the pose waits for the command to be heard.
	const bool bHeardLater = Limits.CommandCoverReact > 0.5;
	const auto Heard = [this, &Limits, bHeardLater](double TellS) { return !bHeardLater || Body.ElapsedS - TellS >= Limits.CommandReactS - KINDA_SMALL_NUMBER; };
	const bool bCommandAside = Body.bGetUpCommanded && (!Body.BehaviourView.Commands.IsValidIndex(Body.CommandRecord) || Heard(Body.BehaviourView.Commands[Body.CommandRecord].TellS));
	const bool bOfferAside = Body.Offer->State().bActive && (!Body.BehaviourView.Offers.IsValidIndex(Body.Offer->State().Record) || Heard(Body.BehaviourView.Offers[Body.Offer->State().Record].TellS));
	const bool bAfraidNear = Limits.StayDown > 0.5 && Body.IsAfraid() && bNear;
	const bool bWanted = bAfraidNear && !Body.bGetUpCommanded && !Body.Offer->State().bActive;
	// The pose's own wish: the same, but a command set aside only once heard (with the switch at 0, exactly bWanted).
	const bool bPoseWanted = bAfraidNear && !bCommandAside && !bOfferAside;
	if (bWants && !bWanted)
	{
		ReleasedS = Body.ElapsedS;
	}
	bWants = bWanted;
	if (Body.States.Now == ESandboxBodyState::GetUp || Body.IsUpright())
	{
		Body.bAfraidGivenUp = false;
		Body.bOfferedGivenUp = false;
		Body.bProtectGivenUp = false;
		Body.bGaveUpToCover = false;
	}
	Body.Cover->Measure();
	if (bWanted && Body.States.Now == ESandboxBodyState::Lying)
	{
		Body.BehaviourView.HeldBackS += DeltaTime;
	}

	// A get-up under way when the player comes near the afraid body: turned back after the reaction to what it sees (perception.react_s).
	if (bWanted && Body.States.Now == ESandboxBodyState::GetUp && !Body.GetUpRunner->State().bLowering)
	{
		if (NearSinceS < 0.0)
		{
			NearSinceS = Body.ElapsedS;
		}
		if (Body.ElapsedS - NearSinceS >= Body.Tuning.Perception.ReactS - KINDA_SMALL_NUMBER)
		{
			const double NearS = NearSinceS;
			NearSinceS = -1.0;
			Body.GetUpRunner->TurnBack(ESandboxGiveUp::Afraid, NearS, FString::Printf(TEXT("afraid (%.2f), the player %.0f cm away"), Body.BehaviourView.Fear, ViewerCm));
		}
	}
	else if (Body.States.Now != ESandboxBodyState::GetUp || !bWanted)
	{
		NearSinceS = -1.0;
	}

	// How fast the pelvis and the head come down while lowered and for a second after (read only).
	if (Body.BehaviourView.Lowerings.Num() > 0 && ((Body.States.Now == ESandboxBodyState::GetUp && Body.GetUpRunner->State().bLowering) || Body.ElapsedS <= Body.LoweringWatchUntilS))
	{
		FSandboxBehaviourView::FLowering& Lowering = Body.BehaviourView.Lowerings.Last();
		const FSandboxSensedBody* PelvisBody = Body.SenseBody(Body.Tuning.Rig.Pelvis);
		const FSandboxSensedBody* HeadBody = Body.SenseBody(Body.Tuning.Rig.Head);
		if (PelvisBody && PelvisBody->IsValidBodyInstance() && -PelvisBody->GetUnrealWorldVelocity().Z * 0.01 > Lowering.PelvisDownMps)
		{
			Lowering.PelvisDownMps = -PelvisBody->GetUnrealWorldVelocity().Z * 0.01;
			Lowering.PelvisDownAtS = Body.ElapsedS;
		}
		if (HeadBody && HeadBody->IsValidBodyInstance() && -HeadBody->GetUnrealWorldVelocity().Z * 0.01 > Lowering.HeadDownMps)
		{
			Lowering.HeadDownMps = -HeadBody->GetUnrealWorldVelocity().Z * 0.01;
			Lowering.HeadDownAtS = Body.ElapsedS;
		}
	}

	// The protective pose: lying (or going down from an attempt it gave up afraid or to cover a struck place) while it stays down, or for
	// protect_hold_s after a hit that starts a cover (StartCover: the head, the trunk, the groin, a leg; step 6 in part).
	const bool bDownNow = Body.States.Now == ESandboxBodyState::Lying || (Body.States.Now == ESandboxBodyState::Falling && (Body.bAfraidGivenUp || Body.bProtectGivenUp));
	const bool bCovering = Limits.Protect > 0.5 && Body.ElapsedS < Body.Cover->UntilS;
	const bool bPose = (bPoseWanted || bCovering) && bDownNow && !Body.bHeldUp;
	// Covering after a hit, the struck place's pose; staying down, the head's.
	const USandboxBodyController::ECoverPlace WantedPlace = bCovering ? Body.Cover->StruckPlace : USandboxBodyController::ECoverPlace::Head;
	if (bPose != Body.Cover->bPosed || (bPose && WantedPlace != Body.Cover->PosePlace))
	{
		// C39 (behaviour.command_cover_react): the pose let go, in this tick, for a command heard is that command's first change of a target
		// (not while a hit's cover holds it: the second reading; only when the pose would still be held to stay down but for the command, the
		// body down and not held up: a cover that timed out, a leg taken hold of or a body held up is no answer to it, the third).
		const int32 AsideRecord = Body.bGetUpCommanded ? Body.CommandRecord : Body.Offer->State().bActive ? Body.Offer->State().CommandIndex : INDEX_NONE;
		if (bHeardLater && Body.Cover->bPosed && !bPose && !bCovering && bAfraidNear && bDownNow && !Body.bHeldUp && (bCommandAside || bOfferAside) &&
			Body.BehaviourView.Commands.IsValidIndex(AsideRecord) && Body.BehaviourView.Commands[AsideRecord].CoverLetGoS < 0.0)
		{
			Body.BehaviourView.Commands[AsideRecord].CoverLetGoS = Body.ElapsedS;
		}
		Body.Cover->bPosed = bPose;
		Body.Cover->PosePlace = WantedPlace;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s %s"), Body.ElapsedS, bPose ? TEXT("the body covers itself") : TEXT("the body lets its cover go"));
		Body.PoseBlendOverrideS = Limits.ProtectBlendS;
		Body.ApplyPose();
		Body.PoseBlendOverrideS = -1.0;
	}
	if (bPose)
	{
		Body.BehaviourView.ProtectS += DeltaTime;
	}
	// Its muscles come up to hold the pose and go down again over the pose's blend (exact: nothing while the share is 0).
	const double WantedShare = bPose ? 1.0 : 0.0;
	if (Body.Cover->PoseShare != WantedShare)
	{
		const double Step = Limits.ProtectBlendS > 0.0 ? DeltaTime / Limits.ProtectBlendS : 1.0;
		Body.Cover->PoseShare = WantedShare > Body.Cover->PoseShare ? FMath::Min(Body.Cover->PoseShare + Step, 1.0) : FMath::Max(Body.Cover->PoseShare - Step, 0.0);
		Body.PushTuningToControls();
	}
	// Audit 10 (life.cover_tire): a cover held with no hit tires: its legs, trunk and neck let go, the arms stay.
	Body.Cover->SinceS = !bPose ? -1.0 : Body.Cover->SinceS < 0.0 ? Body.ElapsedS : Body.Cover->SinceS;
	const double TireGoal = Body.Tuning.Life.CoverTire > 0.5 && bPose && !bCovering && Body.ElapsedS - Body.Cover->SinceS >= Body.Tuning.Life.CoverTireAfterS ? 1.0 : 0.0;
	if (Body.Cover->TireNow != TireGoal)
	{
		const double Step = Body.Tuning.Life.CoverTireInS > 0.0 ? DeltaTime / Body.Tuning.Life.CoverTireInS : 1.0;
		Body.Cover->TireNow = TireGoal > Body.Cover->TireNow ? FMath::Min(Body.Cover->TireNow + Step, 1.0) : FMath::Max(Body.Cover->TireNow - Step, 0.0);
		Body.PushTuningToControls();
	}
	Body.BehaviourView.CoverTireMax = FMath::Max(Body.BehaviourView.CoverTireMax, Body.Cover->TireNow);
	Body.BehaviourView.CoverTiredS += Body.Cover->TireNow >= 0.5 ? DeltaTime : 0.0;
	// Decision 435 (life.cover_peek): a body that stays down afraid under the head's cover peeks now and then at the one it fears.
	const FSandboxLifeTuning& Life = Body.Tuning.Life;
	FVector PeekViewerCm;
	const bool bPeekCan = Life.CoverPeek > 0.5 && bPose && Body.Cover->PosePlace == USandboxBodyController::ECoverPlace::Head && !bCovering && bAfraidNear && Body.Cover->SinceS >= 0.0 &&
		Body.ElapsedS - Body.Cover->SinceS >= Life.CoverPeekAfterS && Body.NearestViewer(Limits.NearCm + Limits.NearMarginCm, PeekViewerCm);
	if (!bPeekCan)
	{
		Body.Cover->PeekDueS = -1.0;
		Body.Cover->PeekUntilS = -1.0;
	}
	else if (Body.Cover->PeekUntilS >= 0.0)
	{
		if (Body.ElapsedS >= Body.Cover->PeekUntilS)
		{
			Body.Cover->PeekUntilS = -1.0;
			Body.Cover->PeekDueS = Body.ElapsedS + FMath::Lerp(Life.CoverPeekEveryMinS, FMath::Max(Life.CoverPeekEveryMaxS, Life.CoverPeekEveryMinS),
				Body.IdleDraw(FSandboxChance::EPurpose::CoverPeek, Body.Cover->PeekDraws));
		}
	}
	else if (Body.Cover->PeekDueS < 0.0)
	{
		Body.Cover->PeekDueS = Body.ElapsedS + Life.CoverPeekEveryMinS * Body.IdleDraw(FSandboxChance::EPurpose::CoverPeek, Body.Cover->PeekDraws);
	}
	else if (Body.ElapsedS >= Body.Cover->PeekDueS)
	{
		Body.Cover->PeekDueS = -1.0;
		Body.Cover->PeekUntilS = Body.ElapsedS + Life.CoverPeekS;
		++Body.BehaviourView.CoverPeeks;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the covered body peeks at the player at %.3f s, for %.2f s"), Body.ElapsedS, Life.CoverPeekS);
	}
	const double PeekGoal = Body.Cover->PeekUntilS >= 0.0 ? 1.0 : 0.0;
	if (Body.Cover->PeekShare != PeekGoal)
	{
		const double Step = Life.CoverPeekInS > 0.0 ? DeltaTime / Life.CoverPeekInS : 1.0;
		Body.Cover->PeekShare = PeekGoal > Body.Cover->PeekShare ? FMath::Min(Body.Cover->PeekShare + Step, 1.0) : FMath::Max(Body.Cover->PeekShare - Step, 0.0);
		Body.PushTuningToControls();
	}
	Body.BehaviourView.CoverPeekMax = FMath::Max(Body.BehaviourView.CoverPeekMax, Body.Cover->PeekShare);
}
