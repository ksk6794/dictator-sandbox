#include "SandboxGetUp.h"
#include "SandboxBodyLimbs.h"
#include "SandboxBodySupport.h"
#include "SandboxBodyStateFlow.h"
#include "SandboxBodyPose.h"
#include "SandboxBodyMuscles.h"
#include "SandboxBodyClips.h"

#include "SandboxBodyController.h"
#include "SandboxCarryAim.h"
#include "PhysicsControlComponent.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"
#include "SandboxBodyProbe.h"
#include "SandboxCover.h"
#include "SandboxOffer.h"
#include "SandboxStruggle.h"
#include "SandboxTablePalms.h"
#include "SandboxFall.h"
#include "SandboxStayDown.h"
#include "SandboxFear.h"
#include "SandboxHeldArms.h"

bool FSandboxGetUp::Begin(FString& OutError)
{
	SANDBOX_SCOPE(StartGetUp);
	// Decision 202 (getup.table_palms): a body that lies bent over a tabletop, its feet on the floor, lays its palms on it first.
	if (Body.Tuning.GetUp.TablePalms > 0.5)
	{
		double FloorZ = 0.0;
		FVector Palms[2] = { FVector::ZeroVector, FVector::ZeroVector };
		FVector Alongs[2] = { FVector::ZeroVector, FVector::ZeroVector };
		bool bSides[2] = { false, false };
		double TopZ = 0.0;
		Body.PartBodyPose->SetPalmAxes();
		if (Body.IsOverSurface(FloorZ, false) && Body.TablePalms->Find(FloorZ, Palms, Alongs, bSides, TopZ))
		{
			return Body.TablePalms->Begin(Palms, Alongs, bSides, TopZ, OutError);
		}
	}
	// R2, step 9 (getup.roll, the owner's decision 50): a body on its side rolls onto its back or its front by its own muscles first,
	// and the clip begins from there. The matcher then leaves out the get-ups that begin on a side.
	if (Body.Tuning.GetUp.Roll > 0.5)
	{
		double SideDeg = 0.0;
		bool bOnLeft = false;
		bool bFacingDown = false;
		const bool bRead = ReadLyingSide(SideDeg, bOnLeft, bFacingDown);
		if (bRead && SideDeg >= Body.Tuning.GetUp.RollSideDeg)
		{
			return StartRoll(SideDeg, bOnLeft, bFacingDown, OutError);
		}
		// Decision 384 (getup.turn_front): a body on its back turns over a side onto its front first, and rises from there. Not one
		// that lies over a tabletop or a seat with its feet on the floor: it rises by the part of a clip that fits it.
		double OverFloorZ = 0.0;
		// (Not a body a hand holds by any part: it gets up as it lies, on the hand it was offered or against the hold, as before the turn.)
		if (bRead && Body.Tuning.GetUp.TurnFront > 0.5 && !bFacingDown && !Body.bHeldUp && Body.Sense.Holds.Num() == 0 && !(Body.Tuning.GetUp.OverSurface > 0.5 && Body.IsOverSurface(OverFloorZ, true)))
		{
			return StartRoll(SideDeg, bOnLeft, bFacingDown, OutError);
		}
	}
	return StartClip(true, OutError);
}

bool FSandboxGetUp::ReadLyingSide(double& OutSideDeg, bool& bOutOnLeft, bool& bOutFacingDown) const
{
	static const FName Hips[2] = { TEXT("thigh_l"), TEXT("thigh_r") };
	const FSandboxSensedBody* Pelvis = Body.SenseBody(Body.Tuning.Rig.Pelvis);
	const FSandboxSensedBody* Chest = Body.SenseBody(Body.Tuning.Rig.Chest);
	if (Body.Mesh->GetBoneIndex(Hips[0]) == INDEX_NONE || Body.Mesh->GetBoneIndex(Hips[1]) == INDEX_NONE || !Pelvis || !Pelvis->IsValidBodyInstance() ||
		!Chest || !Chest->IsValidBodyInstance())
	{
		return false;
	}
	// The hip joints are the thighs' bone origins, as the mesh has them from the simulated bodies.
	return FSandboxBodyProbe::LyingSide(Body.Mesh->GetBoneLocation(Hips[0]), Body.Mesh->GetBoneLocation(Hips[1]), Pelvis->GetUnrealWorldTransform().GetLocation(),
		Chest->GetUnrealWorldTransform().GetLocation(), OutSideDeg, bOutOnLeft, bOutFacingDown);
}

bool FSandboxGetUp::IsSideBlocked(bool bLeft) const
{
	static const FName Hips[2] = { TEXT("thigh_l"), TEXT("thigh_r") };
	const FSandboxSensedBody* Pelvis = Body.SenseBody(Body.Tuning.Rig.Pelvis);
	const FSandboxSensedBody* Chest = Body.SenseBody(Body.Tuning.Rig.Chest);
	UWorld* World = Body.GetWorld();
	if (!World || !Pelvis || !Chest || Body.Mesh->GetBoneIndex(Hips[0]) == INDEX_NONE || Body.Mesh->GetBoneIndex(Hips[1]) == INDEX_NONE)
	{
		return false;
	}
	FVector Left = Body.Mesh->GetBoneLocation(Hips[0]) - Body.Mesh->GetBoneLocation(Hips[1]);
	Left.Z = 0.0;
	const FVector PelvisCm = Pelvis->GetUnrealWorldTransform().GetLocation();
	FVector Along = Chest->GetUnrealWorldTransform().GetLocation() - PelvisCm;
	Along.Z = 0.0;
	if (!Left.Normalize() || !Along.Normalize())
	{
		return false;
	}
	// Fixed: a box a lying trunk turns into, beside it from the hips to the shoulders, a body's width out, from 10 cm over the floor under a
	// lying pelvis to a lying shoulder's height. It only says "beside the body"; nothing of the turn is tuned by it.
	constexpr double OutCm = 45.0;
	constexpr double HalfAlongCm = 30.0;
	constexpr double HalfAcrossCm = 18.0;
	constexpr double HalfUpCm = 16.0;
	constexpr double UpCm = 14.0;
	const FVector Centre = PelvisCm + Along * HalfAlongCm + Left * (bLeft ? OutCm : -OutCm) + FVector(0.0, 0.0, UpCm);
	const FQuat Turn = FRotationMatrix::MakeFromXY(Along, Left).ToQuat();
	FCollisionQueryParams Query(SCENE_QUERY_STAT(SandboxTurnSide), false, Body.GetOwner());
	// Decision 527: the player's own body too (in a headset an upright capsule of a type of its own that blocks the body; with the static
	// world, things and bodies alone a body on its back turned over toward a player standing 55 to 65 cm beside it, fell back against his
	// legs and lay). Not every object type: a scenario's spectator, a pawn's query sphere at the world's origin, is under a body laid there.
	// (Fixed: the project's object type PlayerBody is the first game channel, Config/DefaultEngine.ini; this module does not know the
	// interaction module that names it.)
	constexpr ECollisionChannel PlayerBodyType = ECC_GameTraceChannel1;
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
	Objects.AddObjectTypesToQuery(PlayerBodyType);
	return World->OverlapAnyTestByObjectType(Centre, Turn, Objects, FCollisionShape::MakeBox(FVector(HalfAlongCm, HalfAcrossCm, HalfUpCm)), Query);
}

bool FSandboxGetUp::StartRoll(double SideDeg, bool bOnLeft, bool bFacingDown, FString& OutError)
{
	if (!Body.Mesh->GetBodyInstance(Body.Tuning.Rig.Pelvis))
	{
		OutError = TEXT("the pelvis has no body");
		return false;
	}
	// Decision 524 (getup.turn_away): a body on its back turns over the clear side when the side it lies toward has something beside it.
	// Fixed: only a body that lies nearly flat, whose side is a toss-up; one already tipped onto a side would roll back over its back the
	// long way (a body tipped 43 degrees, turned the other way, failed its get-up five times beside the table).
	constexpr double TurnAwayFlatDeg = 20.0;
	if (Body.Tuning.GetUp.TurnAway > 0.5 && Body.Tuning.GetUp.TurnFront > 0.5 && Body.Sense.Holds.Num() == 0 && SideDeg < TurnAwayFlatDeg &&
		IsSideBlocked(bOnLeft) && !IsSideBlocked(!bOnLeft))
	{
		bOnLeft = !bOnLeft;
		++Body.TurnsAway;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: something lies beside the body's %s side at %.3f s: it turns over its %s"),
			bOnLeft ? TEXT("right") : TEXT("left"), Body.ElapsedS, bOnLeft ? TEXT("left") : TEXT("right"));
	}
	// Which way: by where the front looks, or as getup.roll_way says; after an attempt with a roll that was given up, the other way
	// (the same roll from the same place fails the same way).
	const int32 Way = FMath::RoundToInt32(Body.Tuning.GetUp.RollWay);
	bool bToFront = Way == 1 ? true : Way == 2 ? false : bFacingDown;
	// (Only when the way is not set: since decision 195 every roll goes onto the back, and the roll onto the front, which the owner
	// did not take, is not to come back after an attempt given up.)
	if (Body.GivenUpRollWay != INDEX_NONE && Way == 0)
	{
		bToFront = Body.GivenUpRollWay == 0;
	}
	// Decision 384 (getup.turn_front): every roll is a turn onto the front; from a side it begins with the stage that goes over.
	const bool bTurn = Body.Tuning.GetUp.TurnFront > 0.5 && Body.Sense.Holds.Num() == 0;
	if (bTurn)
	{
		bToFront = true;
	}
	Run = FSandboxGetUpRun();
	Run.bRolling = true;
	Run.bRollOnLeft = bOnLeft;
	Run.bRollToFront = bToFront;
	if (bTurn)
	{
		Run.TurnStage = SideDeg >= Body.Tuning.GetUp.RollSideDeg ? 2 : 0;
		Run.TurnStageAtS = Body.ElapsedS;
	}
	FSandboxGetUpRoll Roll;
	Roll.AtS = Body.ElapsedS;
	Roll.bOnLeft = bOnLeft;
	Roll.bToFront = bToFront;
	Roll.FromDeg = SideDeg;
	Roll.bFacingDownFrom = bFacingDown;
	Body.GetUpView.Rolls.Add(Roll);
	Body.PartBodyStateFlow->BeginAttemptHolds();
	Body.PartBodyStateFlow->BeginAttemptView();
	Body.GetUpView.Clip.Reset();
	// L6 again (getup.roll_staged; decision 193): the target is first where the body lies, so that the muscles coming up pull it
	// nowhere (the pose it lay in is its fall's, which it does not lie in: at full strength that turned it onto its back), and the
	// trunk is held there while the limbs go to their supports.
	if (Body.Tuning.GetUp.RollStaged > 0.5 || bTurn)
	{
		USandboxAnimInstance* Animation = Body.AnimInstance();
		FString PoseError;
		if (Animation && Body.PoseRig.Build(Body.Tuning.Poses.Stance, Run.RollLay, PoseError))
		{
			const TArray<FTransform>& Space = Body.Mesh->GetComponentSpaceTransforms();
			const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
			bool bAll = Run.RollLay.Num() > 0;
			for (FSandboxPoseBone& Bone : Run.RollLay)
			{
				const int32 Parent = Skeleton.GetParentIndex(Bone.MeshBoneIndex);
				if (!Space.IsValidIndex(Bone.MeshBoneIndex) || !Space.IsValidIndex(Parent))
				{
					bAll = false;
					break;
				}
				Bone.Rotation = (Space[Parent].GetRotation().Inverse() * Space[Bone.MeshBoneIndex].GetRotation()).GetNormalized();
			}
			if (bAll)
			{
				Animation->SetTargetPose(Run.RollLay, 0.0);
			}
			else
			{
				Run.RollLay.Reset();
			}
		}
	}
	// The pose is the roll's (ApplyPose, through the state's tuning), and the muscles come up from nothing as for any get-up.
	if (Run.TurnStage == 0)
	{
		Body.PartBodyStateFlow->EnterState(ESandboxBodyState::GetUp, FString::Printf(TEXT("lay still for %.2f s; turns from its back over its %s side onto its front (%.0f deg)"),
			Body.PartBodyStateFlow->GetUpRestS(), bOnLeft ? TEXT("left") : TEXT("right"), SideDeg));
		return true;
	}
	Body.PartBodyStateFlow->EnterState(ESandboxBodyState::GetUp, FString::Printf(TEXT("lay still for %.2f s; rolls onto its %s from its %s side (%.0f deg)"), Body.PartBodyStateFlow->GetUpRestS(),
		bToFront ? TEXT("front") : TEXT("back"), bOnLeft ? TEXT("left") : TEXT("right"), SideDeg));
	return true;
}

