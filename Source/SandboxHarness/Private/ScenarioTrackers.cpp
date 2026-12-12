#include "ScenarioTrackers.h"

#include "Components/SkeletalMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "PhysicsEngine/BodySetup.h"
#include "SandboxBodyController.h"
#include "SandboxBodyProbe.h"
#include "SandboxEffectorComponent.h"
#include "SandboxEffectorRig.h"
#include "SandboxShapes.h"

namespace
{
	// As the runner's (ScenarioRunnerShared.h): a number, and the null a measure that was never taken writes.
	// Named apart from the runner's Number and Null: the runner's files bring theirs in by a using-directive, and a unity file
	// compiles them with this one.
	TSharedPtr<FJsonValue> TrackerNumber(double Value) { return MakeShared<FJsonValueNumber>(Value); }
	TSharedPtr<FJsonValue> TrackerNull() { return MakeShared<FJsonValueNull>(); }
}

void FGetUpStartTracker::OnFrame(const FScenarioFrame& Frame)
{
	const USkeletalMeshComponent* Mesh = Frame.Mesh;
	const int32 FrameIndex = Frame.FrameIndex;
	const double FixedDt = Frame.FixedDt;
	// C49: the first second of each get-up, the fastest hand and foot in it and a hand's travel in its first 0.3 s (read only).
	{
		static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
		static const FName Feet[2] = { FName(TEXT("foot_l")), FName(TEXT("foot_r")) };
		const USandboxBodyController* Rising = Frame.Controller;
		const bool bGettingUp = Rising && Rising->GetState() == ESandboxBodyState::GetUp;
		if (bGettingUp && !bWasGettingUp)
		{
			FGetUpStart& Start = GetUpStarts.AddDefaulted_GetRef();
			Start.TimeS = (FrameIndex + 1) * FixedDt;
			Start.Frame = FrameIndex;
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const FBodyInstance* Hand = Mesh->GetBodyInstance(Hands[Side]);
				Start.HandFromCm[Side] = Hand && Hand->IsValidBodyInstance() ? Hand->GetCOMPosition() : FVector::ZeroVector;
			}
		}
		// Decision 459: a clip begun after a roll is a start of its own (the roll's first second was the roll).
		if (Rising)
		{
			int32 Ended = 0;
			for (const FSandboxGetUpRoll& Roll : Rising->GetGetUpView().Rolls)
			{
				Ended += Roll.bDone && Roll.DurationS >= 0.0 ? 1 : 0;
			}
			if (Ended > GetUpRollsEnded && bGettingUp && bWasGettingUp)
			{
				FGetUpStart& Start = GetUpStarts.AddDefaulted_GetRef();
				Start.TimeS = (FrameIndex + 1) * FixedDt;
				Start.Frame = FrameIndex;
				Start.bAfterRoll = true;
				for (int32 Side = 0; Side < 2; ++Side)
				{
					const FBodyInstance* Hand = Mesh->GetBodyInstance(Hands[Side]);
					Start.HandFromCm[Side] = Hand && Hand->IsValidBodyInstance() ? Hand->GetCOMPosition() : FVector::ZeroVector;
				}
			}
			GetUpRollsEnded = Ended;
		}
		bWasGettingUp = bGettingUp;
		if (GetUpStarts.Num() > 0 && bGettingUp)
		{
			FGetUpStart& Start = GetUpStarts.Last();
			// (Counted in frames, as C47's window is: at another frame rate a time compared as a number can lose its last frame.)
			const int32 Since = FrameIndex - Start.Frame;
			const bool bInSecond = Since <= FMath::RoundToInt32(1.0 / FixedDt);
			const bool bInStart = Since <= FMath::RoundToInt32(0.3 / FixedDt);
			const bool bInGather = Since <= FMath::RoundToInt32(0.6 / FixedDt);
			const bool bInLong = Since <= FMath::RoundToInt32(1.2 / FixedDt);
			const bool bInThree = Since <= FMath::RoundToInt32(3.0 / FixedDt);
			for (int32 Side = 0; Side < 2 && bInThree; ++Side)
			{
				const FBodyInstance* Hand = Mesh->GetBodyInstance(Hands[Side]);
				const FBodyInstance* Foot = Mesh->GetBodyInstance(Feet[Side]);
				if (Hand && Hand->IsValidBodyInstance())
				{
					const double Mps = Hand->GetUnrealWorldVelocity().Size() * 0.01;
					if (Mps > Start.HandMps30)
					{
						Start.HandMps30 = Mps;
						Start.HandMps30AtS = Since * FixedDt;
						Start.HandMps30Hand = Hands[Side];
					}
				}
				if (Foot && Foot->IsValidBodyInstance())
				{
					Start.FootMps30 = FMath::Max(Start.FootMps30, Foot->GetUnrealWorldVelocity().Size() * 0.01);
				}
			}
			Start.Frames = bInSecond ? Since : Start.Frames;
			Start.Frames12 = bInLong ? Since : Start.Frames12;
			for (int32 Side = 0; Side < 2 && bInLong; ++Side)
			{
				const FBodyInstance* Hand = Mesh->GetBodyInstance(Hands[Side]);
				const FBodyInstance* Foot = Mesh->GetBodyInstance(Feet[Side]);
				if (Hand && Hand->IsValidBodyInstance() && Foot && Foot->IsValidBodyInstance())
				{
					// The start itself: the speeds, and the change of each velocity from the frame before (from the second frame on),
					// over the first 0.6 s and over the first 1.2 s.
					const FVector HandNow = Hand->GetUnrealWorldVelocity();
					const FVector FootNow = Foot->GetUnrealWorldVelocity();
					const double HandAccel = Start.bVelocitySeen ? (HandNow - Start.HandVelocityCmS[Side]).Size() * 0.01 / FixedDt : 0.0;
					const double FootAccel = Start.bVelocitySeen ? (FootNow - Start.FootVelocityCmS[Side]).Size() * 0.01 / FixedDt : 0.0;
					Start.HandMps12 = FMath::Max(Start.HandMps12, HandNow.Size() * 0.01);
					Start.FootMps12 = FMath::Max(Start.FootMps12, FootNow.Size() * 0.01);
					Start.HandAccel12Mps2 = FMath::Max(Start.HandAccel12Mps2, HandAccel);
					Start.FootAccel12Mps2 = FMath::Max(Start.FootAccel12Mps2, FootAccel);
					if (bInGather)
					{
						Start.HandMps06 = FMath::Max(Start.HandMps06, HandNow.Size() * 0.01);
						Start.FootMps06 = FMath::Max(Start.FootMps06, FootNow.Size() * 0.01);
						if (HandAccel > Start.HandAccelMps2)
						{
							Start.HandAccelAtS = Since * FixedDt;
							Start.HandAccelHand = Hands[Side];
							Start.HandAccelHeightCm = Hand->GetUnrealWorldTransform().GetLocation().Z;
						}
						Start.HandAccelMps2 = FMath::Max(Start.HandAccelMps2, HandAccel);
						Start.FootAccelMps2 = FMath::Max(Start.FootAccelMps2, FootAccel);
					}
					Start.HandVelocityCmS[Side] = HandNow;
					Start.FootVelocityCmS[Side] = FootNow;
				}
			}
			Start.bVelocitySeen = Start.bVelocitySeen || bInLong;
			for (int32 Side = 0; Side < 2 && bInSecond; ++Side)
			{
				const FBodyInstance* Hand = Mesh->GetBodyInstance(Hands[Side]);
				const FBodyInstance* Foot = Mesh->GetBodyInstance(Feet[Side]);
				if (Hand && Hand->IsValidBodyInstance())
				{
					const double Mps = Hand->GetUnrealWorldVelocity().Size() * 0.01;
					if (Mps > Start.HandMps)
					{
						Start.HandMps = Mps;
						Start.Hand = Hands[Side];
					}
					if (bInStart)
					{
						Start.HandTravelCm = FMath::Max(Start.HandTravelCm, FVector::Dist(Hand->GetCOMPosition(), Start.HandFromCm[Side]));
					}
				}
				if (Foot && Foot->IsValidBodyInstance())
				{
					const double Mps = Foot->GetUnrealWorldVelocity().Size() * 0.01;
					if (Mps > Start.FootMps)
					{
						Start.FootMps = Mps;
						Start.Foot = Feet[Side];
					}
				}
			}

		}
	}
}

