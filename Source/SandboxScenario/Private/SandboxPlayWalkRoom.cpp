// The room's route of the made-up headset (Tools\play.ps1 -Demo -Walk -Room): the cases of the player's movement (FR-42) that the
// walk to the character does not take, on Tools\walk_room.json (the room with the table, the character standing away from it).

#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "PhysicsEngine/BodyInstance.h"
#include "SandboxBodyController.h"
#include "SandboxBodyTuning.h"
#include "SandboxCore.h"
#include "SandboxEffectorComponent.h"
#include "SandboxEffectorRig.h"
#include "SandboxLocomotion.h"
#include "SandboxPawn.h"
#include "SandboxPlaySubsystem.h"
#include "SandboxRagdollActor.h"
#include "SandboxStandInHeadset.h"

namespace
{
	// The route's frames, 90 a second. Each walk has time for its way at the stick's full speed and a press after it.
	constexpr int32 RecordAt = 60;
	constexpr int32 DeadZoneFrom = 90;
	constexpr int32 EdgeFrom = 135;
	constexpr int32 WallFrom = 180;
	constexpr int32 WallPressFrom = 330;
	constexpr int32 WallSlideFrom = 420;
	constexpr int32 WallSlideTo = 510;
	// The snaps once the slide's motion has eased to rest (tools.headset.move_ease_s), as the walk to the character turns at rest.
	constexpr int32 SnapRightFrom = 540;
	constexpr int32 SnapLeftFrom = 580;
	constexpr int32 SnapsTo = 625;
	constexpr int32 AroundFrom = 630;
	constexpr int32 TableFrom = 800;
	constexpr int32 TablePressFrom = 920;
	constexpr int32 TableSlideFrom = 980;
	constexpr int32 TableSlideTo = 1070;
	constexpr int32 CharacterFrom = 1080;
	constexpr int32 ReachFrom = 1280;
	constexpr int32 CloseAt = 1325;
	constexpr int32 BackFrom = 1340;
	constexpr int32 BackTo = 1430;
	constexpr int32 HandBackTo = 1460;
	constexpr int32 SpawnFrom = 1460;
	constexpr int32 RaiseFrom = 1550;
	constexpr int32 GiveUpAt = 1900;
	constexpr int32 MeasureAfterTake = 45;
	constexpr int32 EndAfterTake = 135;
	// Where the route's places lie in Tools\walk_room.json's room, cm: the waypoint that keeps the walk from the wall to the table clear
	// of the character, a point just past the table's near long side (pressed into), and the place before the character it walks to.
	const FVector AroundPoint(100.0, -75.0, 0.0);
	constexpr double TableGoalX = 20.0;
	constexpr double TablePastEdgeCm = 5.0;
	constexpr double BeforeCharacterCm = 55.0;
	// A walk is at its goal within this, and slows down from this far (the stick past its dead zone a little at the end).
	constexpr double ArrivedCm = 3.0;
	constexpr double SlowFromCm = 40.0;
	// The right controller's reach to the chest, in the head's heading: ahead, to the right, down; and the fists raised for a take.
	const FVector ReachTo(42.0, 6.0, -37.0);
	const FVector RaisedLeft(20.0, -20.0, 25.0);
	const FVector RaisedRight(20.0, 20.0, 25.0);
	constexpr double TraceRangeCm = 1000.0;

	double YawOf(const FVector& Direction)
	{
		return FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X));
	}

	/** The first point of the room's static geometry along a line, or false. */
	bool TraceRoom(const UWorld& World, const FVector& From, const FVector& Way, FVector& OutPoint)
	{
		FHitResult Hit;
		FCollisionObjectQueryParams Objects;
		Objects.AddObjectTypesToQuery(ECC_WorldStatic);
		if (!World.LineTraceSingleByObjectType(Hit, From, From + Way.GetSafeNormal() * TraceRangeCm, Objects, FCollisionQueryParams(SCENE_QUERY_STAT(SandboxWalkRoom), false)))
		{
			return false;
		}
		OutPoint = Hit.ImpactPoint;
		return true;
	}
}