void FSandboxGetUp::PlaceTurnPalm(int32 Side)
{
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	static const FName Uppers[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	static const FName Lowers[2] = { FName(TEXT("lowerarm_l")), FName(TEXT("lowerarm_r")) };
	// How high the wrist of a hand that lies flat on the floor is over it: half the hand's thickness and the skin. Fixed: a measure of the hand.
	constexpr double WristOverFloorCm = 3.0;
	USandboxAnimInstance* Animation = Body.AnimInstance();
	const FSandboxSensedBody* Pelvis = Body.SenseBody(Body.Tuning.Rig.Pelvis);
	const FSandboxSensedBody* Chest = Body.SenseBody(Body.Tuning.Rig.Chest);
	const int32 End = Body.Mesh->GetBoneIndex(Hands[Side]);
	double FloorZ = 0.0;
	if (!Animation || End == INDEX_NONE || !Pelvis || !Pelvis->IsValidBodyInstance() || !Chest || !Chest->IsValidBodyInstance() || !Body.PartBodyClips->SurfaceUnderPelvis(FloorZ))
	{
		return;
	}
	const FVector Shoulders[2] = { Body.Mesh->GetBoneLocation(Uppers[0]), Body.Mesh->GetBoneLocation(Uppers[1]) };
	const FVector Up = (Chest->GetUnrealWorldTransform().GetLocation() - Pelvis->GetUnrealWorldTransform().GetLocation()).GetSafeNormal();
	const FVector Along = FVector(Up.X, Up.Y, 0.0).GetSafeNormal();
	const FVector Left = Shoulders[0] - Shoulders[1];
	// The way the body goes over: level, across its length, where its front looks (FSandboxBodyProbe::LyingSide's front). The point is
	// measured from the shoulder that lies: the body does not come down flat, it stays propped with the other shoulder some 50 cm up,
	// and a point the shoulders' width out (where that shoulder would land) was 63 to 69 cm from it, past the arm's reach: the wrist
	// hung 11 to 29 cm over the floor.
	const FVector Front = FVector::CrossProduct(Up, Left.GetSafeNormal());
	FVector Out = Front - Along * (Front | Along);
	Out.Z = 0.0;
	Out = Out.GetSafeNormal();
	FVector Point = Shoulders[1 - Side] + Out * Body.Tuning.GetUp.TurnPalmOutCm - Along * Body.Tuning.GetUp.TurnPalmBackCm;
	if (Along.IsNearlyZero() || Out.IsNearlyZero())
	{
		return;
	}
	Point.Z = FloorZ + WristOverFloorCm;
	// The elbow up and a little out and back, as an arm that props the chest has it (the mesh's space).
	const FVector Pole = Body.Mesh->GetComponentTransform().InverseTransformVectorNoScale(FVector::UpVector + Out * 0.4 - Along * 0.4).GetSafeNormal();
	Animation->SetLimbBend(End, Pole, FVector::XAxisVector, /*bEaseTwice*/ true, /*bAnatomicHinge*/ true);
	FSandboxJointLimits ShoulderRange;
	FSandboxJointLimits ElbowRange;
	if (FSandboxPoseRig::ReadJointLimits(Body.Mesh, Uppers[Side], ShoulderRange) && FSandboxPoseRig::ReadJointLimits(Body.Mesh, Lowers[Side], ElbowRange))
	{
		Animation->SetLimbRanges(End, ShoulderRange, ElbowRange);
	}
	Body.PartBodyLimbs->WriteLimbTarget(ESandboxLimbUser::Palm, TEXT("TurnPalm"), *Animation, End, Point, 1.0, Body.Tuning.GetUp.TurnPalmBlendS);
	Body.PartBodyPose->SetPalmAxes();
	FSandboxPoseRig::ReadJointLimits(Body.Mesh, Hands[Side], Body.PalmWristLimits[Side]);
	// The fingers toward the head and a little in, the palm down.
	Animation->SetLimbEndAim(End, (Along - Out * 0.3).GetSafeNormal(), FVector(0.0, 0.0, -1.0), Body.HandAlongLocal[Side], Body.PalmLocal[Side], Body.PalmWristLimits[Side], 1.0,
		Body.Tuning.GetUp.TablePalmAimFadeFromDeg, Body.Tuning.GetUp.TablePalmAimFadeToDeg);
	bTurnPalm[Side] = true;
	TurnPalmCm[Side] = Point;
	UE_LOG(LogSandbox, Display, TEXT("Body controller: the turn lays its %s palm on the floor at %.3f s, %.0f cm from its shoulder"), Side == 0 ? TEXT("left") : TEXT("right"),
		Body.ElapsedS, FVector::Dist(Point, Shoulders[Side]));
}

bool FSandboxGetUp::TurnPalmsInReach() const
{
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	static const FName Uppers[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	static const FName Lowers[2] = { FName(TEXT("lowerarm_l")), FName(TEXT("lowerarm_r")) };
	// A hand is laid at about its arm's full length from a shoulder that is still up and comes down to it: a place is lost only
	// well beyond that. A fifth of the arm's length, fixed: it says "clearly away", not "at full stretch".
	constexpr double LostBeyond = 1.5;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (!bTurnPalm[Side])
		{
			continue;
		}
		const FVector Shoulder = Body.Mesh->GetBoneLocation(Uppers[Side]);
		const FVector Elbow = Body.Mesh->GetBoneLocation(Lowers[Side]);
		const FVector Wrist = Body.Mesh->GetBoneLocation(Hands[Side]);
		if ((TurnPalmCm[Side] - Shoulder).Size() > LostBeyond * ((Elbow - Shoulder).Size() + (Wrist - Elbow).Size()))
		{
			return false;
		}
	}
	return true;
}

void FSandboxGetUp::ReleaseTurnPalms(bool bAtOnce)
{
	// Decision 389: let go because the get-up ended otherwise or the hand's place is one no longer. Over a tenth of a second, fixed: it
	// says "at once, without a jump of the target in one frame" (over turn_palm_release_s the body moves away under the fading target
	// and the arm swings after a place it has left: a target that stepped 144 to 165 degrees in a frame).
	constexpr double AtOnceS = 0.1;
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	USandboxAnimInstance* Animation = Body.AnimInstance();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (!bTurnPalm[Side])
		{
			continue;
		}
		bTurnPalm[Side] = false;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the turn's %s hand is let go at %.3f s over %.2f s"), Side == 0 ? TEXT("left") : TEXT("right"), Body.ElapsedS, bAtOnce ? 0.1 : Body.Tuning.GetUp.TurnPalmReleaseS);
		const int32 End = Body.Mesh->GetBoneIndex(Hands[Side]);
		if (Animation && End != INDEX_NONE)
		{
			// From its last target, the bend kept, as the palms on a tabletop are let go.
			Body.PartBodyLimbs->WriteLimbTarget(ESandboxLimbUser::Palm, TEXT("TurnPalmRelease"), *Animation, End, TurnPalmCm[Side], 0.0, bAtOnce ? AtOnceS : Body.Tuning.GetUp.TurnPalmReleaseS);
		}
	}
}