void FGetUpStartTracker::Write(FJsonObject& GetUpJson, double FixedDt) const
{
	TArray<TSharedPtr<FJsonValue>> StartsJson;
	for (const FGetUpStart& Start : GetUpStarts)
	{
		const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetNumberField(TEXT("t"), Start.TimeS);
		Entry->SetNumberField(TEXT("hand_mps"), Start.HandMps);
		Entry->SetStringField(TEXT("hand"), Start.Hand.ToString());
		Entry->SetNumberField(TEXT("hand_travel_03_cm"), Start.HandTravelCm);
		Entry->SetNumberField(TEXT("hand_mps_06"), Start.HandMps06);
		Entry->SetNumberField(TEXT("foot_mps_06"), Start.FootMps06);
		Entry->SetNumberField(TEXT("hand_accel_06_mps2"), Start.HandAccelMps2);
		Entry->SetNumberField(TEXT("hand_accel_06_at_s"), Start.HandAccelAtS);
		Entry->SetStringField(TEXT("hand_accel_06_hand"), Start.HandAccelHand.ToString());
		Entry->SetNumberField(TEXT("hand_accel_06_height_cm"), Start.HandAccelHeightCm);
		Entry->SetNumberField(TEXT("foot_accel_06_mps2"), Start.FootAccelMps2);
		Entry->SetNumberField(TEXT("hand_mps_12"), Start.HandMps12);
		Entry->SetNumberField(TEXT("foot_mps_12"), Start.FootMps12);
		Entry->SetNumberField(TEXT("hand_accel_12_mps2"), Start.HandAccel12Mps2);
		Entry->SetNumberField(TEXT("foot_accel_12_mps2"), Start.FootAccel12Mps2);
		Entry->SetNumberField(TEXT("lasted_12_s"), Start.Frames12 * FixedDt);
		Entry->SetNumberField(TEXT("hand_mps_30"), Start.HandMps30);
		Entry->SetNumberField(TEXT("hand_mps_30_at_s"), Start.HandMps30AtS);
		Entry->SetStringField(TEXT("hand_30"), Start.HandMps30Hand.ToString());
		Entry->SetBoolField(TEXT("after_roll"), Start.bAfterRoll);
		Entry->SetNumberField(TEXT("foot_mps_30"), Start.FootMps30);
		Entry->SetNumberField(TEXT("lasted_s"), Start.Frames * FixedDt);
		Entry->SetNumberField(TEXT("foot_mps"), Start.FootMps);
		Entry->SetStringField(TEXT("foot"), Start.Foot.ToString());
		StartsJson.Add(MakeShared<FJsonValueObject>(Entry));
	}
	// ("starts" is the matcher's list of where each attempt began, below.)
	GetUpJson.SetArrayField(TEXT("first_seconds"), StartsJson);
}

void FBlowTracker::Begin(double TimeS, FName Body, double ImpulseNs, int32 FrameIndex, const FVector& FromCm, const USandboxBodyController* Controller)
{
	FBlowTrack& Blow = Blows.AddDefaulted_GetRef();
	Blow.TimeS = TimeS;
	Blow.Body = Body;
	Blow.ImpulseNs = ImpulseNs;
	Blow.Frame = FrameIndex;
	Blow.FromCm = FromCm;
	Blow.State = Controller ? FSandboxBodyTuning::StateName(Controller->GetState()) : FString();
}

void FBlowTracker::OnFrame(const FScenarioFrame& Frame)
{
	for (FBlowTrack& Blow : Blows)
	{
		if (Blow.TravelCm < 0.0 && Frame.FrameIndex - Blow.Frame >= FMath::RoundToInt32(0.2 / Frame.FixedDt))
		{
			const FBodyInstance* Struck = Frame.Mesh->GetBodyInstance(Blow.Body);
			Blow.TravelCm = Struck && Struck->IsValidBodyInstance() ? FVector::Dist(Struck->GetCOMPosition(), Blow.FromCm) : 0.0;
		}
	}
}

void FBlowTracker::Write(FJsonObject& ControlJson) const
{
	TArray<TSharedPtr<FJsonValue>> BlowsJson;
	for (const FBlowTrack& Blow : Blows)
	{
		const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetNumberField(TEXT("t"), Blow.TimeS);
		Entry->SetStringField(TEXT("body"), Blow.Body.ToString());
		Entry->SetNumberField(TEXT("impulse_ns"), Blow.ImpulseNs);
		Entry->SetStringField(TEXT("state"), Blow.State);
		Entry->SetField(TEXT("travel_cm"), Blow.TravelCm >= 0.0 ? TrackerNumber(Blow.TravelCm) : TrackerNull());
		BlowsJson.Add(MakeShared<FJsonValueObject>(Entry));
	}
	ControlJson.SetArrayField(TEXT("blows"), BlowsJson);
}

