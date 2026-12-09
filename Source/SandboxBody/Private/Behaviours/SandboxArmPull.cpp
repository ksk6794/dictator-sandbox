#include "SandboxArmPull.h"

#include "SandboxBodyController.h"
#include "SandboxOffer.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"
#include "SandboxBodyShared.h"

using SandboxBodyShared::MergeTurn;

void FSandboxArmPull::Tick(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateArmPull);
	const FSandboxLifeTuning& Life = Body.Tuning.Life;
	static const FName Chain[2][3] = { { FName(TEXT("hand_l")), FName(TEXT("lowerarm_l")), FName(TEXT("upperarm_l")) },
		{ FName(TEXT("hand_r")), FName(TEXT("lowerarm_r")), FName(TEXT("upperarm_r")) } };
	// Fixed, the shape of the spread and no sizes: each time is from this share of its value to that.
	constexpr double Shortest = 0.7;
	constexpr double Longest = 1.3;
	const auto About = [this](double Seconds, double From, double To)
	{
		return Seconds * FMath::Lerp(From, To, Body.IdleDraw(FSandboxChance::EPurpose::ArmPull, Draws));
	};
	for (int32 Side = 0; Side < 2; ++Side)
	{
		bool bHeld = false;
		double HeldN = 0.0;
		for (const FSandboxBodyHold& Hold : Body.Sense.Holds)
		{
			if (Hold.Bone == Chain[Side][0] || Hold.Bone == Chain[Side][1] || Hold.Bone == Chain[Side][2])
			{
				bHeld = true;
				HeldN = FMath::Max(HeldN, Hold.ForceN);
			}
		}
		// On its feet, and the arm nobody else's: not a palm's, not the guard's, not a hand offered.
		const bool bCan = Life.ArmPull > 0.5 && bHeld && Body.IsUpright() && Body.States.Now != ESandboxBodyState::GetUp && !Body.IsPosedFromOutside() && !Body.PalmRun[Side].bOn &&
			!Body.PalmRun[Side].bLetting && Body.GuardSide != Side && !(Body.Offer->State().bActive && Body.Offer->State().Side == Side);
		double Goal = 0.0;
		if (!bCan)
		{
			SinceS[Side] = -1.0;
			UntilS[Side] = -1.0;
		}
		else
		{
			if (SinceS[Side] < 0.0)
			{
				SinceS[Side] = Body.ElapsedS;
				NextS[Side] = Body.ElapsedS + About(Life.ArmPullDelayS, Shortest, Longest);
				UntilS[Side] = -1.0;
			}
			if (UntilS[Side] >= 0.0 && Body.ElapsedS >= UntilS[Side])
			{
				UntilS[Side] = -1.0;
				NextS[Side] = Body.ElapsedS + About(Life.ArmPullRestS, Shortest, Longest);
			}
			// A pull begins only on a body that stands (one that catches its balance has its arms for that) and against a hand that
			// holds, not one that pulls (arm_pull_max_n): begun whenever due, three more of the pull table's 93 pulls ended in a
			// fall and grab_pull_standing passed 2 runs of 5 for 5. A pull under way ends as the body leaves its stand.
			if (UntilS[Side] >= 0.0 && Body.States.Now != ESandboxBodyState::Standing)
			{
				UntilS[Side] = -1.0;
				NextS[Side] = Body.ElapsedS + About(Life.ArmPullRestS, Shortest, Longest);
			}
			if (UntilS[Side] < 0.0 && Body.ElapsedS >= NextS[Side] && Body.States.Now == ESandboxBodyState::Standing && HeldN <= Life.ArmPullMaxN)
			{
				UntilS[Side] = Body.ElapsedS + About(Life.ArmPullS, Shortest, Longest);
				++Body.BehaviourView.ArmPulls;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: pulls its held %s arm in at %.3f s, for %.2f s (the hand holds with %.0f N)"), Side == 0 ? TEXT("left") : TEXT("right"),
					Body.ElapsedS, UntilS[Side] - Body.ElapsedS, HeldN);
			}
			Goal = UntilS[Side] >= 0.0 ? 1.0 : 0.0;
		}
		const double Step = Life.ArmPullInS > 0.0 ? DeltaTime / Life.ArmPullInS : 1.0;
		Share[Side] = Goal > Share[Side] ? FMath::Min(Share[Side] + Step, 1.0) : FMath::Max(Share[Side] - Step, 0.0);
	}
	Body.BehaviourView.ArmPullS += Share[0] > 0.0 || Share[1] > 0.0 ? DeltaTime : 0.0;
}

void FSandboxArmPull::AddTurns(TArray<FSandboxPoseTurn>& Turns) const
{
	TArray<FSandboxPoseTurn> Added;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (Share[Side] <= 0.0)
		{
			continue;
		}
		Body.PoseRig.BuildTurns(Side == 1 ? FSandboxPoseTuning::Mirrored(Body.Tuning.Poses.ArmPull) : Body.Tuning.Poses.ArmPull, FMath::SmoothStep(0.0, 1.0, Share[Side]), Added);
		for (const FSandboxPoseTurn& Turn : Added)
		{
			MergeTurn(Turns, Turn.MeshBoneIndex, Turn.Turn);
		}
	}
}

bool FSandboxArmPull::IsActive() const
{
	return Body.Tuning.Life.ArmPull > 0.5 || Share[0] > 0.0 || Share[1] > 0.0;
}