void FSandboxGetUp::TickRoll(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateRoll);
	if (Body.bHeldUp)
	{
		Body.PartBodyStateFlow->GiveUpGetUp(ESandboxGiveUp::HeldUp, TEXT("the body is held up"));
		return;
	}
	// The muscles come up from nothing, as in a clip's ease (UpdateGetUp).
	if (!Run.bEased)
	{
		Body.PartBodyMuscles->PushTuningToControls();
		const bool bHitOver = Body.PartBodyStateFlow->IsHitOverInState();
		Run.bEased = Body.PartBodyStateFlow->GetUpEase() >= 1.0 && bHitOver;
	}
	// Nothing of the world pulls on a body that rolls: a hit while it rolls has no authority to take, and is not judged again by the clip.
	Body.CarryYieldSeenS = FMath::Max(Body.CarryYieldSeenS, Body.FlinchStartedS);
	// How long and how hard a hand held the body while it rolled (read only), as while it follows a clip.
	Body.PartBodyStateFlow->MeasureGetUpHolds(DeltaTime);
	Body.GetUpView.PressedMaxN = FMath::Max(Body.GetUpView.PressedMaxN, Body.SustainedN.Size());
	double SideDeg = 90.0;
	bool bOnLeft = false;
	bool bFacingDown = false;
	const double TookS = Body.ElapsedS - Body.States.EnteredS;
	// Hips that give no line (a degenerate pose) are read as still on the side: the roll then ends by roll_s, never not at all.
	const bool bRead = ReadLyingSide(SideDeg, bOnLeft, bFacingDown);
	FSandboxGetUpRoll& Roll = Body.GetUpView.Rolls.Last();
	if (bRead)
	{
		Roll.ToDeg = SideDeg;
		Roll.bFacingDownTo = bFacingDown;
	}
	else
	{
		SideDeg = 90.0;
	}
	bool bDone = false;
	if (Run.TurnStage != INDEX_NONE)
	{
		// Decision 384 (getup.turn_front): the turn's stages. Gathered by its time; pushed until the hips' line stands on its side;
		// over until the front looks down, each at the latest getup.turn_wait_s after its pose has come in; settled by its time.
		const double StageS = Body.ElapsedS - Run.TurnStageAtS;
		const bool bDown = bRead && bFacingDown && SideDeg <= Body.Tuning.GetUp.RollDoneDeg;
		// Decision 387 (getup.turn_palm): going over, once the front looks down the hand that comes over is laid on the floor where its
		// shoulder will come down, as a support, and stays. (Laid as the going over began, out of its reach across the body, the
		// stretched arm met the floor before the body was over and held it on its side; laid as the front first looked down, it pushed
		// a body that had come onto its side slowly back onto its back: not before the hips are TurnPalmFromDeg from level or less.)
		if (Body.Tuning.GetUp.TurnPalm > 0.5 && Run.TurnStage == 2 && bRead && bFacingDown && SideDeg <= Body.Tuning.GetUp.TurnPalmFromDeg &&
			!bTurnPalm[Run.bRollOnLeft ? 1 : 0] && !Run.bTurnPalmLost)
		{
			PlaceTurnPalm(Run.bRollOnLeft ? 1 : 0);
			Run.TurnPalmAtS = bTurnPalm[Run.bRollOnLeft ? 1 : 0] ? Body.ElapsedS : -1.0;
		}
		// Decision 389: a hand whose place has left its arm's reach, or from which the body has rolled back, front up, is let go at once
		// and the turn goes on without it (beside a wall the laid hand stayed under a body that came back onto its back, and through the
		// clip from the back that followed).
		if ((bTurnPalm[0] || bTurnPalm[1]) && ((bRead && !bFacingDown) || !TurnPalmsInReach()))
		{
			UE_LOG(LogSandbox, Display, TEXT("Body controller: the turn lets its hand go at %.3f s (%s)"), Body.ElapsedS,
				bRead && !bFacingDown ? TEXT("the body rolled back, its front up") : TEXT("its place is out of the arm's reach"));
			ReleaseTurnPalms(true);
			Run.TurnPalmAtS = -1.0;
			Run.bTurnPalmLost = true;
		}
		// Propped on that hand, its front down: the going over is done whether or not the body lies flat (it rises from the prop).
		const bool bPropped = Run.TurnStage == 2 && Run.TurnPalmAtS >= 0.0 && bRead && bFacingDown &&
			Body.ElapsedS - Run.TurnPalmAtS >= Body.Tuning.GetUp.TurnPalmBlendS + Body.Tuning.GetUp.TurnPalmPropS;
		const bool bNext = Run.TurnStage == 0 ? StageS >= Body.Tuning.GetUp.TurnGatherS :
			Run.TurnStage == 1 ? (bRead && (SideDeg >= Body.Tuning.GetUp.TurnSideDeg || bFacingDown)) || StageS >= Body.Tuning.GetUp.TurnPushS + Body.Tuning.GetUp.TurnWaitS :
			Run.TurnStage == 2 ? (bDown && Run.TurnPalmAtS < 0.0) || bPropped || StageS >= Body.Tuning.GetUp.TurnOverS + Body.Tuning.GetUp.TurnWaitS :
			Run.TurnStage == 4 ? StageS >= Body.Tuning.GetUp.TurnFreeS :
			StageS >= Body.Tuning.GetUp.TurnSettleS;
		if (!bNext)
		{
			return;
		}
		// (Once: a turn that waits for its trunk to be still, getup.roll_still_s, comes here every tick of the wait.)
		if (Body.ElapsedS - Run.RollStillSeenS > 0.02)
		{
			UE_LOG(LogSandbox, Display, TEXT("Body controller: the turn's stage %d is over at %.2f s after %.2f s: the hips %.0f deg from level, the front %s"),
				Run.TurnStage, Body.ElapsedS, StageS, SideDeg, bFacingDown ? TEXT("down") : TEXT("up"));
		}
		// (A body that did not come over does not settle: its clip is chosen as it lies.)
		// (A body propped on its hand does not settle either: it rises from the prop. Laid flat first, it lay 1 s and rose 1.1 s later,
		// and the settled pose under a laid hand turned two bodies of four back onto their backs.)
		if (Run.TurnStage < 2 || (Run.TurnStage == 2 && bDown && !bPropped && Run.TurnPalmAtS < 0.0 && Body.Tuning.GetUp.TurnSettleS > 0.0))
		{
			++Run.TurnStage;
			Run.TurnStageAtS = Body.ElapsedS;
			Body.PartBodyPose->ApplyPose();
			return;
		}
		// C49 (decision 459): propped, it frees the arm it lay on before its clip.
		if (Run.TurnStage == 2 && bPropped && Body.Tuning.GetUp.TurnFreeS > 0.0)
		{
			Run.TurnStage = 4;
			Run.TurnStageAtS = Body.ElapsedS;
			Body.PartBodyPose->ApplyPose();
			return;
		}
		bDone = bDown || bPropped || (Run.TurnStage == 3 && bRead && bFacingDown) || (Run.TurnStage == 4 && bRead && bFacingDown);
		Run.bTurnedOver = bRead && bFacingDown;
		Run.bTurnPropped = bPropped && Run.bTurnedOver;
	}
	else
	{
		// L6 again (getup.roll_staged): the limbs are at their supports; now the trunk turns over them.
		const bool bStaged = Body.Tuning.GetUp.RollStaged > 0.5;
		if (bStaged && !Run.bRollTrunk && TookS >= Body.Tuning.GetUp.RollLimbsS)
		{
			Run.bRollTrunk = true;
			Body.PartBodyPose->ApplyPose();
		}
		// The pose has come in: on toward getup.roll_push times it until roll_s, so that the target never stands still (C19).
		const double PushFromS = bStaged ? Body.Tuning.GetUp.RollLimbsS + Body.Tuning.GetUp.RollTrunkS : Body.Tuning.GetUp.RollBlendS;
		if (!Run.bRollPushed && (!bStaged || Run.bRollTrunk) && TookS >= PushFromS && Body.Tuning.GetUp.RollPush != 1.0)
		{
			Run.bRollPushed = true;
			Body.PartBodyPose->ApplyPose();
		}
		// (Staged, the roll is over once the trunk has turned too: the limbs going to their supports tip the hips past roll_done_deg.)
		bDone = SideDeg <= Body.Tuning.GetUp.RollDoneDeg && (!bStaged || TookS >= PushFromS);
		if (!bDone && TookS < Body.Tuning.GetUp.RollS)
		{
			return;
		}
	}
	// C49 (decision 459; getup.roll_still_s, roll_still_dps): a roll that is over waits, up to roll_still_s, for the trunk to turn
	// slower than roll_still_dps before its clip is chosen and laid where the body is.
	const bool bEndsPropped = Run.TurnStage == 2 && Run.TurnPalmAtS >= 0.0;
	if (Body.Tuning.GetUp.RollStillS > 0.0 && (!bEndsPropped || Body.Tuning.GetUp.RollStillPropped > 0.5))
	{
		// (Counted from the tick the wait was first reached in a row: a turn whose prop was lost goes back to its stage, and the
		// wait begins again when it is over.)
		constexpr double WaitTickGapS = 0.02;
		if (Run.RollStillFromS < 0.0 || Body.ElapsedS - Run.RollStillSeenS > WaitTickGapS)
		{
			Run.RollStillFromS = Body.ElapsedS;
		}
		Run.RollStillSeenS = Body.ElapsedS;
		double SpinDps = 0.0;
		for (const FName& Trunk : { Body.Tuning.Rig.Pelvis, Body.Tuning.Rig.Chest })
		{
			const FSandboxSensedBody* Sensed = Body.SenseBody(Trunk);
			if (Sensed && Sensed->IsValidBodyInstance())
			{
				SpinDps = FMath::Max(SpinDps, FMath::RadiansToDegrees(Sensed->GetUnrealWorldAngularVelocityInRadians().Size()));
			}
		}
		const double WaitedS = Body.ElapsedS - Run.RollStillFromS;
		if (SpinDps > Body.Tuning.GetUp.RollStillDps && WaitedS < Body.Tuning.GetUp.RollStillS)
		{
			return;
		}
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the roll waited %.2f s for the trunk to be still: it turns %.0f deg/s"), WaitedS, SpinDps);
	}
	// Decision 387: the hands laid on the floor stay there while the clip's push off the floor begins (UpdateGetUp lets them go).
	// (Decision 389: not under a body that did not end front down: it rises by another clip.)
	if (!Run.bTurnedOver)
	{
		ReleaseTurnPalms(true);
	}
	TurnPalmReleaseAtS = Body.ElapsedS + Body.Tuning.GetUp.TurnPalmHoldS;
	Roll.DurationS = TookS;
	Roll.bDone = bDone;
	Roll.Ended = bDone ? TEXT("rolled") : Run.TurnStage != INDEX_NONE ? TEXT("turn_wait_s") : TEXT("roll_s");
	Run.bRolling = false;
	Run.bRolled = true;
	UE_LOG(LogSandbox, Display, TEXT("Body controller: the roll is over at %.2f s after %.2f s: the hips %.0f deg from level (%s)"), Body.ElapsedS, TookS, SideDeg,
		bDone ? TEXT("rolled") : TEXT("its time ran out"));
	// Under the clip the body keeps the pose it lay in, as without a roll.
	Body.PartBodyPose->ApplyPose();
	FString Error;
	if (!StartClip(false, Error))
	{
		Body.bGetUpBroken = true;
		UE_LOG(LogSandbox, Error, TEXT("Body controller: the body cannot get up and stays down: %s"), *Error);
		Body.PartBodyStateFlow->GiveUpGetUp(ESandboxGiveUp::NoClip, FString::Printf(TEXT("no clip after the roll: %s"), *Error));
	}
}