void FPropTracker::OnProp(int32 Index, const AActor* Prop, const UPrimitiveComponent* Box, const FBodyInstance& Body, const FTransform& Transform,
	const FScenarioFrame& Frame, const ASandboxEffectorRig* EffectorRig)
{
	const FBodyInstance* PropBody = &Body;
	const TArray<FSandboxBodySample>& Bodies = *Frame.Bodies;
	const USkeletalMeshComponent* Mesh = Frame.Mesh;
	const int32 FrameIndex = Frame.FrameIndex;
	const double FixedDt = Frame.FixedDt;
	UWorld* World = Frame.World;
	FPropTrack& Track = Tracks[Index];
	Track.TravelCm = FMath::Max(Track.TravelCm, FVector::Dist(Transform.GetLocation(), Track.Start));
	Track.MaxSpeedCmS = FMath::Max(Track.MaxSpeedCmS, PropBody->GetUnrealWorldVelocity().Size());
	// The throw's measure (read only): the frame its last hand lets go, its speed and that hand's speed the frame before.
	if (EffectorRig)
	{
		int32 HeldBy = 0;
		FVector HandVelocity = FVector::ZeroVector;
		for (const USandboxEffectorComponent* Effector : EffectorRig->GetEffectors())
		{
			if (Effector && Effector->IsGrabbing() && Effector->GetGrabbedComponent() == Box)
			{
				++HeldBy;
				HandVelocity += Effector->GetHandVelocity();
			}
		}
		if (Track.HeldBy > 0 && HeldBy == 0)
		{
			Track.ReleaseSpeedCmS = PropBody->GetUnrealWorldVelocity().Size();
			Track.ReleaseHandSpeedCmS = Track.HandVelocityCmS.Size();
			Track.ReleaseSpinRadS = PropBody->GetUnrealWorldAngularVelocityInRadians().Size();
			Track.ReleaseVelocityCmS = PropBody->GetUnrealWorldVelocity();
			Track.ReleaseComCm = PropBody->GetCOMPosition();
			// A new throw: what it meets is its own.
			Track.ThrownMetS = -1.0;
			Track.ThrownMetBone = NAME_None;
			Track.ThrownMetSpeedCmS = -1.0;
			Track.ThrownImpulseNs = -1.0;
			Track.ThrownStruckChangeCmS = -1.0;
			// What it lay on or was pushed against before it was taken up is not what it came down on.
			Track.WorldFirstS = -1.0;
			Track.WorldFirstWhat.Reset();
			Track.WorldFirstSpeedCmS = -1.0;
			Track.WorldTouches = 0;
			Track.WorldLastContactS = -1.0;
			Track.BounceCm = -1.0;
			Track.FloorPathCm = 0.0;
			Track.TurnedAfterTouchRad = 0.0;
			Track.LastMovingS = -1.0;
			Track.WorldFirstComCm = FVector::ZeroVector;
			Track.WorldFirstInLevel = FVector::ZeroVector;
			Track.ReboundCmS = -1.0;
			Track.ReboundCm = -1.0;
			Track.WorldTunnelFrames = 0;
			// The state seen here is after FrameIndex + 1 steps (as series.csv counts them).
			Track.ReleaseS = (FrameIndex + 1) * FixedDt;
		}
		Track.HeldBy = HeldBy;
		Track.HandVelocityCmS = HeldBy > 0 ? HandVelocity / HeldBy : FVector::ZeroVector;
	}
	// A held thing's blow (decision 474; read only): of the frames a held thing comes within reach of a body of the character (from
	// points along the longest axis of each of its boxes against that body's shapes that collide), the one it came fastest, and what
	// that body's speed does in the next PropStruckWindowS (a touch before the blow, the stick laid on the shoulder as it is wound up,
	// is a slower meeting).
	{
		// Within reach: the box's surface within this of the body's (a probe's tolerance, not tuning); the points along each box's
		// longest axis; how long after the meeting the struck body's change of speed is read (a blow's own time, as the hand's 0.15 s).
		constexpr double PropReachCm = 0.5;
		constexpr int32 PropAxisPoints = 13;
		constexpr double PropStruckWindowS = 0.15;
		const double NowS = (FrameIndex + 1) * FixedDt;
		const UBodySetup* Setup = PropBody->GetBodySetup();
		TSet<FName> WithinNow;
		if (Track.HeldBy > 0 && Setup)
		{
			// Each body's nearest point of the thing this frame, from points along the middle line of each of its shapes: a box's
			// longest axis, its thickness the smaller half of the other two; a turned thing's capsule's axis, its thickness the radius
			// (the bat, decision 495, is capsules alone, and its blows were not read before the throws of item 4).
			TMap<FName, TPair<double, FVector>> Nearest;
			const auto Probe = [&](const FVector& FromCm, const FVector& ToCm, double Thick, int32 Points)
			{
				for (int32 Point = 0; Point < Points; ++Point)
				{
					const FVector World = Points > 1 ? FMath::Lerp(FromCm, ToCm, double(Point) / (Points - 1)) : FromCm;
					for (const FSandboxBodySample& Sample : Bodies)
					{
						const FBodyInstance* Part = Mesh->GetBodyInstance(Sample.Bone);
						FVector OnBody;
						const float Distance = Part ? SandboxShapes::DistanceToBody(*Part, World, OnBody) : -1.0f;
						TPair<double, FVector>* Best = Nearest.Find(Sample.Bone);
						if (Distance >= 0.0f && (!Best || Distance - Thick < Best->Key))
						{
							Nearest.Add(Sample.Bone, TPair<double, FVector>(Distance - Thick, World));
						}
					}
				}
			};
			for (const FKBoxElem& Elem : Setup->AggGeom.BoxElems)
			{
				const FTransform ElemWorld = Elem.GetTransform() * Transform;
				const double Half[3] = { Elem.X * 0.5, Elem.Y * 0.5, Elem.Z * 0.5 };
				const int32 Long = Half[0] >= Half[1] && Half[0] >= Half[2] ? 0 : Half[1] >= Half[2] ? 1 : 2;
				FVector From = FVector::ZeroVector;
				FVector To = FVector::ZeroVector;
				From[Long] = -Half[Long];
				To[Long] = Half[Long];
				Probe(ElemWorld.TransformPosition(From), ElemWorld.TransformPosition(To), FMath::Min(Half[(Long + 1) % 3], Half[(Long + 2) % 3]), PropAxisPoints);
			}
			// A capsule's points no further apart than this along its axis (a probe's spacing, not tuning: a bat's 84 cm are about
			// 25 points, as the stick's 13 over its length were near 7 cm apart).
			constexpr double PropCapsulePointCm = 4.0;
			for (const FKSphylElem& Elem : Setup->AggGeom.SphylElems)
			{
				const FTransform ElemWorld = Elem.GetTransform() * Transform;
				const FVector Half(0.0, 0.0, Elem.Length * 0.5);
				Probe(ElemWorld.TransformPosition(-Half), ElemWorld.TransformPosition(Half), Elem.Radius,
					FMath::Max(2, FMath::CeilToInt32(Elem.Length / PropCapsulePointCm) + 1));
			}
			for (const TPair<FName, TPair<double, FVector>>& Each : Nearest)
			{
				if (Each.Value.Key > PropReachCm)
				{
					continue;
				}
				WithinNow.Add(Each.Key);
				if (Track.Within.Contains(Each.Key))
				{
					continue;
				}
				const FName NearestBone = Each.Key;
				const FVector PointVelocity = Track.LastVelocity + FVector::CrossProduct(Track.LastAngular, Each.Value.Value - Track.LastCom);
				const FVector* BoneBefore = PropLastBoneVelocity.Find(NearestBone);
				const FVector Before = BoneBefore ? *BoneBefore : FVector::ZeroVector;
				const double Speed = (PointVelocity - Before).Size();
				if (Speed > Track.MetSpeedCmS)
				{
					Track.MetS = NowS;
					Track.MetBone = NearestBone;
					Track.StruckBefore = Before;
					Track.MetSpeedCmS = Speed;
					Track.StruckChangeCmS = 0.0;
				}
			}
		}
		Track.Within = MoveTemp(WithinNow);
		if (Track.MetS >= 0.0 && NowS - Track.MetS <= PropStruckWindowS + KINDA_SMALL_NUMBER)
		{
			if (const FSandboxBodySample* Struck = Bodies.FindByPredicate([&Track](const FSandboxBodySample& Body) { return Body.Bone == Track.MetBone; }))
			{
				Track.StruckChangeCmS = FMath::Max(Track.StruckChangeCmS, (Struck->LinearVelocity - Track.StruckBefore).Size());
			}
		}
		// What a thrown thing strikes (read only; item 4 of the owner's list of 8 December), from its own contact events of the step
		// just ended. A touch of the world is contact after this long without any: a bounce's flight is longer, a thing that rocks
		// or slides on the floor keeps touching (a probe's gap, not tuning: two frames).
		constexpr double PropTouchGapS = 2.0 / 90.0;
		const bool bThrown = Track.HeldBy == 0 && Track.ReleaseS >= 0.0;
		// The world's touches are counted of a thing no hand holds: from its last release, or from the run's start for one never
		// taken up (one dropped: item 5, the bounce and the roll). What a thing struck of the body is a throw's only.
		const bool bFree = Track.HeldBy == 0;
		const FVector ComNow = PropBody->GetCOMPosition();
		bool bWorldNow = false;
		for (const FPropTrack::FPendingHit& Hit : Track.PendingHits)
		{
			if (!Hit.bCharacter)
			{
				if (!bFree)
				{
					continue;
				}
				if (!bWorldNow && (Track.WorldLastContactS < 0.0 || NowS - Track.WorldLastContactS > PropTouchGapS + KINDA_SMALL_NUMBER))
				{
					++Track.WorldTouches;
					// A bounce is measured from where its touch was.
					Track.TouchComZ = ComNow.Z;
					Track.BounceCm = FMath::Max(Track.BounceCm, 0.0);
					if (Track.WorldFirstS < 0.0)
					{
						Track.WorldFirstS = NowS;
						Track.WorldFirstWhat = Hit.What;
						Track.WorldFirstSpeedCmS = Track.LastVelocity.Size();
						// (Decision 501, read only: where it touched and the level way it came in, for the reach of a throw and
						// a bounce off a wall.)
						Track.WorldFirstComCm = ComNow;
						Track.WorldFirstInLevel = FVector(Track.LastVelocity.X, Track.LastVelocity.Y, 0.0).GetSafeNormal();
						Track.ReboundCmS = 0.0;
						Track.ReboundCm = 0.0;
					}
				}
				bWorldNow = true;
				continue;
			}
			if (!bThrown)
			{
				// Before the throw what it rests on or is pushed against is not what a throw struck.
				continue;
			}
			if (Track.ThrownMetS < 0.0)
			{
				const FVector PointVelocity = Track.LastVelocity + FVector::CrossProduct(Track.LastAngular, Hit.PointCm - Track.LastCom);
				const FVector* BoneBefore = PropLastBoneVelocity.Find(Hit.Bone);
				Track.ThrownStruckBefore = BoneBefore ? *BoneBefore : FVector::ZeroVector;
				Track.ThrownMetS = NowS;
				Track.ThrownMetBone = Hit.Bone;
				Track.ThrownMetSpeedCmS = (PointVelocity - Track.ThrownStruckBefore).Size();
				Track.ThrownImpulseNs = 0.0;
				Track.ThrownStruckChangeCmS = 0.0;
			}
			if (NowS - Track.ThrownMetS <= PropStruckWindowS + KINDA_SMALL_NUMBER)
			{
				Track.ThrownImpulseNs += Hit.ImpulseNs;
			}
		}
		if (bWorldNow)
		{
			Track.WorldLastContactS = NowS;
		}
		Track.PendingHits.Reset();
		// After its first touch of the world (read only): how high it rose over each touch, the way its middle went over the floor,
		// how far it turned, and when it last moved. Still is under 2 cm/s and 0.2 rad/s: a probe's threshold, not tuning (a thing
		// at rest on the floor reads under a tenth of that).
		// A passage through the static world (decision 501, read only): the middle's line from the frame before to now meets a
		// static shape from outside, and its line back from now meets one from outside too: the middle is through, not sunk into a
		// surface for a frame (the review of the evening). Of a thing no hand holds, from its first letting go on.
		if (bThrown && Track.ReleaseS < NowS - KINDA_SMALL_NUMBER && FVector::DistSquared(Track.LastCom, ComNow) > 1.0)
		{
			FHitResult Passage;
			FCollisionQueryParams PassageQuery(SCENE_QUERY_STAT(SandboxPropPassage), false);
			PassageQuery.AddIgnoredActor(Prop);
			FHitResult Back;
			if (World->LineTraceSingleByObjectType(Passage, Track.LastCom, ComNow, FCollisionObjectQueryParams(ECC_WorldStatic), PassageQuery) &&
				!Passage.bStartPenetrating &&
				World->LineTraceSingleByObjectType(Back, ComNow, Track.LastCom, FCollisionObjectQueryParams(ECC_WorldStatic), PassageQuery) &&
				!Back.bStartPenetrating)
			{
				++Track.WorldTunnelFrames;
			}
		}
		if (bFree && Track.WorldFirstS >= 0.0)
		{
			constexpr double StillCmS = 2.0;
			constexpr double StillRadS = 0.2;
			const FVector Velocity = PropBody->GetUnrealWorldVelocity();
			const FVector Angular = PropBody->GetUnrealWorldAngularVelocityInRadians();
			// (Decision 501, read only: a bounce back against the way it came, its speed over the first PropReboundWindowS and how
			// far back its middle went; the window a probe's, not tuning: a bounce off a wall is over in a few frames.)
			constexpr double PropReboundWindowS = 0.1;
			if (!Track.WorldFirstInLevel.IsZero())
			{
				if (NowS - Track.WorldFirstS <= PropReboundWindowS + KINDA_SMALL_NUMBER)
				{
					Track.ReboundCmS = FMath::Max(Track.ReboundCmS, -FVector::DotProduct(Velocity, Track.WorldFirstInLevel));
				}
				Track.ReboundCm = FMath::Max(Track.ReboundCm, -FVector::DotProduct(ComNow - Track.WorldFirstComCm, Track.WorldFirstInLevel));
			}
			Track.BounceCm = FMath::Max(Track.BounceCm, ComNow.Z - Track.TouchComZ);
			if (NowS > Track.WorldFirstS + KINDA_SMALL_NUMBER)
			{
				Track.FloorPathCm += FVector::Dist2D(ComNow, Track.LastCom);
				Track.TurnedAfterTouchRad += Angular.Size() * FixedDt;
			}
			if (Velocity.Size() > StillCmS || Angular.Size() > StillRadS)
			{
				Track.LastMovingS = NowS;
			}
		}
		if (Track.ThrownMetS >= 0.0 && NowS - Track.ThrownMetS <= PropStruckWindowS + KINDA_SMALL_NUMBER)
		{
			if (const FSandboxBodySample* Struck = Bodies.FindByPredicate([&Track](const FSandboxBodySample& Body) { return Body.Bone == Track.ThrownMetBone; }))
			{
				Track.ThrownStruckChangeCmS = FMath::Max(Track.ThrownStruckChangeCmS, (Struck->LinearVelocity - Track.ThrownStruckBefore).Size());
			}
		}
		Track.LastVelocity = PropBody->GetUnrealWorldVelocity();
		Track.LastAngular = PropBody->GetUnrealWorldAngularVelocityInRadians();
		Track.LastCom = PropBody->GetCOMPosition();
		Track.LastSeenS = NowS;
	}
}