void USandboxPlaySubsystem::TickWalkRoom(ASandboxPawn& Player)
{
	FSandboxStandInHeadset& Headset = *StandIn;
	const ASandboxEffectorRig* Rig = Player.GetRig();
	const USandboxEffectorComponent* Body = Rig ? Rig->FindEffector(SandboxEffectors::Body) : nullptr;
	const USandboxEffectorComponent* RightHand = Rig ? Rig->FindEffector(SandboxEffectors::HandRight) : nullptr;
	const FSandboxInteractionTuning& Tuning = Player.GetTuning();
	const FSandboxLocomotion& Moving = Player.GetLocomotion();
	const FVector Head = Player.GetHeadLocation();
	const FVector Facing = FSandboxLocomotion::LevelForward(Player.GetActorQuat() * Headset.HeadRotation);
	const FVector Right(-Facing.Y, Facing.X, 0.0);
	const double DeadZone = Tuning.Tools.HeadsetMoveDeadZone;
	const int32 Frame = DemoFrame;
	const auto Stop = [this](const FString& Why)
	{
		Room.Error = Why;
		LastRecordingError = Why;
		FinishDemo();
	};
	// The stick that walks the head toward a point of the floor, in the head's own forward and right: full tilt until SlowFromCm from it,
	// then less, never inside the dead zone until it is there.
	const auto Toward = [&](const FVector& Goal) -> FVector2D
	{
		const FVector Way(Goal.X - Head.X, Goal.Y - Head.Y, 0.0);
		const double Far = Way.Size();
		if (Far < ArrivedCm)
		{
			return FVector2D::ZeroVector;
		}
		const FVector Along = Way / Far;
		const double Tilt = FMath::Lerp(FMath::Min(DeadZone + 0.1, 1.0), 1.0, FMath::Min(Far / SlowFromCm, 1.0));
		return FVector2D(FVector::DotProduct(Along, Right), FVector::DotProduct(Along, Facing)) * Tilt;
	};
	// A controller put in the head's heading, in tracking space, at a point relative to the head; its velocity the difference of poses.
	const FQuat Heading(FVector::UpVector, FMath::Atan2(Headset.HeadRotation.GetForwardVector().Y, Headset.HeadRotation.GetForwardVector().X));
	const auto Place = [&](FSandboxControllerState& Hand, const FVector& Offset, float Squeeze)
	{
		Hand.bTracked = true;
		Hand.bEstimated = false;
		Hand.Location = Headset.HeadLocation + Heading.RotateVector(Offset);
		Hand.Rotation = Heading;
		Hand.bHasLinearVelocity = false;
		Hand.bHasAngularVelocity = false;
		Hand.Squeeze = Squeeze;
	};
	const FBodyInstance* Pelvis = Character ? Character->GetBodyMesh()->GetBodyInstance() : nullptr;
	const FVector PelvisAt = Pelvis ? Pelvis->GetUnrealWorldTransform().GetLocation() : FVector::ZeroVector;
	const FBodyInstance* Chest = Character ? Character->GetBodyMesh()->GetBodyInstance(TEXT("spine_04")) : nullptr;
	const FVector ChestAt = Chest ? Chest->GetUnrealWorldTransform().GetLocation() : FVector::ZeroVector;

	if (Frame > 10 && (!Body || !RightHand))
	{
		// A take whose hands could not be made anew (ASandboxPawn::RemakeHandsForTake) leaves none to read.
		Stop(TEXT("the pawn lost its hands or its body at a new take"));
		return;
	}
	if (Frame == 10)
	{
		if (!Player.IsInHeadset() || !Rig || !Body || !RightHand || !Pelvis || !Chest)
		{
			Stop(TEXT("the pawn did not take the stand-in for a headset, or made no hands and no body in it, or there is no character"));
			return;
		}
		// The wall to the player's right as the session put it, and the table's long side nearest to the character, by traces of the room.
		FVector WallPoint, TablePoint;
		const FVector TableProbe(TableGoalX, Spec.SpawnLocationCm.Y, 73.0);
		if (!TraceRoom(*GetWorld(), Head - FVector(0.0, 0.0, 50.0), Right, WallPoint) || !TraceRoom(*GetWorld(), TableProbe, FVector(0.0, 1.0, 0.0), TablePoint))
		{
			Stop(TEXT("the room's route needs Tools\\walk_room.json's room (a wall to the right of where the player is put, the table beyond the character)"));
			return;
		}
		Room.bChecked = true;
		Room.WallX = WallPoint.X;
		Room.WallNormal = Right;
		Room.TableEdgeY = TablePoint.Y;
		Room.SpawnPelvis = PelvisAt;
		UE_LOG(LogSandbox, Display, TEXT("Walk in the room: the wall's face at x = %.1f cm, the table's near side at y = %.1f cm"), Room.WallX, Room.TableEdgeY);
	}
	else if (Frame == RecordAt && !Player.StartRecording())
	{
		Stop(TEXT("the pawn could not start a recording (see the log)"));
		return;
	}

	FVector2D Move = FVector2D::ZeroVector;
	FVector2D Turn = FVector2D::ZeroVector;
	const double Walked = Moving.GetStats().WalkedCm;
	// The stick just inside its dead zone moves nothing; just past it, the player creeps.
	if (Frame == DeadZoneFrom || Frame == EdgeFrom)
	{
		if (Frame == EdgeFrom)
		{
			Room.DeadZoneWalkedCm = Walked - Room.WalkedMark;
		}
		Room.WalkedMark = Walked;
	}
	if (Frame >= DeadZoneFrom && Frame < EdgeFrom)
	{
		Move = FVector2D(FMath::Max(DeadZone - 0.01, 0.0), 0.0);
	}
	else if (Frame >= EdgeFrom && Frame < WallFrom)
	{
		Move = FVector2D(FMath::Min(DeadZone + 0.05, 1.0), 0.0);
	}
	if (Frame == WallFrom)
	{
		Room.EdgeWalkedCm = Walked - Room.WalkedMark;
		Room.EdgeMaxSpeedCmS = Moving.GetStats().MaxSpeedCmS;
	}
	// Into the wall to the right at full speed, and pressing on.
	if (Frame >= WallFrom && Frame < WallSlideFrom)
	{
		Move = FVector2D(1.0, 0.0);
	}
	if (Frame >= WallPressFrom && Frame < WallSlideFrom)
	{
		Room.WallHeldFrames += Moving.GetHeldBack() > 0.0 ? 1 : 0;
		Room.WallMostHeld = FMath::Max(Room.WallMostHeld, Moving.GetHeldBack());
		Room.WallLeastGapCm = FMath::Min(Room.WallLeastGapCm, Room.WallX - (Body->GetHandTransform().GetLocation().X + Tuning.Body.RadiusCm));
		Room.WallMaxFade = FMath::Max(Room.WallMaxFade, Player.GetHeadFade());
	}
	// Into it and back along it, away from the character: what holds the body back takes the part into the wall.
	if (Frame == WallSlideFrom)
	{
		Room.SlideStart = Head;
	}
	if (Frame >= WallSlideFrom && Frame < WallSlideTo)
	{
		Move = FVector2D(1.0, -1.0) / FMath::Sqrt(2.0);
		Room.WallMaxFade = FMath::Max(Room.WallMaxFade, Player.GetHeadFade());
	}
	if (Frame == WallSlideTo)
	{
		Room.WallSlideCm = -FVector::DotProduct(Head - Room.SlideStart, Facing);
	}
	// Two snap turns at the wall, to the right and back: the head stays where it is, and the hands are not flung against the wall.
	if ((Frame >= SnapRightFrom && Frame < SnapRightFrom + 10) || (Frame >= SnapLeftFrom && Frame < SnapLeftFrom + 10))
	{
		Turn = FVector2D(Frame < SnapLeftFrom ? 1.0 : -1.0, 0.0);
	}
	if (Frame == SnapRightFrom - 1 || Frame == SnapLeftFrom - 1)
	{
		Room.HeadBeforeSnap = Head;
		Room.YawBeforeSnapDeg = YawOf(Facing);
	}
	else if (Frame == SnapRightFrom + 10 || Frame == SnapLeftFrom + 10)
	{
		Room.SnapHeadOffCm = FMath::Max(Room.SnapHeadOffCm, FVector::Dist(Head, Room.HeadBeforeSnap));
		Room.SnapTurnsDeg[Frame < SnapLeftFrom ? 0 : 1] = FRotator::NormalizeAxis(YawOf(Facing) - Room.YawBeforeSnapDeg);
	}
	if (Frame >= SnapRightFrom && Frame < SnapsTo)
	{
		for (const FName Hand : { SandboxEffectors::HandLeft, SandboxEffectors::HandRight })
		{
			if (const USandboxEffectorComponent* Effector = Rig->FindEffector(Hand))
			{
				// A hand pressed on the wall (its controller beyond it) comes off it at the spring's cap over its damping when a turn
				// carries its target away: that is away from the wall. What would strike is the speed into the wall.
				const FVector Velocity = Effector->GetHandVelocity();
				Room.HandsMaxSpeedAfterSnapMps = FMath::Max(Room.HandsMaxSpeedAfterSnapMps, Velocity.Size() * 0.01);
				Room.HandsMaxIntoWallMps = FMath::Max(Room.HandsMaxIntoWallMps, FVector::DotProduct(Velocity, Room.WallNormal) * 0.01);
			}
		}
	}
	// Around the character to the table's near long side, into it, and along it.
	const FVector TableGoal(TableGoalX, Room.TableEdgeY - TablePastEdgeCm, 0.0);
	if (Frame >= AroundFrom && Frame < TableFrom)
	{
		Move = Toward(AroundPoint);
	}
	else if (Frame >= TableFrom && Frame < TableSlideFrom)
	{
		Move = Toward(TableGoal);
	}
	if (Frame >= TablePressFrom && Frame < TableSlideFrom)
	{
		Room.TableHeldFrames += Moving.GetHeldBack() > 0.0 ? 1 : 0;
	}
	if (Frame >= TableFrom && Frame < TableSlideTo)
	{
		Room.TableMaxFade = FMath::Max(Room.TableMaxFade, Player.GetHeadFade());
	}
	if (Frame == TableSlideFrom)
	{
		Room.SlideStart = Head;
	}
	if (Frame >= TableSlideFrom && Frame < TableSlideTo)
	{
		// Along the side away from the character (-x) and into it (+y): the stick in the head's frame.
		const FVector Wanted = FVector(-1.0, 1.0, 0.0).GetSafeNormal();
		Move = FVector2D(FVector::DotProduct(Wanted, Right), FVector::DotProduct(Wanted, Facing));
	}
	if (Frame == TableSlideTo)
	{
		Room.TableSlideCm = Room.SlideStart.X - Head.X;
	}
	// To the character's front, the open right hand reaching into its chest, the grip closing on it, the stick walking back.
	const FVector Before(Spec.SpawnLocationCm.X, Spec.SpawnLocationCm.Y - (Spec.SpawnLocationCm.Y > WalkStandPoint.Y ? BeforeCharacterCm : -BeforeCharacterCm), 0.0);
	if (Frame >= CharacterFrom && Frame < ReachFrom)
	{
		Move = Toward(Before);
	}
	if (Frame >= ReachFrom && Frame < CloseAt)
	{
		const double Share = static_cast<double>(Frame - ReachFrom + 1) / (CloseAt - ReachFrom);
		const FVector ByTheHip(-15.0, 30.0, -75.0);
		Place(Headset.Right, FMath::Lerp(ByTheHip, ReachTo, Share), 0.0f);
	}
	else if (Frame == CloseAt)
	{
		Place(Headset.Right, ReachTo, 1.0f);
		Room.SlipsBefore = RightHand->GetStats().GrabSlips;
		Room.OverloadsBefore = RightHand->GetStats().GrabOverloads;
	}
	if (Frame == BackFrom)
	{
		Room.bTookHold = RightHand->IsGrabbing();
		Room.ChestAtBack = ChestAt;
	}
	if (Frame >= BackFrom && Frame < BackTo)
	{
		// Back, away from the character (the head's backward).
		Move = FVector2D(0.0, -1.0);
		++Room.WalkingFrames;
		if (RightHand->IsGrabbing())
		{
			++Room.HeldWalkingFrames;
			Room.HandMaxGapHeldCm = FMath::Max(Room.HandMaxGapHeldCm, RightHand->GetGapCm());
		}
	}
	if (Frame == BackTo)
	{
		Room.ChestDrawnCm = -FVector::DotProduct(ChestAt - Room.ChestAtBack, Facing);
		Room.GripSlips = RightHand->GetStats().GrabSlips - Room.SlipsBefore;
		Room.GripOverloads = RightHand->GetStats().GrabOverloads - Room.OverloadsBefore;
		// Let go, and the open hand back by the hip, where it closes again away from every body.
		Place(Headset.Right, ReachTo, 0.0f);
	}
	if (Frame > BackTo && Frame < HandBackTo)
	{
		const double Share = static_cast<double>(Frame - BackTo) / (HandBackTo - BackTo);
		Place(Headset.Right, FMath::Lerp(ReachTo, FVector(-15.0, 30.0, -75.0), Share), 0.0f);
	}
	else if (Frame == HandBackTo)
	{
		Headset.HoldHandsByTheHips();
	}
	// To where the character stood, and both fists raised while the stick still walks there: a new take while walking.
	if (Room.TakeFrame < 0 && Frame >= SpawnFrom)
	{
		if (Room.TakesBefore < 0)
		{
			Room.TakesBefore = Player.GetTakes();
		}
		Move = Toward(Room.SpawnPelvis);
		if (Frame >= RaiseFrom)
		{
			Place(Headset.Left, RaisedLeft, 1.0f);
			Place(Headset.Right, RaisedRight, 1.0f);
		}
		if (Player.GetTakes() > Room.TakesBefore)
		{
			Room.TakeFrame = Frame;
			Headset.HoldHandsByTheHips();
			Move = FVector2D::ZeroVector;
		}
		else if (Frame >= GiveUpAt)
		{
			Stop(TEXT("no new take began with both fists raised above the head for longer than tools.headset.new_take_hold_s"));
			return;
		}
	}
	if (Room.TakeFrame >= 0)
	{
		const int32 Since = Frame - Room.TakeFrame;
		// From the take's first frame on: in the frame it is seen the new character is in the world and the player's body is made anew
		// only in the next (ASandboxPawn::RemakeHandsForTake, before that frame's physics).
		if (Since >= 1)
		{
			Room.LeastBodyFromPelvisCm = FMath::Min(Room.LeastBodyFromPelvisCm, FVector::Dist2D(Body->GetHandTransform().GetLocation(), PelvisAt));
		}
		if (Since == MeasureAfterTake)
		{
			Room.BodyFromPelvisCm = FVector::Dist2D(Body->GetHandTransform().GetLocation(), PelvisAt);
			Room.HeadFromStandCm = FVector::Dist2D(Head, WalkStandPoint);
		}
		if (Since >= EndAfterTake)
		{
			Room.PelvisOffSpawnCm = FVector::Dist2D(PelvisAt, Room.SpawnPelvis);
			const USandboxBodyController* Controller = Character ? Character->GetController() : nullptr;
			Room.StateAfterTake = Controller ? FSandboxBodyTuning::StateName(Controller->GetState()) : FString();
			Player.StopRecording();
			FinishDemo();
			return;
		}
	}
	Headset.Right.Stick = Move;
	Headset.Left.Stick = Turn;
	++DemoFrame;
}