bool FSandboxGetUp::StartClip(bool bNewAttempt, FString& OutError, bool bAfterTable)
{
	SANDBOX_SCOPE(StartClip);
	USandboxBodyController::FAssist* Pelvis = Body.FindPelvisAssist();
	const FSandboxSensedBody* Sensed = Pelvis ? Body.SenseBody(Pelvis->Bone) : nullptr;
	if (!Sensed || !Sensed->IsValidBodyInstance())
	{
		OutError = TEXT("the pelvis has no body");
		return false;
	}
	const FSandboxClipPose* Best = nullptr;
	FString BestPath;
	// The time in the clip the attempt begins from, and the clip's root in the world.
	double StartTimeS = 0.0;
	FTransform Frame;
	FSandboxGetUpStart StartView;
	FString How;
	// R2, step 10 (getup.fit_surface): the clip is laid on what the pelvis lies on, not on the floor last stood on.
	Body.bChoosingFloorSet = false;
	if (Body.Tuning.GetUp.FitSurface > 0.5)
	{
		Body.bChoosingFloorSet = Body.PartBodyClips->SurfaceUnderPelvis(Body.ChoosingFloorZ);
	}
	// FR-63 (getup.over_surface; decision 146): a body bent over a tabletop, or slumped on a seat, with both feet on the floor gets up
	// by the part of a clip that fits it, laid on the floor under its feet.
	Body.bChoosingOverSurface = false;
	// (Decision 202, the push from a tabletop: after its palms on the tabletop, the over-surface clip as well.)
	if (Body.Tuning.GetUp.OverSurface > 0.5 || bAfterTable)
	{
		double FloorZ = 0.0;
		if (Body.IsOverSurface(FloorZ, true))
		{
			Body.bChoosingOverSurface = true;
			Body.bChoosingFloorSet = true;
			Body.ChoosingFloorZ = FloorZ;
		}
	}
	// R2, step 8: the motion library's matcher chooses the clip (a get-up or its mirror image), the time and where it is laid (since
	// R2's rest the only choice: the rule by the pelvis's lean and getup.clip_* went).
	Body.bChoosingTableLegs = bAfterTable && Body.bChoosingOverSurface && Body.Tuning.GetUp.TableLegs > 0.5;
	const bool bMatched = Body.PartBodyClips->ChooseByMatch(BestPath, StartTimeS, Frame, StartView, OutError);
	Body.bChoosingTableLegs = false;
	if (!bMatched)
	{
		Body.bChoosingOverSurface = false;
		Body.bChoosingFloorSet = false;
		return false;
	}
	Best = Body.FindClip(BestPath);
	if (!Best)
	{
		Body.bChoosingOverSurface = false;
		Body.bChoosingFloorSet = false;
		OutError = FString::Printf(TEXT("the matcher chose '%s', which is not read"), *BestPath);
		return false;
	}
	// The variant's name says whether it is a mirror image (a key's mark would be taken for an extension by GetBaseFilename).
	const int32 Chosen = Body.MotionLibrary.FindVariant(BestPath);
	How = FString::Printf(TEXT("%sby '%s' from %.2f s (cost %.1f cm: places %.1f cm, lean %.1f deg; next '%s' %.1f cm)"), Body.bChoosingOverSurface ? TEXT("over a surface, ") : TEXT(""),
		Chosen != INDEX_NONE ? *Body.MotionLibrary.GetVariants()[Chosen].Name : *BestPath, StartTimeS, StartView.CostCm, StartView.PlacesCm, StartView.UpDeg,
		*StartView.Next, StartView.NextCostCm);
	const FTransform First = Best->PelvisAt(StartTimeS);
	// How far the clip as laid stands from the body (read only), before anything of the attempt moves.
	StartView.AtS = Body.ElapsedS;
	StartView.Clip = BestPath;
	StartView.bMirrored = BestPath.EndsWith(FSandboxMotionLibrary::MirrorMark);
	StartView.TimeS = StartTimeS;
	Body.PartBodyClips->MeasureStart(*Best, StartTimeS, Frame, StartView);
	const bool bFloorSet = Body.bChoosingFloorSet;
	const double FloorZ = Body.ChoosingFloorZ;
	const bool bOverSurfaceStart = Body.bChoosingOverSurface;
	Body.bChoosingOverSurface = false;
	Body.bChoosingFloorSet = false;
	StartView.FloorOverCm = bFloorSet ? FloorZ - Body.LastSupportHeightCm : 0.0;

	if (!Body.PartBodyClips->HoldClip(BestPath, StartTimeS, 0.0, OutError))
	{
		return false;
	}
	Body.GetUpView.Starts.Add(StartView);
	// At once and whole: it is the strength of the muscles that comes up from nothing, not the pose that comes in.
	Body.ClipHold.Share = 1.0;
	Body.ClipHold.CrossShare = 1.0;
	// After a roll the attempt goes on: what is known of its roll stays.
	const FSandboxGetUpRun Before = Run;
	Run = FSandboxGetUpRun();
	// (Decision 202: after the palms the attempt goes on, but it did not roll.)
	if (!bNewAttempt && !bAfterTable)
	{
		// Not bEased: the clip's own ease (the assist's, CarryEase) begins now, and is pushed until it is up.
		Run.bRolled = true;
		Run.bRollOnLeft = Before.bRollOnLeft;
		Run.bRollToFront = Before.bRollToFront;
	}
	Run.ClipStartedS = Body.ElapsedS;
	Run.StartIndex = Body.GetUpView.Starts.Num() - 1;
	Run.bFloorSet = bFloorSet;
	Run.bOverSurface = bOverSurfaceStart;
	// Decision 202 (the push from a tabletop): after the palms the trunk rises from the tabletop, with the table's rate, release and
	// step. Set whether or not the start is blended below (decision 254: a start pose that could not be read left it false).
	Run.bTablePush = bAfterTable && bOverSurfaceStart;
	Run.FloorZ = FloorZ;
	Run.Variant = Body.MotionLibrary.IsBuilt() ? Body.MotionLibrary.FindVariant(BestPath) : INDEX_NONE;
	Run.Path = BestPath;
	Run.Frame = Frame;
	// Every clip is led (the clip-following path went with R2's rest); decision 17 still counts each attempt as led or not.
	Run.bCarryAsked = true;
	// Decision 22 (getup.start_blend_s): the start goes from where the body is. The clip layer crosses from the body's own pose (each
	// bone's local rotation as the simulation has it now) to the clip's first pose over that time, and the carry's targets from where
	// each body lies (UpdateCarry). Read only of the body.
	if (Body.Tuning.GetUp.StartBlendS > 0.0)
	{
		TArray<FSandboxPoseBone> FromBones;
		Best->Evaluate(0.0, FromBones);
		const TArray<FTransform>& Space = Body.Mesh->GetComponentSpaceTransforms();
		const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
		bool bAll = FromBones.Num() > 0;
		// C25 (getup.start_from_target): after a roll, from the pose its muscles were asked for (what Physics Control cached), which
		// the trunk lags by up to 30 degrees at the roll's end: crossed from the body's own pose the targets stepped back by that.
		const bool bFromTarget = Body.Tuning.GetUp.StartFromTarget > 0.5 && !bNewAttempt && !bAfterTable && Body.Control != nullptr;
		for (FSandboxPoseBone& Bone : FromBones)
		{
			if (!Space.IsValidIndex(Bone.MeshBoneIndex))
			{
				bAll = false;
				break;
			}
			const int32 Parent = Skeleton.GetParentIndex(Bone.MeshBoneIndex);
			if (bFromTarget)
			{
				const FQuat ChildTarget = Body.Control->GetCachedBoneTransform(Body.Mesh, Skeleton.GetBoneName(Bone.MeshBoneIndex)).GetRotation();
				const FQuat ParentTarget = Parent != INDEX_NONE ? Body.Control->GetCachedBoneTransform(Body.Mesh, Skeleton.GetBoneName(Parent)).GetRotation() : FQuat::Identity;
				Bone.Rotation = (ParentTarget.Inverse() * ChildTarget).GetNormalized();
				continue;
			}
			const FQuat ParentRotation = Space.IsValidIndex(Parent) ? Space[Parent].GetRotation() : FQuat::Identity;
			Bone.Rotation = (ParentRotation.Inverse() * Space[Bone.MeshBoneIndex].GetRotation()).GetNormalized();
		}
		if (!bAll)
		{
			UE_LOG(LogSandbox, Warning, TEXT("Body controller: the get-up's start is not blended (getup.start_blend_s): the body's own pose could not be read; the clip's first pose is taken whole"));
		}
		else
		{
			Body.ClipHold.From = MoveTemp(FromBones);
			Body.ClipHold.FromPelvis = First;
			Body.ClipHold.CrossShare = 0.0;
			Body.ClipHold.CrossS = Body.Tuning.GetUp.StartBlendS;
			Body.ClipHold.FromPart.Reset();
			// L6, step 2 (getup.start_order; decision 101): the body gathers itself part by part, the trunk and the head, then
			// the knees (start_knees_first), the arms, then the thighs, each by its own share of a longer cross: by one share the whole pose went at once, the
			// arms to a right angle and the legs apart "with a jerk, as if an animation is switched on".
			// Not after a roll: the clip's clock runs from its first tick then (the muscles are up already), and a leg that kept
			// its lying angles for a quarter of a second would lag a clip that plays.
			// (L6, step 3, getup.start_order_roll: after a roll too, over what is left of the gathering since the attempt began.)
			const bool bAfterRoll = !bNewAttempt && !bAfterTable;
			// Decision 202: the trunk rises from the tabletop over table_push_s, by the parts of StartPartOver's push.
			const bool bPush = Run.bTablePush;
			if (bPush || (Body.Tuning.GetUp.StartOrder > 0.5 && (!bAfterRoll || Body.Tuning.GetUp.StartOrderRoll > 0.5)))
			{
				Body.ClipHold.CrossS = bPush ? FMath::Max(Body.Tuning.GetUp.TablePushS, Body.Tuning.GetUp.StartBlendS)
					: FMath::Max(Body.Tuning.GetUp.StartOrderS - (bAfterRoll && Body.Tuning.GetUp.StartOrderRoll < 1.5 ? Body.ElapsedS - Body.States.EnteredS : 0.0), Body.Tuning.GetUp.StartBlendS);
				// What was handed over last belongs to the clip before: a layer let go before this cross hands a pose over must
				// not go on from it (ReleaseClipPose).
				Body.ClipHold.Last.Reset();
				Body.ClipHold.FromPart.Reserve(Body.ClipHold.From.Num());
				for (const FSandboxPoseBone& Bone : Body.ClipHold.From)
				{
					Body.ClipHold.FromPart.Add(Body.PartBodyClips->StartPartOf(Bone.MeshBoneIndex));
				}
			}
			Run.bStartBlend = true;
			for (const FSandboxSensedBody& Each : Body.SensedBodies())
			{
				if (const FSandboxSensedBody* Instance = &Each; Instance->IsValidBodyInstance())
				{
					FTransform Lay = Instance->GetUnrealWorldTransform();
					Lay.SetScale3D(FVector::OneVector);
					Run.StartBodies.Add(Body.Mesh->GetBoneName(Instance->InstanceBoneIndex), Lay);
				}
			}
		}
	}
	// What holds left of each body's springs in an attempt given up is not carried into the next: a hold still there takes its
	// chain down again in the first frame (UpdateCarry). (Kept, a chain whose share had not come back when the carry's share reached
	// 0 began the next attempt partly unled.)
	Body.PartBodyStateFlow->BeginAttemptHolds();
	Pelvis->Target = First * Frame;
	Pelvis->Target.SetScale3D(FVector::OneVector);
	Body.PartBodySupport->SetAssistTarget(*Pelvis);
	if (!bNewAttempt)
	{
		// The attempt began with its roll: its time, its count and the state are the roll's.
		Body.GetUpView.Clip = BestPath;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: after the %s, %s"), bAfterTable ? TEXT("palms on the tabletop") : TEXT("roll"), *How);
		return true;
	}
	Body.PartBodyStateFlow->BeginAttemptView();
	Body.GetUpView.Clip = BestPath;
	Body.PartBodyStateFlow->EnterState(ESandboxBodyState::GetUp, FString::Printf(TEXT("lay still for %.2f s; %s"), Body.PartBodyStateFlow->GetUpRestS(), *How));
	return true;
}