void FPropTracker::EndFrame(const TArray<FSandboxBodySample>& Bodies)
{
	for (const FSandboxBodySample& Sample : Bodies)
	{
		PropLastBoneVelocity.Add(Sample.Bone, Sample.LinearVelocity);
	}
}

void FHandTracker::OnHand(int32 Index, const USandboxEffectorComponent& Effector, const FScenarioFrame& Frame, const AActor* Rig, const AActor* Character)
{
	if (FirstContactFrames[Index] < 0 && Effector.GetStats().ContactFrames > 0)
	{
		FirstContactFrames[Index] = Frame.FrameIndex;
	}
	TrackEffector(Index, Effector, Frame, Rig, Character);
	TrackGrabLead(Index, Effector, Frame);
}

void FHandTracker::EndFrame(const TArray<FSandboxBodySample>& Bodies)
{
	PreviousBodies = Bodies;
}

void FHandTracker::TrackGrabLead(int32 Index, const USandboxEffectorComponent& Effector, const FScenarioFrame& Frame)
{
	// C28 (docs/natural-body.md, its arm_lead_s): along the way the hand's target went since the grab began, when the held body first went
	// 10 cm and the chest 5 cm. Read only: positions of bodies, no query of the world.
	constexpr double HeldLeadCm = 10.0;
	constexpr double ChestLeadCm = 5.0;
	constexpr double WayFromCm = 2.0;
	if (!GrabLeads.IsValidIndex(Index) || !Frame.Mesh)
	{
		return;
	}
	FGrabLead& Lead = GrabLeads[Index];
	const USkeletalMeshComponent* Mesh = Frame.Mesh;
	const bool bHolds = Mesh && Effector.IsGrabbing() && Effector.GetGrabbedComponent() == Mesh;
	if (Lead.bDone || (!bHolds && !Lead.bActive))
	{
		return;
	}
	if (!bHolds)
	{
		Lead.bActive = false;
		Lead.bDone = true;
		return;
	}
	const FBodyInstance* Held = Mesh->GetBodyInstance(Effector.GetGrabbedBone());
	const FBodyInstance* Chest = Mesh->GetBodyInstance(TEXT("spine_04"));
	if (!Held || !Chest || !Held->IsValidBodyInstance() || !Chest->IsValidBodyInstance())
	{
		return;
	}
	const double NowS = Frame.FrameIndex * Frame.FixedDt;
	if (!Lead.bActive)
	{
		Lead.bActive = true;
		Lead.Bone = Effector.GetGrabbedBone();
		Lead.BoneStart = Held->GetCOMPosition();
		Lead.ChestStart = Chest->GetCOMPosition();
		Lead.TargetStart = Effector.GetTarget().Location;
		Lead.StartS = NowS;
		return;
	}
	const FVector Way = Effector.GetTarget().Location - Lead.TargetStart;
	if (Way.Size() < WayFromCm)
	{
		return;
	}
	const FVector Along = Way.GetSafeNormal();
	if (Lead.BoneMovedS < 0.0 && FVector::DotProduct(Held->GetCOMPosition() - Lead.BoneStart, Along) >= HeldLeadCm)
	{
		Lead.BoneMovedS = NowS - Lead.StartS;
	}
	if (Lead.ChestMovedS < 0.0 && FVector::DotProduct(Chest->GetCOMPosition() - Lead.ChestStart, Along) >= ChestLeadCm)
	{
		Lead.ChestMovedS = NowS - Lead.StartS;
	}
}