TSharedRef<FJsonObject> USandboxPlaySubsystem::DescribeWalkRoom(bool& bOutPass) const
{
	const TSharedRef<FJsonObject> Out = MakeShared<FJsonObject>();
	TArray<TSharedPtr<FJsonValue>> Checks;
	bOutPass = Room.bChecked && Room.Error.IsEmpty();
	const auto Check = [&](const TCHAR* Name, bool bPass, const FString& Detail)
	{
		const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetStringField(TEXT("name"), Name);
		Entry->SetBoolField(TEXT("pass"), bPass);
		Entry->SetStringField(TEXT("detail"), Detail);
		Checks.Add(MakeShared<FJsonValueObject>(Entry));
		bOutPass = bOutPass && bPass;
	};
	const ASandboxPawn* Player = Pawn.Get();
	if (!Player)
	{
		bOutPass = false;
		return Out;
	}
	const FSandboxInteractionTuning& Tuning = Player->GetTuning();
	const FSandboxLocomotionStats& Moved = Player->GetLocomotion().GetStats();
	const double DeadZone = Tuning.Tools.HeadsetMoveDeadZone;
	const double EdgeShare = (FMath::Min(DeadZone + 0.05, 1.0) - DeadZone) / FMath::Max(1.0 - DeadZone, 1.0e-6);
	const double EdgeTopCmS = EdgeShare * Tuning.Tools.HeadsetMoveSpeedMps * 100.0;
	Check(TEXT("dead_zone_holds"), Room.DeadZoneWalkedCm >= 0.0 && Room.DeadZoneWalkedCm < 0.01,
		FString::Printf(TEXT("the stick at %.2f (its dead zone %.2f) for 0.5 s moved the player %.3f cm"), FMath::Max(DeadZone - 0.01, 0.0), DeadZone, Room.DeadZoneWalkedCm));
	Check(TEXT("edge_of_dead_zone_creeps"), Room.EdgeWalkedCm > 0.5 && Room.EdgeMaxSpeedCmS <= EdgeTopCmS * 1.001 + 0.01,
		FString::Printf(TEXT("at %.2f for 0.5 s: %.1f cm, %.3f m/s at most (%.3f is its share of the full speed)"), FMath::Min(DeadZone + 0.05, 1.0), Room.EdgeWalkedCm,
			Room.EdgeMaxSpeedCmS * 0.01, EdgeTopCmS * 0.01));
	Check(TEXT("wall_stops_the_body"), Room.WallHeldFrames > 30 && Room.WallMostHeld >= 0.99 && Room.WallLeastGapCm > -1.0,
		FString::Printf(TEXT("held back in %d of %d frames of the press, by %.0f%% at most; the body %.2f cm from the wall's face at the least (its radius counted)"),
			Room.WallHeldFrames, WallSlideFrom - WallPressFrom, Room.WallMostHeld * 100.0, Room.WallLeastGapCm));
	Check(TEXT("view_clear_at_the_wall"), Room.WallMaxFade < 0.5, FString::Printf(TEXT("darkened by %.0f%% at most pressing into the wall and along it"), Room.WallMaxFade * 100.0));
	Check(TEXT("slides_along_the_wall"), Room.WallSlideCm >= 30.0, FString::Printf(TEXT("%.1f cm along the wall in 1 s of into it and along"), Room.WallSlideCm));
	Check(TEXT("snap_turns_at_the_wall"), Room.SnapHeadOffCm <= 0.1 && FMath::Abs(Room.SnapTurnsDeg[0] - Tuning.Tools.HeadsetSnapTurnDeg) <= 0.1 &&
		FMath::Abs(Room.SnapTurnsDeg[1] + Tuning.Tools.HeadsetSnapTurnDeg) <= 0.1 && Room.HandsMaxIntoWallMps <= Tuning.Hand.StrikeSpeedMps,
		FString::Printf(TEXT("turned %.2f and %.2f degrees, the head %.3f cm from where it was at most; the hands %.2f m/s into the wall at most after the turns (a blow begins at %.1f), %.2f m/s in all (coming off the wall)"),
			Room.SnapTurnsDeg[0], Room.SnapTurnsDeg[1], Room.SnapHeadOffCm, Room.HandsMaxIntoWallMps, Tuning.Hand.StrikeSpeedMps, Room.HandsMaxSpeedAfterSnapMps));
	Check(TEXT("table_stops_the_body"), Room.TableHeldFrames > 20, FString::Printf(TEXT("held back in %d of %d frames pressing into the table's side"), Room.TableHeldFrames, TableSlideFrom - TablePressFrom));
	Check(TEXT("slides_along_the_table"), Room.TableSlideCm >= 30.0 && Room.TableMaxFade < 0.5,
		FString::Printf(TEXT("%.1f cm along the table in 1 s of into it and along; the view darkened by %.0f%% at most"), Room.TableSlideCm, Room.TableMaxFade * 100.0));
	Check(TEXT("walks_back_holding_the_chest"), Room.bTookHold && Room.WalkingFrames > 0 && (Room.HeldWalkingFrames == Room.WalkingFrames || Room.GripSlips + Room.GripOverloads > 0) &&
		Room.ChestDrawnCm >= 10.0,
		FString::Printf(TEXT("took hold %s; held in %d of %d frames walking back (%d slip(s), %d overload(s): the grip's own rules); the chest drawn %.1f cm toward the player; the hand %.1f cm behind its target at most while it held"),
			Room.bTookHold ? TEXT("yes") : TEXT("no"), Room.HeldWalkingFrames, Room.WalkingFrames, Room.GripSlips, Room.GripOverloads, Room.ChestDrawnCm, Room.HandMaxGapHeldCm));
	Check(TEXT("take_while_walking_clear_of_the_character"), Room.TakeFrame >= 0 && Room.LeastBodyFromPelvisCm >= 30.0 && Room.PelvisOffSpawnCm >= 0.0 && Room.PelvisOffSpawnCm <= 5.0 &&
		Room.StateAfterTake == TEXT("standing"),
		FString::Printf(TEXT("the take began at frame %d; the player's body %.1f cm from the new character's pelvis at the least (%.1f after 0.5 s), the head %.1f cm from where the session put it; the character %.1f cm from where it was put and %s 1.5 s later"),
			Room.TakeFrame, Room.LeastBodyFromPelvisCm, Room.BodyFromPelvisCm, Room.HeadFromStandCm, Room.PelvisOffSpawnCm, *Room.StateAfterTake));
	Out->SetArrayField(TEXT("checks"), Checks);
	Out->SetNumberField(TEXT("walked_m"), Moved.WalkedCm * 0.01);
	Out->SetNumberField(TEXT("max_speed_mps"), Moved.MaxSpeedCmS * 0.01);
	Out->SetNumberField(TEXT("snaps_left"), Moved.SnapsLeft);
	Out->SetNumberField(TEXT("snaps_right"), Moved.SnapsRight);
	Out->SetNumberField(TEXT("max_body_gap_cm"), Moved.MaxBodyGapCm);
	Out->SetNumberField(TEXT("max_view_darkening"), Player->GetMaxHeadFade());
	Out->SetStringField(TEXT("character_state_at_end"), Room.StateAfterTake);
	if (!Room.Error.IsEmpty())
	{
		Out->SetStringField(TEXT("error"), Room.Error);
	}
	return Out;
}