void FSandboxGetUp::Update(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateGetUp);
	if (Body.States.Now != ESandboxBodyState::GetUp)
	{
		return;
	}
	if (!Run.bRolling && (bTurnPalm[0] || bTurnPalm[1]))
	{
		// (Decision 389: at once when the place has left the arm's reach, a body pressed down or pulled away as its clip begins.)
		if (Body.ElapsedS >= TurnPalmReleaseAtS)
		{
			ReleaseTurnPalms();
		}
		else if (!TurnPalmsInReach())
		{
			UE_LOG(LogSandbox, Display, TEXT("Body controller: the turn lets its hand go at %.3f s (its place is out of the arm's reach)"), Body.ElapsedS);
			ReleaseTurnPalms(true);
		}
	}
	if (Run.bRolling)
	{
		TickRoll(DeltaTime);
		return;
	}
	// Decision 202: the palms coming onto the tabletop before the clip (FSandboxTablePalms).
	if (Body.TablePalms->State().bPalming)
	{
		return;
	}
	USandboxBodyController::FAssist* Pelvis = Body.FindPelvisAssist();
	const FSandboxSensedBody* Sensed = Pelvis ? Body.SenseBody(Pelvis->Bone) : nullptr;
	const FSandboxClipPose* Clip = Body.FindClip(Run.Path);
	if (!Sensed || !Sensed->IsValidBodyInstance() || !Clip || Body.ClipHold.Path != Run.Path)
	{
		Body.PartBodyStateFlow->GiveUpGetUp(ESandboxGiveUp::NoClip, TEXT("its clip is gone"));
		return;
	}
	if (Body.bHeldUp)
	{
		// R10, step 5: a body lowered by its clip run back that touches nothing hangs on the world's pull near the floor at the lowering's
		// end (the clip's start laid a few centimetres up by the fit to the floor): it is let down there, as lowered. One a hand holds up
		// is held up, as any get-up.
		if (Run.bLowering && Body.Sense.Holds.Num() == 0)
		{
			Body.PartBodyStateFlow->GiveUpGetUp(Run.LowerKind, FString::Printf(TEXT("lowered back to %.2f s of its clip, where it hung on the world's pull"), Body.ClipHold.TimeS));
			return;
		}
		Body.PartBodyStateFlow->GiveUpGetUp(ESandboxGiveUp::HeldUp, TEXT("the body is held up"));
		return;
	}
	// Every get-up is led (the clip-following path went with R2's rest): one whose carry could not be made is given up, and the
	// body stays down (decision 17 fails the run that asked for it).
	if (Body.bCarryBroken)
	{
		// Counted here too: a carry that broke in a roll given up before its clip leaves the next attempt to be given up before
		// UpdateCarry sees it in this state.
		Body.CarryAim->CountLed(false);
		Body.bGetUpBroken = true;
		UE_LOG(LogSandbox, Error, TEXT("Body controller: the body cannot get up and stays down: %s"), *Body.CarryBrokenReason);
		Body.PartBodyStateFlow->GiveUpGetUp(ESandboxGiveUp::NotLed, Body.CarryBrokenReason);
		return;
	}
	const FSandboxGetUpTuning& Limits = Body.Tuning.GetUp;
	// Led, the world pulls every body toward the clip, and what it gives it would give against a blow too: a hit takes the pull in
	// proportion to its impulse (decision 20). Each hit is judged once.
	// (Every get-up that reaches this point is led: IsLed() holds below.)
	if (Limits.CarryYieldNs > 0.0 && Body.FlinchStartedS >= Body.States.EnteredS && Body.FlinchStartedS > Body.CarryYieldSeenS)
	{
		Body.CarryYieldSeenS = Body.FlinchStartedS;
		// How far the blow moves the struck body from where the carry has it, for a second (read only, in every mode).
		Body.HitWatchBone = Body.FlinchBone;
		Body.HitWatchUntilS = Body.ElapsedS + 1.0;
		// Decision 20: the hit takes authority in proportion to its impulse, all of it at carry_yield_ns, and the parts of a blow
		// add up; it comes back by getup.hit_back_s (UpdateCarry). No attempt is given up for it: the blow moves the body, and
		// the get-up's own rules decide what follows (thrown off its clip by lost_cm, standing still too long). (Before it, a hit of
		// carry_yield_ns gave the attempt up; getup.hit_by_impulse chose between the two until the audit of 28 November 2026.)
		Body.CarryAim->TakeByHit(Body.FlinchImpulseNs.Size(), TEXT("while led"), Body.FlinchBone);
	}
	// The muscles and the assist come up from nothing (MuscleScale, PushTuningToControls).
	const double Ease = Body.PartBodyStateFlow->GetUpEase();
	if (!Run.bEased)
	{
		Body.PartBodyMuscles->PushTuningToControls();
		const bool bHitOver = Body.PartBodyStateFlow->IsHitOverInState();
		// After a roll the assist's ease runs from the clip's start (CarryEase), after the muscles' (an independent reader's find:
		// pushed until the muscles were up, the assist of the clip-following path stayed where the roll had left it, at 0).
		// Without a roll the two are the same number.
		Run.bEased = Ease >= 1.0 && Body.PartBodyStateFlow->CarryEase() >= 1.0 && bHitOver;
	}

	// The pelvis's assist is aimed at where the clip has the pelvis now, and the feet's at where it has the feet:
	// a clip brings the feet under the body while the hands carry it, and feet that the floor's friction kept where
	// they were left the body leaning like a plank from feet half a metre behind it.
	FTransform Goal = Clip->PelvisAt(Body.ClipHold.TimeS) * Run.Frame;
	Goal.SetScale3D(FVector::OneVector);
	// R2, step 10 (getup.fit_floor): the reference raised or lowered so that what the recording has on its floor lies on it with this
	// body's shapes, followed over fit_ease_s.
	if (Limits.FitFloor > 0.0)
	{
		const double Wanted = Limits.FitFloor * Body.PartBodyClips->FitAtCm(Body.ClipHold.TimeS);
		Run.FitCm = Limits.FitEaseS > 0.0 ? Run.FitCm + (Wanted - Run.FitCm) * FMath::Min(DeltaTime / Limits.FitEaseS, 1.0) : Wanted;
		Goal.AddToTranslation(FVector(0.0, 0.0, Run.FitCm));
		if (Body.GetUpView.Starts.IsValidIndex(Run.StartIndex))
		{
			FSandboxGetUpStart& StartView = Body.GetUpView.Starts[Run.StartIndex];
			StartView.FitMinCm = FMath::Min(StartView.FitMinCm, Run.FitCm);
			StartView.FitMaxCm = FMath::Max(StartView.FitMaxCm, Run.FitCm);
		}
	}
	Pelvis->Target = Goal;
	Body.PartBodySupport->SetAssistTarget(*Pelvis);
	for (USandboxBodyController::FAssist& Assist : Body.Assists)
	{
		FTransform InClip;
		if (Assist.Slot == USandboxBodyController::EAssistSlot::Feet && Clip->BodyAt(Assist.Bone, Body.ClipHold.TimeS, InClip))
		{
			Assist.Target = InClip * Run.Frame;
			if (Limits.FitFloor > 0.0)
			{
				Assist.Target.AddToTranslation(FVector(0.0, 0.0, Run.FitCm));
			}
			Assist.Target.SetScale3D(FVector::OneVector);
			Body.PartBodySupport->SetAssistTarget(Assist);
		}
	}

	const FTransform Now = Sensed->GetUnrealWorldTransform();
	const double LagCm = FVector::Dist(Now.GetLocation(), Goal.GetLocation());
	if (LagCm > (Run.bOverSurface ? Limits.OverLostCm : Limits.LostCm))
	{
		Body.PartBodyStateFlow->GiveUpGetUp(ESandboxGiveUp::Lost, FString::Printf(TEXT("the pelvis is %.0f cm from where the clip has it"), LagCm));
		return;
	}
	// R10, step 5 (behaviour.stay_down): turned back, the clip runs back to where the attempt began at lower_rate of its pace, led as it
	// rose (the body is lowered, not dropped), and the attempt is then given up. A hit acts on it as on any get-up above (decision 20, and
	// the lost pelvis); a press or a hold takes the world's pull away in proportion (UpdateCarry) but does not slow the clip's way back,
	// and a hold that drags gives it up (UpdateDrag). Bounded by getup.wait_s as a waiting clip is.
	if (Run.bLowering)
	{
		if (Limits.WaitS > 0.0 && Body.ElapsedS - Run.LowerDecidedS > Limits.WaitS)
		{
			Body.PartBodyStateFlow->GiveUpGetUp(Run.LowerKind, FString::Printf(TEXT("lowered for %.1f s without reaching where it began"), Body.ElapsedS - Run.LowerDecidedS));
			return;
		}
		// From the pace it had to its pace back, over lower_turn_s (the reference slows, stops and turns, never reversed in one frame).
		const double TurnShare = Body.Tuning.Behaviour.LowerTurnS > 0.0 ?
			FMath::SmoothStep(0.0, 1.0, FMath::Clamp((Body.ElapsedS - Run.LowerDecidedS) / Body.Tuning.Behaviour.LowerTurnS, 0.0, 1.0)) : 1.0;
		// The pace back is bounded so that the clip's pelvis comes down no faster than lower_max_mps (where the recording rose fast).
		double BackRate = Limits.Rate * Body.Tuning.Behaviour.LowerRate;
		if (Body.Tuning.Behaviour.LowerMaxMps > 0.0 && Body.ClipHold.TimeS > 0.05)
		{
			const double ClipRiseCmPerS = (Clip->PelvisAt(Body.ClipHold.TimeS).GetLocation().Z - Clip->PelvisAt(Body.ClipHold.TimeS - 0.05).GetLocation().Z) / 0.05;
			if (ClipRiseCmPerS > 1.0)
			{
				BackRate = FMath::Min(BackRate, Body.Tuning.Behaviour.LowerMaxMps * 100.0 / ClipRiseCmPerS);
			}
		}
		Body.ClipHold.Rate = FMath::Lerp(Run.LowerFromRate, -BackRate, TurnShare);
		// Down to the clip's start: from there the muscles take it down. (Ended once the chest was 25 or 35 cm over the floor instead,
		// the head of a body let go kneeling came down at 1.4 to 1.8 m/s; by the pelvis's height, at 2.0 to 2.9: decision 59; the value
		// behaviour.lower_end_cm went in the audit of 28 November 2026.) The chest's height is read for the log only.
		const FSandboxSensedBody* ChestNow = Body.SenseBody(Body.Tuning.Rig.Chest);
		const double ChestUpCm = ChestNow && ChestNow->IsValidBodyInstance() ? ChestNow->GetCOMPosition().Z - Body.GetUpFloorZ() : TNumericLimits<double>::Max();
		if (Body.ClipHold.TimeS <= Run.LowerToS + KINDA_SMALL_NUMBER)
		{
			Body.PartBodyStateFlow->GiveUpGetUp(Run.LowerKind, Run.LowerKind == ESandboxGiveUp::Offered ?
				FString::Printf(TEXT("lowered back to %.2f s of its clip, the chest %.0f cm up, for the hand offered"), Body.ClipHold.TimeS, ChestUpCm) :
				FString::Printf(TEXT("lowered back to %.2f s of its clip, the chest %.0f cm up, afraid (%.2f) with the player %.0f cm away"),
					Body.ClipHold.TimeS, ChestUpCm, Body.Fear->Level(), Body.Sense.ViewerCm));
		}
		return;
	}
	// How far each foot is from where the clip has it (for the log and the reasons; a led body is brought to the clip, feet and all,
	// and the clip is not laid over where the body happens to be).
	double FootLagCm[2] = { 0.0, 0.0 };
	for (const USandboxBodyController::FAssist& Assist : Body.Assists)
	{
		const FSandboxSensedBody* Foot = Assist.Slot == USandboxBodyController::EAssistSlot::Feet && Assist.Side >= 0 ? Body.SenseBody(Assist.Bone) : nullptr;
		if (Foot && Foot->IsValidBodyInstance())
		{
			FootLagCm[Assist.Side] = (Foot->GetUnrealWorldTransform().GetLocation() - Assist.Target.GetLocation()).Size();
		}
	}
	// What presses on the body is the force felt in every frame of the last moments from other simulated bodies, as for a held push
	// (FeelFrame). Pressed down harder than it will push against (getup.hold_force_n), the body does not go on: its clip waits,
	// below, and the attempt is given up when it has waited too long.
	const double PressedN = Body.SustainedN.Size();
	// Decision 14: led, the clip's pace goes down in proportion to the press and the holds together, to a stop at hold_force_n; down at
	// once, back by the release's clock, so that a hand that pulls is felt in the frame it pulls in.
	const double PaceForceN = Body.CarryAim->HoldPaceForceN();
	{
		const double Span = Limits.HoldForceN - Limits.HoldSlowFromN;
		const double Wanted = Limits.HoldForceN > 0.0 && Span > 0.0 ? 1.0 - FMath::Clamp((PaceForceN - Limits.HoldSlowFromN) / Span, 0.0, 1.0) : 1.0;
		Body.HoldPace = Wanted < Body.HoldPace || Limits.CarryReleaseS <= 0.0 ? Wanted : FMath::Min(Wanted, Body.HoldPace + DeltaTime / Limits.CarryReleaseS);
		Body.GetUpView.PaceMin = FMath::Min(Body.GetUpView.PaceMin, Body.HoldPace);
	}
	// A press of hold_force_n holds the body down whatever share of it slows the clip (getup.hold_press_pace), as before.
	const bool bHeldDown = Limits.HoldForceN > 0.0 && (Body.HoldPace <= 0.0 || Body.SustainedContactN.Size() >= Limits.HoldForceN);
	Body.GetUpView.PressedMaxN = FMath::Max(Body.GetUpView.PressedMaxN, PressedN);
	// How long and how hard a hand held the body while it got up (read only).
	Body.PartBodyStateFlow->MeasureGetUpHolds(DeltaTime);
	Body.PartBodyStateFlow->MeasureGetUpShape(Now, Ease, DeltaTime);
	// A line of the log four times a second: where the body is against the clip.
	if (FMath::FloorToInt32(Body.ElapsedS * 4.0) != FMath::FloorToInt32((Body.ElapsedS - DeltaTime) * 4.0))
	{
		const FVector Off = Now.GetLocation() - Goal.GetLocation();
		const FVector Leans = (Now.GetRotation() * Goal.GetRotation().Inverse()).RotateVector(FVector::UpVector);
		UE_LOG(LogSandbox, Display, TEXT("Body controller: getting up at %.2f s: clip %.2f s, pelvis %.0f cm off (%.0f, %.0f, %.0f) at %.0f cm up, turned %.0f deg from the clip's, feet %.0f and %.0f cm off, floor on feet %.0f and %.0f N, assist %.2f"),
			Body.ElapsedS, Body.ClipHold.TimeS, LagCm, Off.X, Off.Y, Off.Z, Now.GetLocation().Z - Body.LastSupportHeightCm,
			FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Leans.Z, -1.0, 1.0))), FootLagCm[0], FootLagCm[1],
			Body.Sense.Balance.bValid ? Body.Sense.Balance.FootForceN[0] : 0.0, Body.Sense.Balance.bValid ? Body.Sense.Balance.FootForceN[1] : 0.0, Body.AssistLoad.ForceShare);
		if (Body.Carry.GetShare() > 0.0)
		{
			FVector NetN;
			const double SumN = Body.Carry.LoadN(Body.CarryAim->Settings(), Body.Carry.GetShare(), &NetN);
			UE_LOG(LogSandbox, Display, TEXT("Body controller: led at %.2f s: the world gives %.0f N in all, net (%.0f, %.0f, %.0f) of a weight of %.0f N; hardest: %s"),
				Body.ElapsedS, SumN, NetN.X, NetN.Y, NetN.Z, Body.WeightN, *Body.Carry.Describe(Body.CarryAim->Settings(), Body.Carry.GetShare(), 4));
		}
	}
	// Led, the clip runs at its own rate and stops at the time by which it stands: the body is brought along, and a body that cannot
	// be (something is in the way) is told by the pelvis's distance above. The clip stops while the muscles come up, at its end, while
	// the trunk rises from a tabletop and for a press that holds it down; holds slow it (HoldPace).
	const bool bThrough = Body.ClipHold.TimeS >= FMath::Min(Limits.EndS, Clip->GetLengthS()) - KINDA_SMALL_NUMBER;
	// (Decision 202, the push from a tabletop: and while the trunk rises from it.)
	const bool bPushing = Run.bTablePush && Body.ClipHold.CrossShare < 1.0;
	// (Decision 209: after the push from a tabletop, its own pace: at the get-up's, the knees stayed bent long after the body left the table.)
	const double OwnRate = Run.bTablePush ? Limits.TableRate : Limits.Rate;
	Body.ClipHold.Rate = Ease < 1.0 || bHeldDown || bThrough || bPushing ? 0.0 : OwnRate * Body.HoldPace;
	// getup.lag_pace (C49): the clip goes no faster than a body that lags its pelvis's tilt can follow (the tilt as the log's line
	// above reads it).
	// Only in the attempt's first getup.lag_pace_s (a body that cannot follow is not kept from the waits that give it up).
	if (Body.Tuning.GetUp.LagPace > 0.5 && Body.ClipHold.Rate > 0.0 && Body.Tuning.GetUp.LagPaceToDeg > Body.Tuning.GetUp.LagPaceFromDeg &&
		Body.ElapsedS - Run.ClipStartedS < Body.Tuning.GetUp.LagPaceS)
	{
		// Fixed: the window's end the slowing fades over (a pace that came back in a tick would jump every target's speed).
		constexpr double LagPaceFadeS = 0.5;
		const double Since = Body.ElapsedS - Run.ClipStartedS;
		const double Fade = 1.0 - FMath::SmoothStep(0.0, 1.0, (Since - (Body.Tuning.GetUp.LagPaceS - LagPaceFadeS)) / LagPaceFadeS);
		const FVector Leans = (Now.GetRotation() * Goal.GetRotation().Inverse()).RotateVector(FVector::UpVector);
		const double TiltDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Leans.Z, -1.0, 1.0)));
		const double Behind = FMath::SmoothStep(0.0, 1.0, (TiltDeg - Body.Tuning.GetUp.LagPaceFromDeg) / (Body.Tuning.GetUp.LagPaceToDeg - Body.Tuning.GetUp.LagPaceFromDeg));
		Body.ClipHold.Rate *= FMath::Lerp(1.0, Body.Tuning.GetUp.LagPaceMin, Behind * Fade);
	}
	// The owner on the rise's film (5 December 2026: "the rise onto the feet at the end faster: after a slow rise he quickly shifts
	// his feet, the contrast in speed is plain"): over the clip's last life.rise_end_s the clip runs life.rise_end_rate times
	// faster, the pelvis's rise still held by life.rise_pace_rise_mps below.
	if (Body.Tuning.Life.RiseEndRate > 1.0 && Body.Tuning.Life.RiseEndS > 0.0 && Body.ClipHold.Rate > 0.0)
	{
		// Fixed: the stretch of the clip the quicker pace comes in over, so that no target's speed jumps.
		constexpr double EndInS = 0.25;
		const double FromEndS = FMath::Min(Limits.EndS, Clip->GetLengthS()) - Body.Tuning.Life.RiseEndS;
		const double In = FMath::SmoothStep(0.0, 1.0, FMath::Clamp((Body.ClipHold.TimeS - FromEndS) / EndInS, 0.0, 1.0));
		Body.ClipHold.Rate *= FMath::Lerp(1.0, Body.Tuning.Life.RiseEndRate, In);
	}
	// Audit 10 (life.rise_pace): no faster than a man of his age comes up: by how fast the clip's pelvis rises and its feet move.
	if (Body.Tuning.Life.RisePace > 0.5 && Body.ClipHold.Rate > 0.0)
	{
		// Fixed: the stretch of the clip its speed is read over.
		constexpr double AheadS = 0.05;
		const double FromS = Body.ClipHold.TimeS;
		const double ToS = FMath::Min(FromS + AheadS, FMath::Min(Limits.EndS, Clip->GetLengthS()));
		if (ToS > FromS + KINDA_SMALL_NUMBER)
		{
			const double RiseCmPerS = FMath::Max((Clip->PelvisAt(ToS).GetLocation().Z - Clip->PelvisAt(FromS).GetLocation().Z) / (ToS - FromS), 0.0);
			double FootCmPerS = 0.0;
			for (const FName Foot : { Body.Tuning.Rig.FootLeft, Body.Tuning.Rig.FootRight })
			{
				FTransform From;
				FTransform To;
				if (Clip->BodyAt(Foot, FromS, From) && Clip->BodyAt(Foot, ToS, To))
				{
					FootCmPerS = FMath::Max(FootCmPerS, FVector::Dist(From.GetLocation(), To.GetLocation()) / (ToS - FromS));
				}
			}
			double Scale = 1.0;
			if (Body.Tuning.Life.RisePaceRiseMps > 0.0 && RiseCmPerS * Body.ClipHold.Rate > Body.Tuning.Life.RisePaceRiseMps * 100.0)
			{
				Scale = Body.Tuning.Life.RisePaceRiseMps * 100.0 / (RiseCmPerS * Body.ClipHold.Rate);
			}
			if (Body.Tuning.Life.RisePaceFootMps > 0.0 && FootCmPerS * Body.ClipHold.Rate * Scale > Body.Tuning.Life.RisePaceFootMps * 100.0)
			{
				Scale = Body.Tuning.Life.RisePaceFootMps * 100.0 / (FootCmPerS * Body.ClipHold.Rate);
			}
			Scale = FMath::Max(Scale, Body.Tuning.Life.RisePaceMin);
			if (Scale < 1.0)
			{
				Body.ClipHold.Rate *= Scale;
				Body.BehaviourView.RisePaceS += DeltaTime;
				Body.BehaviourView.RisePaceLeast = FMath::Min(Body.BehaviourView.RisePaceLeast, Scale);
			}
		}
	}
	// Audit 10 (life.rise_hit): struck, the rise stops where it is for a moment and goes on.
	if (Body.RiseHitS >= 0.0)
	{
		// The clip is not stopped in a tick (RiseHitStopInS): a pose that ran at its pace and stands still the next tick is a jump of
		// every target's speed.
		const double StopInS = Body.RiseHitStopInS;
		const double Since = Body.ElapsedS - Body.RiseHitS;
		const double PauseS = Body.Tuning.Life.RiseHitPauseS;
		const double BackS = Body.Tuning.Life.RiseHitBackS;
		const double Pace = Since < StopInS ? 1.0 - Since / StopInS : Since < StopInS + PauseS ? 0.0 :
			BackS > 0.0 ? FMath::SmoothStep(0.0, 1.0, (Since - StopInS - PauseS) / BackS) : 1.0;
		Body.RiseHitPace = Pace;
		if (Since >= StopInS + PauseS + BackS)
		{
			Body.RiseHitS = -1.0;
			Body.RiseHitPace = 1.0;
		}
		else if (Body.ClipHold.Rate > 0.0)
		{
			Body.ClipHold.Rate *= Pace;
			Body.BehaviourView.RiseHitHeldS += DeltaTime;
		}
	}
	// R10, step 8 in part: a lowering ended by get_up turns up again over lower_turn_s; a clip held still (pressed down, through its end)
	// stays still, and the way back never goes below where the attempt began (the independent reading of the fixes).
	if (Run.RaiseFromS >= 0.0)
	{
		if (Body.ClipHold.Rate <= 0.0)
		{
			Run.RaiseFromS = -1.0;
		}
		else
		{
			const double RaiseShare = Body.Tuning.Behaviour.LowerTurnS > 0.0 ? FMath::Clamp((Body.ElapsedS - Run.RaiseFromS) / Body.Tuning.Behaviour.LowerTurnS, 0.0, 1.0) : 1.0;
			Body.ClipHold.Rate = FMath::Lerp(Run.RaiseFromRate, Body.ClipHold.Rate, FMath::SmoothStep(0.0, 1.0, RaiseShare));
			if (Body.ClipHold.Rate < 0.0 && Body.ClipHold.TimeS <= Run.LowerToS + KINDA_SMALL_NUMBER)
			{
				Body.ClipHold.Rate = 0.0;
			}
			if (RaiseShare >= 1.0)
			{
				Run.RaiseFromS = -1.0;
			}
		}
	}
	if (FMath::Abs(Body.ClipHold.Rate) < 0.1 * Limits.Rate)
	{
		Body.GetUpView.PausedS += DeltaTime;
		(Ease < 1.0 ? Body.GetUpView.PausedEaseS : bThrough ? Body.GetUpView.PausedEndS : Body.GetUpView.PausedBehindS) += DeltaTime;
	}
	// A clip slowed by a hold to under a tenth of its pace (decision 14) reads as a pause and is bounded as one: held this
	// slow for stall_s, the attempt is given up as one held down. (Without it a pace just above 0 crept on for tens of seconds,
	// neither stalled nor waiting.)
	const bool bCrawling = !bThrough && Ease >= 1.0 && Body.HoldPace < 0.1;
	if (Ease >= 1.0 && (bHeldDown || bCrawling) && !bThrough)
	{
		Body.GetUpView.BehindHeldS += bHeldDown || bCrawling ? DeltaTime : 0.0;
	}
	if (Ease >= 1.0 && (bHeldDown || bThrough || bCrawling))
	{
		Run.StallS += DeltaTime;
		Run.WaitedS += DeltaTime;
		Body.GetUpView.StallS = Run.WaitedS;
		if (PressedN <= 0.0)
		{
			Run.FreeWaitS += DeltaTime;
		}
	}
	else
	{
		Run.StallS = 0.0;
	}
	if (bThrough)
	{
		const FVector Up = (Now.GetRotation() * Goal.GetRotation().Inverse()).RotateVector(FVector::UpVector);
		const double TiltDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Up.Z, -1.0, 1.0)));
		const bool bOnFeet = Body.Sense.Balance.bValid && Body.Sense.Balance.FootForceN[0] > 0.0 && Body.Sense.Balance.FootForceN[1] > 0.0;
		// (getup.stood_one_foot_s: upright at the clip's end on one foot that carries the weight, the other off the floor (caught on a
		// chair's rail, or set down short), for that long: it has stood, and the standing body's own step sets the other foot down,
		// rather than the attempt given up and the upright body let fall.)
		// (For that long without a break, upright and one foot carrying the weight: not one frame's bounce after a wait; the fifth reading.)
		const bool bOneFootNow = Body.Tuning.GetUp.StoodOneFootS > 0.0 && Body.Sense.Balance.bValid && !bHeldDown && TiltDeg <= Limits.UprightDeg &&
			FMath::Max(Body.Sense.Balance.FootForceN[0], Body.Sense.Balance.FootForceN[1]) >= Body.Tuning.GetUp.StoodOneFootShare * Body.WeightN;
		Run.OneFootS = bOneFootNow ? Run.OneFootS + DeltaTime : 0.0;
		const bool bOnOneFoot = bOneFootNow && Run.OneFootS >= Body.Tuning.GetUp.StoodOneFootS - KINDA_SMALL_NUMBER;
		// Decision 388: an upright body that has waited out getup.stall_s at its clip's end with one foot under more than half its
		// weight has stood. (The world's pull, which never comes down while the clip waits, carried 0.4 of the weight and the other
		// foot touched the floor without load: neither both feet nor one foot with stood_one_foot_share, so after 3 s the attempt was
		// given up and a body that stood upright fell, struggle_phase_hit.) Half the weight, fixed: it says "on its feet, not hanging".
		constexpr double WaitedOutShare = 0.5;
		const bool bWaitedOut = Run.StallS > Limits.StallS && Body.Sense.Balance.bValid && !bCrawling &&
			FMath::Max(Body.Sense.Balance.FootForceN[0], Body.Sense.Balance.FootForceN[1]) >= WaitedOutShare * Body.WeightN;
		if (!bHeldDown && TiltDeg <= Limits.UprightDeg && (bOnFeet || bOnOneFoot || bWaitedOut))
		{
			++Body.GetUpView.Successes;
			Body.GetUpView.DurationS = Body.ElapsedS - Body.GetUpView.StartedS;
			if (Body.GetUpView.Starts.IsValidIndex(Run.StartIndex))
			{
				Body.GetUpView.Starts[Run.StartIndex].EndedS = Body.ElapsedS;
				Body.GetUpView.Starts[Run.StartIndex].Ended = TEXT("stood");
			}
			Body.GivenUpClip.Reset();
			Body.GivenUpRollWay = INDEX_NONE;
			Body.ReleaseClipPose();
			Body.PartBodyStateFlow->EnterState(ESandboxBodyState::Standing, FString::Printf(TEXT("got up in %.2f s%s"), Body.GetUpView.DurationS,
				bOnFeet || bOnOneFoot ? TEXT("") : TEXT("; upright on one foot when the wait at the clip's end ran out")));
			return;
		}
	}
	// A clip that moves on by a frame now and then never stands still that long, and the body holds one pose for as
	// long as it does (13 s, with its back under a table's edge). All its waiting with nothing pressing on the body is
	// bounded too (getup.wait_s); a body that a hand slows is not hurried by this.
	const EStallEnd StallEnd = JudgeStall(Run.StallS, Limits.StallS, bHeldDown || bCrawling, Run.FreeWaitS, Limits.WaitS);
	if (StallEnd == EStallEnd::HeldDown)
	{
		Body.PartBodyStateFlow->GiveUpGetUp(ESandboxGiveUp::HeldDown, FString::Printf(TEXT("held down with %.0f N for %.1f s, at %.2f s of the clip"), FMath::Max(PaceForceN, Body.SustainedContactN.Size()), Run.StallS, Body.ClipHold.TimeS));
		return;
	}
	if (StallEnd == EStallEnd::Waited && Run.StallS > Limits.StallS)
	{
		Body.PartBodyStateFlow->GiveUpGetUp(ESandboxGiveUp::Waited, FString::Printf(TEXT("the clip stood at %.2f s for %.1f s waiting for the body (pelvis %.0f cm, feet %.0f and %.0f cm from it)"),
			Body.ClipHold.TimeS, Run.StallS, LagCm, FootLagCm[0], FootLagCm[1]));
		return;
	}
	if (StallEnd == EStallEnd::Waited)
	{
		Body.PartBodyStateFlow->GiveUpGetUp(ESandboxGiveUp::Waited, FString::Printf(TEXT("the clip waited %.1f s in all for the body and is at %.2f s (pelvis %.0f cm, feet %.0f and %.0f cm from it)"),
			Run.FreeWaitS, Body.ClipHold.TimeS, LagCm, FootLagCm[0], FootLagCm[1]));
	}
}