void FHandTracker::TrackEffector(int32 Index, const USandboxEffectorComponent& Effector, const FScenarioFrame& Frame, const AActor* Rig, const AActor* Character)
{
	// Measured from outside, with scene queries on the state after this frame's step. Queries change
	// nothing, and they do not depend on the solver's contacts: a hand the solver let through is seen here.
	FEffectorTrack& Track = Tracks[Index];
	const TArray<FSandboxBodySample>& Bodies = *Frame.Bodies;
	const FSandboxEffectorStats& Stats = Effector.GetStats();
	// A hand that holds something collides with no body, by design: what it lies in then it has not gone through.
	const USkeletalMeshComponent* Mesh = Character && !Effector.IsPassingBodies() ? Frame.Mesh : nullptr;
	const UWorld& World = *Frame.World;
	// The hand's own shape: the ball, or the open hand's plate where it is and as it is turned.
	FCollisionShape Sphere;
	FVector ShapeCenter;
	FQuat ShapeRotation;
	double RadiusCm = 0.0;
	Effector.GetProbe(Sphere, ShapeCenter, ShapeRotation, RadiusCm);

	// Penetration: how far the sphere would have to move to be clear of each thing it overlaps.
	double DepthCm = 0.0;
	// The way out of the deepest of them: the shape's middle is as far from its own surface that way as the
	// shape reaches that way from its middle.
	FVector DeepestWay = FVector::ZeroVector;
	FName Into;
	if (Mesh)
	{
		for (const FBodyInstance* Body : Mesh->Bodies)
		{
			FMTDResult Separation;
			if (Body && Body->IsValidBodyInstance() && SandboxShapes::OverlapTest(*Body, ShapeCenter, ShapeRotation, Sphere, &Separation) && Separation.Distance > DepthCm)
			{
				DepthCm = Separation.Distance;
				DeepestWay = Separation.Direction;
				Into = Mesh->GetBoneName(Body->InstanceBoneIndex);
			}
		}
	}
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	if (!Effector.IsPassingBodies())
	{
		Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
	}
	FCollisionQueryParams NotTheHands(SCENE_QUERY_STAT(SandboxEffectorProbe), /*bTraceComplex*/ false);
	NotTheHands.AddIgnoredActor(Rig);
	FCollisionQueryParams TheWorld = NotTheHands;
	if (Character)
	{
		// The character's bodies were asked one by one above.
		TheWorld.AddIgnoredActor(Character);
	}
	TArray<FOverlapResult> Overlaps;
	World.OverlapMultiByObjectType(Overlaps, ShapeCenter, ShapeRotation, Objects, Sphere, TheWorld);
	for (const FOverlapResult& Overlap : Overlaps)
	{
		UPrimitiveComponent* Component = Overlap.GetComponent();
		FMTDResult Separation;
		if (Component && Component->ComputePenetration(Separation, Sphere, ShapeCenter, ShapeRotation) && Separation.Distance > DepthCm)
		{
			DepthCm = Separation.Distance;
			DeepestWay = Separation.Direction;
			Into = Component->GetOwner() ? Component->GetOwner()->GetFName() : Component->GetFName();
		}
	}
	if (DepthCm > Track.MaxPenetrationCm)
	{
		Track.MaxPenetrationCm = DepthCm;
		Track.DeepestInto = Into;
	}

	// How far the shape reaches from its middle the way the deepest overlap would be left: a ball its radius
	// every way, the open hand's plate half its thickness flat on and half its length or width edge on. (Held
	// to half its thickness whatever way it lay, a plate that was 2 cm deep in a foot, not by its flat side,
	// was taken for a hand that had gone through.)
	double ReachCm = RadiusCm;
	if (Sphere.IsBox() && !DeepestWay.IsNearlyZero())
	{
		const FVector Local = ShapeRotation.UnrotateVector(DeepestWay.GetSafeNormal());
		const FVector Half = Sphere.GetBox();
		ReachCm = FMath::Abs(Local.X) * Half.X + FMath::Abs(Local.Y) * Half.Y + FMath::Abs(Local.Z) * Half.Z;
	}

	// Tunnelling: the centre of a sphere cannot get closer to a surface than its radius (nor the middle of the
	// open hand's plate than the plate reaches that way). If the straight line from where the centre was a frame ago
	// to where it is now crosses a surface, or the centre lies inside a shape, the hand went through
	// something. A snap is not motion and is left out; it fails the run on its own. Nor is the frame in
	// which the hand changes from the ball to the plate or back: the two have their middles in other places.
	const bool bMoved = Track.bHaveLast && Stats.Snaps == Track.LastSnaps && Stats.ShapeChanges == Track.LastShapeChanges;
	// A line that begins inside a shape leaves it and has not gone through it: the open hand that has just let go of a thing it
	// held round (the bat's handle through the middle of its plate) comes out of it; whether a hand is inside something is the
	// depth's to say, above (the throws of the owner's list of 8 December 2026).
	FHitResult Crossed;
	const bool bCrossed = bMoved && World.LineTraceSingleByObjectType(Crossed, Track.LastCenter, ShapeCenter, Objects, NotTheHands) &&
		!Crossed.bStartPenetrating;
	if (bCrossed || DepthCm >= ReachCm)
	{
		++Track.TunnelFrames;
		if (FirstTunnelFrameSeen < 0)
		{
			FirstTunnelFrameSeen = Frame.FrameIndex;
			FirstTunnelledSeen = !bCrossed ? Into : !Crossed.BoneName.IsNone() ? Crossed.BoneName : Crossed.GetActor() ? Crossed.GetActor()->GetFName() : NAME_None;
		}
	}
	Track.LastCenter = ShapeCenter;
	Track.LastSnaps = Stats.Snaps;
	Track.LastShapeChanges = Stats.ShapeChanges;
	Track.bHaveLast = true;

	// The struck body: the body of the character the effector touched first, and how far it moves from
	// where it was just before (the sample of the frame before the one that brought the contact).
	if (!Track.bFirstContactSeen && Stats.ContactFrames > 0)
	{
		Track.bFirstContactSeen = true;
		const FSandboxBodySample* Before = PreviousBodies.FindByPredicate([&Stats](const FSandboxBodySample& Body) { return Body.Bone == Stats.FirstTouched; });
		if (Before)
		{
			Track.StruckBone = Stats.FirstTouched;
			Track.StruckStart = Before->CenterOfMass;
		}
	}
	if (!Track.StruckBone.IsNone())
	{
		if (const FSandboxBodySample* Now = Bodies.FindByPredicate([&Track](const FSandboxBodySample& Body) { return Body.Bone == Track.StruckBone; }))
		{
			Track.StruckDisplacementCm = FMath::Max(Track.StruckDisplacementCm, FVector::Dist(Now->CenterOfMass, Track.StruckStart));
		}
	}
}


