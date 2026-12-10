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
	bNear = IsNear(ViewerCm, Limits.NearCm, Limits.NearMarginCm, bNear);
	// get_up (step 8 in part) and give_hand (its rest) set the disposition aside: in the tick they are told, or with
	// behaviour.command_cover_react command_react_s after (a person answers a spoken word in 0.2 to 1.0 s, C39; the cover was let go in the
	// command's own tick, and the get-up that followed waited for the body to lie still after it: 1.1 to 1.7 s in four of the 150).
	// The wish to stay down is set aside at once (no get-up is turned back or held back for it: the second reading found a get-up the command
	// had stopped lowering turned back again 0.15 s later); only the pose waits for the command to be heard.
	const bool bHeardLater = Limits.CommandCoverReact > 0.5;
	const auto Heard = [this, &Limits, bHeardLater](double TellS) { return !bHeardLater || Body.ElapsedS - TellS >= Limits.CommandReactS - KINDA_SMALL_NUMBER; };
	const bool bCommandAside = Body.bGetUpCommanded && (!Body.BehaviourView.Commands.IsValidIndex(Body.CommandRecord) || Heard(Body.BehaviourView.Commands[Body.CommandRecord].TellS));
	const bool bOfferAside = Body.Offer->State().bActive && (!Body.BehaviourView.Offers.IsValidIndex(Body.Offer->State().Record) || Heard(Body.BehaviourView.Offers[Body.Offer->State().Record].TellS));
	// The pose's own wish: the same, but a command set aside only once heard (with the switch at 0, exactly bWanted).
	const FWishes Wish = Wishes(Limits.StayDown > 0.5, Body.IsAfraid(), bNear, Body.bGetUpCommanded, Body.Offer->State().bActive, bCommandAside, bOfferAside);
	const bool bAfraidNear = Wish.bAfraidNear;
	const bool bWanted = Wish.bWanted;
	const bool bPoseWanted = Wish.bPoseWanted;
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

	// The protective pose, its tire and its peeks: the cover's own.
	Body.Cover->TickPose(DeltaTime, bPoseWanted, bAfraidNear, bCommandAside, bOfferAside, bHeardLater);
}