void FSandboxGetUp::TurnBack(ESandboxGiveUp Kind, double NearS, const FString& AtOnceWhy)
{
	// Back to where the attempt began, the pose it lay in. (Back to the clip's own start instead, a body that began sitting against
	// a chair, 0.97 s into its clip, was pulled toward where the clip lies, 40 cm off, lost and dropped: its head met the floor at
	// 3.1 m/s. Where it began sitting, the world's pull is let go slowly after it, behaviour.lower_release_s.)
	const double ToClipS = Body.GetUpView.Starts.IsValidIndex(Run.StartIndex) ? Body.GetUpView.Starts[Run.StartIndex].TimeS : 0.0;
	const double FromPelvisCm = Body.PelvisOverFloorCm();
	FSandboxBehaviourView::FLowering& Lowering = Body.BehaviourView.Lowerings.AddDefaulted_GetRef();
	Lowering.NearS = NearS;
	Lowering.DecidedS = Body.ElapsedS;
	Lowering.FromClipS = Body.ClipHold.TimeS;
	Lowering.For = Kind == ESandboxGiveUp::Offered ? TEXT("offer") : TEXT("afraid");
	Lowering.ToClipS = ToClipS;
	Lowering.FromPelvisCm = FromPelvisCm;
	Run.LowerKind = Kind;
	Run.LowerDecidedS = Body.ElapsedS;
	if (Body.Tuning.Behaviour.LowerRate <= 0.0 || Run.bRolling || Run.Path.IsEmpty() || Body.ClipHold.Path != Run.Path || Body.ClipHold.TimeS <= ToClipS + KINDA_SMALL_NUMBER)
	{
		// At once: in a roll (no clip to run back), or with no way to lower; the world's pull goes over behaviour.lower_release_s, as after any attempt turned back (UpdateCarry; getup.carry_release_s for a body that lies with getup.strict_release 2).
		Body.PartBodyStateFlow->GiveUpGetUp(Kind, AtOnceWhy);
		return;
	}
	Run.bLowering = true;
	Run.LowerToS = ToClipS;
	Run.LowerFromRate = Body.ClipHold.Rate;
	if (Kind == ESandboxGiveUp::Offered)
	{
		UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s the get-up is turned back for the hand offered (the pelvis %.0f cm up): the clip runs back from %.2f s to %.2f s"),
			Body.ElapsedS, FromPelvisCm, Body.ClipHold.TimeS, Run.LowerToS);
	}
	else
	{
		UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s the get-up is turned back (afraid %.2f, the player %.0f cm away): the clip runs back from %.2f s to %.2f s"),
			Body.ElapsedS, Body.Fear->Level(), Body.Sense.ViewerCm, Body.ClipHold.TimeS, Run.LowerToS);
	}
}