void FFeetTracker::OnFeet(const USandboxBodyController& Controller, const FSandboxBalanceView& Balance, const USkeletalMeshComponent& Mesh, double TimeS)
{
	const FName Feet[2] = { Controller.GetTuning().Rig.FootLeft, Controller.GetTuning().Rig.FootRight };
	{
		// L2 (C46), read only: where the feet and the pelvis stood at first, and how far a knee that carries the body bends.
		static const FName Thighs[2] = { FName(TEXT("thigh_l")), FName(TEXT("thigh_r")) };
		static const FName Calves[2] = { FName(TEXT("calf_l")), FName(TEXT("calf_r")) };
		const FBodyInstance* Both[2] = { Mesh.GetBodyInstance(Feet[0]), Mesh.GetBodyInstance(Feet[1]) };
		if (!bStanceStartSeen && Both[0] && Both[1] && Both[0]->IsValidBodyInstance() && Both[1]->IsValidBodyInstance())
		{
			bStanceStartSeen = true;
			FeetStartCm[0] = Both[0]->GetUnrealWorldTransform().GetLocation();
			FeetStartCm[1] = Both[1]->GetUnrealWorldTransform().GetLocation();
		}
		// How far apart the feet stand under an upright body.
		constexpr double WideFeetCm = 60.0;
		if (Controller.IsUpright() && Both[0] && Both[1] && Both[0]->IsValidBodyInstance() && Both[1]->IsValidBodyInstance())
		{
			const double ApartCm = FVector::Dist2D(Both[0]->GetUnrealWorldTransform().GetLocation(), Both[1]->GetUnrealWorldTransform().GetLocation());
			if (ApartCm > FeetApartMostCm)
			{
				FeetApartMostCm = ApartCm;
				FeetApartMostS = TimeS;
			}
			if (ApartCm > WideFeetCm && FeetTrackedS >= 0.0)
			{
				FeetWideS += TimeS - FeetTrackedS;
			}
			FeetTrackedS = TimeS;
		}
		else
		{
			FeetTrackedS = -1.0;
		}
		const double CarriesN = 0.2 * Controller.GetWeightN();
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const FBodyInstance* Thigh = Mesh.GetBodyInstance(Thighs[Side]);
			const FBodyInstance* Calf = Mesh.GetBodyInstance(Calves[Side]);
			if (Balance.FootForceN[Side] < CarriesN || !Thigh || !Calf || !Both[Side] || !Thigh->IsValidBodyInstance() || !Calf->IsValidBodyInstance() ||
				!Both[Side]->IsValidBodyInstance())
			{
				continue;
			}
			const FVector Knee = Calf->GetUnrealWorldTransform().GetLocation();
			const FVector Upper = (Knee - Thigh->GetUnrealWorldTransform().GetLocation()).GetSafeNormal();
			const FVector Lower = (Both[Side]->GetUnrealWorldTransform().GetLocation() - Knee).GetSafeNormal();
			const double BendDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Upper, Lower), -1.0, 1.0)));
			if (BendDeg > SupportKneeMaxDegSeen)
			{
				SupportKneeMaxDegSeen = BendDeg;
				SupportKneeMaxS = TimeS;
				SupportKneeFoot = Feet[Side];
			}
		}
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FBodyInstance* Foot = Mesh.GetBodyInstance(Feet[Side]);
		if (!Foot || !Foot->IsValidBodyInstance())
		{
			continue;
		}
		FFootTrack& Track = FootTracks[Side];
		// On the floor is touched by it at all: a foot that only carries less than the standing threshold has
		// not left the floor.
		const bool bStanding = Balance.FootForceN[Side] > 0.0;
		const FVector Location = Foot->GetUnrealWorldTransform().GetLocation();
		if (!Track.bSeen)
		{
			// The first look: where the foot is, nothing to compare with yet.
			Track.bSeen = true;
			Track.bStanding = bStanding;
			Track.LiftLocation = Location;
			Track.LiftTimeS = TimeS;
			continue;
		}
		if (Track.bStanding && !bStanding)
		{
			++FootLifts;
		}
		else if (!Track.bStanding && bStanding)
		{
			const FVector Way = Location - Track.LiftLocation;
			if (Way.Size2D() >= StepMinLengthCm && TimeS - Track.LiftTimeS >= StepMinAirS)
			{
				FStep& Step = Steps.AddDefaulted_GetRef();
				Step.Foot = Feet[Side];
				Step.LiftTimeS = Track.LiftTimeS;
				Step.LandTimeS = TimeS;
				Step.LengthCm = Way.Size2D();
				Step.DirectionDeg = FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X)) + 360.0, 360.0);
				// Across the hips' line: the left foot to the right of the right foot, or the right to the left of the left.
				const FBodyInstance* Other = Mesh.GetBodyInstance(Feet[1 - Side]);
				const FBodyInstance* HipLeft = Mesh.GetBodyInstance(FName(TEXT("thigh_l")));
				const FBodyInstance* HipRight = Mesh.GetBodyInstance(FName(TEXT("thigh_r")));
				if (Other && HipLeft && HipRight && Other->IsValidBodyInstance() && HipLeft->IsValidBodyInstance() && HipRight->IsValidBodyInstance())
				{
					const FVector LeftWay = (HipLeft->GetUnrealWorldTransform().GetLocation() - HipRight->GetUnrealWorldTransform().GetLocation()).GetSafeNormal2D();
					const double Beyond = FVector::DotProduct(Location - Other->GetUnrealWorldTransform().GetLocation(), LeftWay);
					Step.CrossCm = Feet[Side].ToString().EndsWith(TEXT("_l")) ? -Beyond : Beyond;
				}
			}
		}
		if (bStanding)
		{
			// Where the foot stood last: the place it leaves from if it lifts in the next frame.
			Track.LiftLocation = Location;
			Track.LiftTimeS = TimeS;
		}
		Track.bStanding = bStanding;
	}
}