bool FSandboxGetUp::CanBegin(const FGate& Gate, FString& OutWhy)
{
	// Decision 18 (getup.drag): not while dragged, nor until the body has been still of it for getup.drag_free_s.
	if (Gate.bDragOn && Gate.SinceDraggedS >= 0.0 && Gate.SinceDraggedS < Gate.DragFreeS)
	{
		OutWhy = FString::Printf(TEXT("it is dragged (%.2f s ago)"), Gate.SinceDraggedS);
		return false;
	}
	// L3, C44 (behaviour.knockdown_face): not while it holds its face after a knockdown. Never with the switch at 0.
	if (Gate.bFaceHeld)
	{
		OutWhy = FString::Printf(TEXT("it holds its face (%.2f s more)"), Gate.FaceHeldForS);
		return false;
	}
	// Decision 517 (life.hurt_trunk_lying): not while a hand lies on a struck belly or chest, nor while one is about to go to it.
	if (Gate.bTrunkHeld)
	{
		OutWhy = TEXT("it holds where it was hit");
		return false;
	}
	// R10, step 6 in part (behaviour.protect): not while it covers the struck place after a hit.
	if (Gate.bProtectOn && Gate.CoverForS > 0.0)
	{
		OutWhy = FString::Printf(TEXT("it covers where it was hit (%.2f s more)"), Gate.CoverForS);
		return false;
	}
	// R10's gate (behaviour.protect_held_leg): nor while a leg struck waits to be covered (begun in the wait, the attempt was given up for
	// the cover a moment later: the second reading). Never with the switch at 0.
	if (Gate.bLegPending)
	{
		OutWhy = TEXT("a leg struck waits to be covered");
		return false;
	}
	// R10, step 8's rest (give_hand): not while it offers a hand that has not been taken (it waits for the hand; taken, it rises on it).
	if (Gate.bOffering)
	{
		OutWhy = TEXT("it offers a hand");
		return false;
	}
	// R10: nor while the protective pose's muscles are still let go (begun then, the get-up's muscles would be blended toward them for
	// protect_blend_s; the independent reading's find). 0 whenever every behaviour's switch is 0.
	if (Gate.CoverShare > 0.0)
	{
		OutWhy = FString::Printf(TEXT("its cover is being let go (%.2f)"), Gate.CoverShare);
		return false;
	}
	// R10, step 5 (behaviour.stay_down; decision 41): not while it is afraid and the player stands near, nor for getup.rest_s after that.
	if (Gate.bStayDownOn)
	{
		if (Gate.bStayDownWants)
		{
			OutWhy = FString::Printf(TEXT("it is afraid (%.2f) and the player is %.0f cm away"), Gate.Fear, Gate.ViewerCm);
			return false;
		}
		if (Gate.SinceStayDownS >= 0.0 && Gate.SinceStayDownS < Gate.RestS && !Gate.bCommanded)
		{
			OutWhy = FString::Printf(TEXT("the player went away or its fear went down %.2f s ago"), Gate.SinceStayDownS);
			return false;
		}
	}
	return true;
}