bool FFeetTracker::TravelCm(const USandboxBodyController* Controller, const USkeletalMeshComponent* Mesh, FVector2D& OutTravel) const
{
	if (!Controller || !Mesh || !bStanceStartSeen)
	{
		return false;
	}
	const FBodyInstance* Left = Mesh->GetBodyInstance(Controller->GetTuning().Rig.FootLeft);
	const FBodyInstance* Right = Mesh->GetBodyInstance(Controller->GetTuning().Rig.FootRight);
	if (!Left || !Right || !Left->IsValidBodyInstance() || !Right->IsValidBodyInstance())
	{
		return false;
	}
	const FVector Travel = 0.5 * (Left->GetUnrealWorldTransform().GetLocation() + Right->GetUnrealWorldTransform().GetLocation()) - 0.5 * (FeetStartCm[0] + FeetStartCm[1]);
	OutTravel = FVector2D(Travel.X, Travel.Y);
	return true;
}


void FFeetTracker::WriteSteps(FJsonObject& ControlJson) const
{
	TArray<TSharedPtr<FJsonValue>> StepsJson;
	for (const FStep& Step : Steps)
	{
		const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetStringField(TEXT("foot"), Step.Foot.ToString());
		Entry->SetNumberField(TEXT("lift_t"), Step.LiftTimeS);
		Entry->SetNumberField(TEXT("land_t"), Step.LandTimeS);
		Entry->SetNumberField(TEXT("length_cm"), Step.LengthCm);
		Entry->SetNumberField(TEXT("direction_deg"), Step.DirectionDeg);
		Entry->SetNumberField(TEXT("cross_cm"), Step.CrossCm);
		StepsJson.Add(MakeShared<FJsonValueObject>(Entry));
	}
	ControlJson.SetArrayField(TEXT("steps"), StepsJson);
	{
		// Decision 135: steps that landed across the other foot, and the furthest across (cm; the least apart when none crossed; 0 with no steps).
		int32 Crossed = 0;
		double CrossMax = Steps.Num() > 0 ? -TNumericLimits<double>::Max() : 0.0;
		for (const FStep& Step : Steps)
		{
			Crossed += Step.CrossCm > 0.0 ? 1 : 0;
			CrossMax = FMath::Max(CrossMax, Step.CrossCm);
		}
		ControlJson.SetNumberField(TEXT("steps_crossed"), Crossed);
		ControlJson.SetNumberField(TEXT("step_cross_max_cm"), CrossMax);
	}
	ControlJson.SetNumberField(TEXT("step_count"), Steps.Num());
	ControlJson.SetNumberField(TEXT("foot_lifts"), FootLifts);
}

void FFeetTracker::WriteStance(FJsonObject& StanceJson) const
{
	StanceJson.SetNumberField(TEXT("support_knee_max_deg"), SupportKneeMaxDegSeen);
	StanceJson.SetNumberField(TEXT("feet_apart_most_cm"), FeetApartMostCm);
	StanceJson.SetNumberField(TEXT("feet_apart_most_t"), FeetApartMostS);
	StanceJson.SetNumberField(TEXT("feet_wide_s"), FeetWideS);
	StanceJson.SetNumberField(TEXT("support_knee_max_t"), SupportKneeMaxS);
	StanceJson.SetStringField(TEXT("support_knee_foot"), SupportKneeFoot.IsNone() ? FString() : SupportKneeFoot.ToString());
}

void FAssistTracker::OnFrame(const USandboxBodyController& Controller, bool bSettled)
{
	if (bSettled)
	{
		const FSandboxAssistLoad& Load = Controller.GetAssistLoad();
		AssistForceShareSum += Load.ForceShare;
		AssistForceShareMax = FMath::Max(AssistForceShareMax, Load.ForceShare);
		AssistTorqueShareSum += Load.TorqueShare;
		AssistTorqueShareMax = FMath::Max(AssistTorqueShareMax, Load.TorqueShare);
		for (int32 Slot = 0; Slot < FSandboxAssistLoad::SlotCount; ++Slot)
		{
			AssistHorizontalShareSum[Slot] += Load.HorizontalShare[Slot];
			AssistVerticalShareSum[Slot] += Load.VerticalShare[Slot];
		}
		++AssistSamples;
	}
	// What the assist does while the body staggers (its hold on the pelvis stays, decision 237).
	if (Controller.GetState() == ESandboxBodyState::Stagger)
	{
		const double Share = Controller.GetAssistLoad().ForceShare;
		StaggerAssistShareSum += Share;
		StaggerAssistShareMax = FMath::Max(StaggerAssistShareMax, Share);
		const double Torque = Controller.GetAssistLoad().TorqueShare;
		StaggerTorqueShareSum += Torque;
		StaggerTorqueShareMax = FMath::Max(StaggerTorqueShareMax, Torque);
		++StaggerFrames;
	}
	if (Controller.GetState() == ESandboxBodyState::GetUp)
	{
		const double Share = Controller.GetAssistLoad().ForceShare;
		GetUpAssistShareSum += Share;
		GetUpAssistShareMax = FMath::Max(GetUpAssistShareMax, Share);
		GetUpTorqueShareMax = FMath::Max(GetUpTorqueShareMax, Controller.GetAssistLoad().TorqueShare);
		++GetUpFrames;
	}
}

void FAssistTracker::WriteLoad(FJsonObject& ControlJson) const
{
	const TSharedRef<FJsonObject> Assist = MakeShared<FJsonObject>();
	Assist->SetNumberField(TEXT("force_share_mean"), AssistSamples > 0 ? AssistForceShareSum / AssistSamples : 0.0);
	Assist->SetNumberField(TEXT("force_share_max"), AssistForceShareMax);
	Assist->SetNumberField(TEXT("torque_share_mean"), AssistSamples > 0 ? AssistTorqueShareSum / AssistSamples : 0.0);
	Assist->SetNumberField(TEXT("torque_share_max"), AssistTorqueShareMax);
	// Which body the assist holds hardest, and whether across or up: the mean of each part.
	const TSharedRef<FJsonObject> BySlot = MakeShared<FJsonObject>();
	for (int32 Slot = 0; Slot < FSandboxAssistLoad::SlotCount; ++Slot)
	{
		const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetNumberField(TEXT("horizontal_share_mean"), AssistSamples > 0 ? AssistHorizontalShareSum[Slot] / AssistSamples : 0.0);
		Entry->SetNumberField(TEXT("vertical_share_mean"), AssistSamples > 0 ? AssistVerticalShareSum[Slot] / AssistSamples : 0.0);
		BySlot->SetObjectField(FSandboxAssistLoad::SlotName(Slot), Entry);
	}
	Assist->SetObjectField(TEXT("by_body"), BySlot);
	ControlJson.SetObjectField(TEXT("assist_load"), Assist);
}

void FAssistTracker::WriteGetUp(FJsonObject& GetUpJson, double FixedDt) const
{
	GetUpJson.SetNumberField(TEXT("seconds"), GetUpFrames * FixedDt);
	GetUpJson.SetNumberField(TEXT("assist_force_share_mean"), GetUpFrames > 0 ? GetUpAssistShareSum / GetUpFrames : 0.0);
	GetUpJson.SetNumberField(TEXT("assist_force_share_max"), GetUpAssistShareMax);
	GetUpJson.SetNumberField(TEXT("assist_torque_share_max"), GetUpTorqueShareMax);
}

void FAssistTracker::WriteStagger(FJsonObject& StaggerJson, double FixedDt) const
{
	StaggerJson.SetNumberField(TEXT("frames"), StaggerFrames);
	StaggerJson.SetNumberField(TEXT("seconds"), StaggerFrames * FixedDt);
	StaggerJson.SetNumberField(TEXT("assist_force_share_mean"), StaggerFrames > 0 ? StaggerAssistShareSum / StaggerFrames : 0.0);
	StaggerJson.SetNumberField(TEXT("assist_force_share_max"), StaggerAssistShareMax);
	StaggerJson.SetNumberField(TEXT("assist_torque_share_mean"), StaggerFrames > 0 ? StaggerTorqueShareSum / StaggerFrames : 0.0);
	StaggerJson.SetNumberField(TEXT("assist_torque_share_max"), StaggerTorqueShareMax);
}

void FFallSenseTracker::OnFrame(const USandboxBodyController& Controller, double FixedDt)
{
	if (!bFallSenseDone)
	{
		const FSandboxFallSense& Sense = Controller.GetFallSense();
		const double SensedAtS = Controller.GetElapsedS() - FixedDt;
		const bool bFalling = Controller.GetState() == ESandboxBodyState::Falling;
		if (FallSenseForeseenS.Num() == 0 && Sense.bValid)
		{
			FallSenseStartS = SensedAtS;
			bFallSenseOther = Sense.bOther;
			FallSenseWay = Sense.Way;
			FallSenseStartComCm = Controller.GetBalance().CenterOfMass;
		}
		if (FallSenseForeseenS.Num() > 0 || Sense.bValid)
		{
			if (Controller.GetTrunkTouchedS() >= 0.0)
			{
				FallSenseImpactS = Controller.GetTrunkTouchedS();
				FallSenseImpactComCm = Controller.GetBalance().CenterOfMass;
				if (FallSenseForeseenS.Num() == 0)
				{
					FallSenseForeseenS.Add(SensedAtS + Sense.TimeToImpactS);
				}
				bFallSenseDone = true;
			}
			else if (!bFalling)
			{
				bFallSenseDone = true;
			}
			else if (Sense.bValid)
			{
				FallSenseForeseenS.Add(SensedAtS + Sense.TimeToImpactS);
			}
		}
	}
}

void FFallSenseTracker::Write(FJsonObject& FallJson) const
{
	if (FallSenseForeseenS.Num() > 0)
	{
		const TSharedRef<FJsonObject> SenseJson = MakeShared<FJsonObject>();
		const bool bMet = FallSenseImpactS >= 0.0;
		SenseJson->SetNumberField(TEXT("frames"), FallSenseForeseenS.Num());
		SenseJson->SetNumberField(TEXT("foreseen_s"), FallSenseForeseenS[0] - FallSenseStartS);
		SenseJson->SetBoolField(TEXT("other_than_floor"), bFallSenseOther);
		SenseJson->SetField(TEXT("impact_s"), bMet ? TrackerNumber(FallSenseImpactS - FallSenseStartS) : TrackerNull());
		SenseJson->SetField(TEXT("first_error_s"), bMet ? TrackerNumber(FallSenseForeseenS[0] - FallSenseImpactS) : TrackerNull());
		double ErrorSumS = 0.0;
		for (const double ForeseenS : FallSenseForeseenS)
		{
			ErrorSumS += FMath::Abs(ForeseenS - FallSenseImpactS);
		}
		SenseJson->SetField(TEXT("mean_abs_error_s"), bMet ? TrackerNumber(ErrorSumS / FallSenseForeseenS.Num()) : TrackerNull());
		// The way foreseen at the fall's start against the way the centre of mass went until the trunk touched, degrees; none for a
		// body that went less than 5 cm over the floor (it sank).
		const FVector2D WentCm(FallSenseImpactComCm.X - FallSenseStartComCm.X, FallSenseImpactComCm.Y - FallSenseStartComCm.Y);
		const FVector2D Went = WentCm.GetSafeNormal();
		const bool bWays = bMet && WentCm.Size() >= 5.0 && !FallSenseWay.IsNearlyZero();
		SenseJson->SetField(TEXT("went_cm"), bMet ? TrackerNumber(WentCm.Size()) : TrackerNull());
		SenseJson->SetField(TEXT("way_error_deg"), bWays ? TrackerNumber(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector2D::DotProduct(FallSenseWay, Went), -1.0, 1.0)))) : TrackerNull());
		FallJson.SetObjectField(TEXT("sense"), SenseJson);
	}
}
