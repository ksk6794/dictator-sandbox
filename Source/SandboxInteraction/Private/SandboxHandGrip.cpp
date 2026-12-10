#include "SandboxHandGrip.h"
#include "CollisionShape.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/PhysicsSettings.h"
#include "Physics/Experimental/PhysInterface_Chaos.h"
#include "PhysicsProxy/SingleParticlePhysicsProxy.h"
#include "Rendering/SkeletalMeshLODModel.h"
#include "Rendering/SkeletalMeshModel.h"
#include "SandboxCore.h"
#include "SandboxShapes.h"
#include "SandboxTiming.h"

namespace
{
	// Every second vertex of the hand's mesh as a point of its skin: about 1.5 mm apart, enough to find where it lies against a thing.
	constexpr int32 SkinPointStep = 2;
	// Half the palm's breadth along the handle (cm): the skin beyond it is not where the fist closes.
	constexpr double PalmBreadthHalfCm = 5.0;
	// How far along a handle's line grab_grip_fit 3 looks for skin in front of it (a line inside the hand): the four fingers' span, short
	// of the palm's cupped edges, which rise in front of a line that lies in the palm's hollow.
	constexpr double InsideBreadthHalfCm = 3.0;
	// How far the handle may be turned in the palm's plane to pass the ball of the thumb (degrees) and the step it is turned by.
	constexpr double PalmSlantMaxDeg = 40.0;
	constexpr double PalmSlantStepDeg = 5.0;
	// The loosest share of the grip's angles tried for a handle that clears the palm, and the step down to it.
	constexpr double GripLeastShare = 0.3;
	constexpr double GripShareStep = 0.025;
	// The step the index and little fingers' bend comes down by, under the middle two's, to clear the palm's edges.
	constexpr double GripEdgeShareStep = 0.05;
	// How far from its joint a point of a finger's segment has to be to tell that segment's touch (cm): the skin over the joint belongs to both.
	constexpr double SkinPastJointCm = 0.8;
	// The steps a finger closes by on a held thing with its skin (1/32 of the way from open to a fist each).
	constexpr int32 WrapSteps = 32;
	// The lines grab_grip_fit 3 tries in the hand, from the middle finger's knuckle: back toward the wrist and forward along the fingers,
	// out of the palm, turned in its plane; on a grid of these steps, then one of half steps round the best (a reach that holds any
	// handle a hand closes on; the steps a millimetre's worth of difference in the look at a finger's end).
	constexpr double GripSearchBackCm = 3.0;
	// What a finger that touches the line nowhere takes off its tightness (a finger's whole share is 1): a hand holds by all four.
	constexpr double UntouchedFingerCost = 0.5;
	constexpr double GripSearchForwardCm = 5.0;
	constexpr double GripSearchOutCm = 4.5;
	constexpr double GripSearchStepCm = 0.5;
	constexpr double GripSearchSlantDeg = 30.0;
	constexpr double GripSearchSlantStepDeg = 10.0;
	// How far the fingers are closed while a held thing is drawn into the hand, before they close round it (a share of a fist).
	constexpr double DrawCurlShare = 0.4;
}

void FSandboxHandGrip::ReadSkinPoints(const USkeletalMesh& Mesh)
{
	SkinLocal.Reset();
	GripSearchKept.Reset();
	SkinBone.Reset();
	SkinJoint.Reset();
	for (TArray<int32>& Tellers : SkinTellers)
	{
		Tellers.Reset();
	}
#if WITH_EDITORONLY_DATA
	const FSkeletalMeshModel* Model = const_cast<USkeletalMesh&>(Mesh).GetImportedModel();
	if (!Model || Model->LODModels.Num() == 0)
	{
		return;
	}
	TArray<FTransform> Local;
	TArray<FTransform> Space;
	HandRig.Pose(FSandboxHandCurls(), Local);
	HandRig.ToMeshSpace(Local, Space);
	int32 Count = 0;
	for (const FSkelMeshSection& Section : Model->LODModels[0].Sections)
	{
		for (const FSoftSkinVertex& Vertex : Section.SoftVertices)
		{
			if (Count++ % SkinPointStep != 0)
			{
				continue;
			}
			int32 Most = 0;
			for (int32 Influence = 1; Influence < MAX_TOTAL_INFLUENCES; ++Influence)
			{
				Most = Vertex.InfluenceWeights[Influence] > Vertex.InfluenceWeights[Most] ? Influence : Most;
			}
			const int32 Bone = Section.BoneMap.IsValidIndex(Vertex.InfluenceBones[Most]) ? Section.BoneMap[Vertex.InfluenceBones[Most]] : INDEX_NONE;
			if (!Space.IsValidIndex(Bone))
			{
				continue;
			}
			SkinLocal.Add(Space[Bone].InverseTransformPosition(FVector(Vertex.Position)));
			SkinBone.Add(Bone);
			SkinJoint.Add(HandRig.FingerJointOf(Bone));
			// The skin round the joint a segment turns about lies on the segment before it as well: only what is past it tells.
			if (SkinJoint.Last() != INDEX_NONE && SkinLocal.Last().SizeSquared() > FMath::Square(SkinPastJointCm))
			{
				SkinTellers[SkinJoint.Last()].Add(SkinLocal.Num() - 1);
			}
		}
	}
#endif
}

bool FSandboxHandGrip::IsFingerBone(int32 Bone) const
{
	// One of the four fingers' joints or a bone that hangs from one (FSandboxHandRig::FingerJointOf).
	return HandRig.FingerJointOf(Bone) >= 3;
}

bool FSandboxHandGrip::GripOnHand(FVector& OutPoint, FVector& OutAxis, FVector* OutPalm) const
{
	const FSandboxEffectorTuning& Tuning = *TuningOf;
	if (!bHandRigBuilt)
	{
		return false;
	}
	// The knuckles of the four fingers in the mesh's space (a finger's curl turns its bones, not where its knuckle is). A handle in a
	// fist lies along their row on the palm's side, a little toward the wrist, the curled fingers round it.
	const double Shares[5] = { 0.0, 0.0, 0.0, 0.0, 0.0 };
	TArray<FTransform> Local;
	TArray<FTransform> Space;
	HandRig.Pose(CurlsAt(Shares), Local);
	HandRig.ToMeshSpace(Local, Space);
	const FVector Index = Space[HandRig.JointBone(1, 0)].GetLocation();
	const FVector Little = Space[HandRig.JointBone(4, 0)].GetLocation();
	FVector Middle = FVector::ZeroVector;
	for (int32 Finger = 1; Finger < 5; ++Finger)
	{
		Middle += Space[HandRig.JointBone(Finger, 0)].GetLocation() * 0.25;
	}
	const FVector Along = HandRig.GetHandFrame().GetRotation().GetAxisX();
	const FVector Palm = HandRig.GetPalmNormal().GetSafeNormal();
	// With grab_grip_fit the caller lays the line out of the palm by the skin and the handle's own thickness.
	const FVector InMesh = Middle - Along * Tuning.GrabGripBackCm + Palm * (Tuning.GrabGripFit > 0.5 ? 0.0 : Tuning.GrabGripPalmCm);
	// From the little finger's knuckle to the index's, kept in the palm's plane, turned toward the fingertips.
	FVector Row = Index - Little;
	Row = (Row - Palm * FVector::DotProduct(Row, Palm)).GetSafeNormal();
	const FVector Forward = (Along - Palm * FVector::DotProduct(Along, Palm) - Row * FVector::DotProduct(Along, Row)).GetSafeNormal();
	const double Tilt = FMath::DegreesToRadians(Tuning.GrabGripTiltDeg);
	const FVector AxisInMesh = (Row * FMath::Cos(Tilt) + Forward * FMath::Sin(Tilt)).GetSafeNormal();
	OutPoint = HandMeshOnHand.TransformPosition(InMesh);
	OutAxis = HandMeshOnHand.TransformVectorNoScale(AxisInMesh).GetSafeNormal();
	if (OutPalm)
	{
		*OutPalm = HandMeshOnHand.TransformVectorNoScale(Palm).GetSafeNormal();
	}
	return !OutAxis.IsNearlyZero();
}

void FSandboxHandGrip::PlaceHandMesh(const FVector& WristOnHand)
{
	const FTransform& MeshFrame = HandRig.GetHandFrame();
	const FQuat Turn = MeshFrame.GetRotation().Inverse();
	HandMeshOnHand = FTransform(Turn, WristOnHand - Turn.RotateVector(MeshFrame.GetLocation()));
}

void FSandboxHandGrip::HandBox(double Share, bool bWithThumb, FBox& OutBox) const
{
	const FSandboxEffectorTuning& Tuning = *TuningOf;
	// The hand at Share of the way from open to a fist, as UpdateHandMesh poses it; the box of its wrist, joints and tips in the hand's
	// own frame with the wrist at its origin.
	const double Shares[5] = { Share, Share, Share, Share, Share };
	TArray<FTransform> Local;
	TArray<FTransform> Space;
	HandRig.Pose(CurlsAt(Shares), Local);
	HandRig.ToMeshSpace(Local, Space);
	const FTransform& Frame0 = HandRig.GetHandFrame();
	OutBox = FBox(ForceInit);
	OutBox += FVector::ZeroVector;
	for (int32 Finger = bWithThumb ? 0 : 1; Finger < 5; ++Finger)
	{
		for (int32 Joint = 0; Joint < 3; ++Joint)
		{
			OutBox += Frame0.InverseTransformPosition(Space[HandRig.JointBone(Finger, Joint)].GetLocation());
		}
		OutBox += Frame0.InverseTransformPosition(HandRig.TipInMeshSpace(Space, Finger));
	}
	OutBox = OutBox.ExpandBy(Tuning.MeshFitSkinCm);
}

FSandboxHandCurls FSandboxHandGrip::CurlsAt(const double Shares[5]) const
{
	double Joints[5][3];
	for (int32 Finger = 0; Finger < 5; ++Finger)
	{
		Joints[Finger][0] = Joints[Finger][1] = Joints[Finger][2] = Shares[Finger];
	}
	return CurlsAtJoints(Joints);
}

bool FSandboxHandGrip::GripInFingers(double HalfCm, FVector& OutPoint, FVector& OutAxis, double& OutBaseDeg, double& OutMiddleDeg) const
{
	const FSandboxEffectorTuning& Tuning = *TuningOf;
	if (!bHandRigBuilt)
	{
		return false;
	}
	// The handle's axis lies a finger's half thickness and the handle's off each finger's first two segments, inside their bend.
	const double Off = HalfCm + Tuning.MeshWrapFingerCm;
	TArray<FTransform> Local;
	TArray<FTransform> Space;
	// The line for the middle and ring fingers bent to Share of grab_grip_base_deg and grab_grip_middle_deg and the index and little
	// fingers to EdgeShare, in the mesh's space; Space their pose.
	const auto LineAt = [&](double Share, double EdgeShare, FVector& OutMiddle, FVector& OutWay)
	{
		FSandboxHandCurls Curls;
		for (int32 Finger = 1; Finger < 5; ++Finger)
		{
			const double Bend = Finger == 1 || Finger == 4 ? EdgeShare : Share;
			Curls.Deg[Finger][0] = Tuning.GrabGripBaseDeg * Bend;
			Curls.Deg[Finger][1] = Tuning.GrabGripMiddleDeg * Bend;
			Curls.SpreadDeg[Finger] = Tuning.MeshTogether * HandRig.TogetherDeg(Finger);
		}
		HandRig.Pose(Curls, Local);
		HandRig.ToMeshSpace(Local, Space);
		FVector Places[5];
		for (int32 Finger = 1; Finger < 5; ++Finger)
		{
			const FVector P0 = Space[HandRig.JointBone(Finger, 0)].GetLocation();
			const FVector P1 = Space[HandRig.JointBone(Finger, 1)].GetLocation();
			const FVector P2 = Space[HandRig.JointBone(Finger, 2)].GetLocation();
			const FVector D0 = (P1 - P0).GetSafeNormal();
			const FVector D1 = (P2 - P1).GetSafeNormal();
			const FVector Normal = FVector::CrossProduct(D0, D1).GetSafeNormal();
			const double Dot = FVector::DotProduct(D0, D1);
			if (Normal.IsNearlyZero() || 1.0 - Dot * Dot < 1.0e-6)
			{
				return false;
			}
			FVector In0 = FVector::CrossProduct(Normal, D0);
			In0 *= FVector::DotProduct(In0, D1) >= 0.0 ? 1.0 : -1.0;
			FVector In1 = FVector::CrossProduct(Normal, D1);
			In1 *= FVector::DotProduct(In1, -D0) >= 0.0 ? 1.0 : -1.0;
			// Where the two segments' lines, each moved inward by Off, cross (in the finger's plane): A + s D0 = B + t D1.
			const FVector A = P0 + In0 * Off;
			const FVector W = A - (P1 + In1 * Off);
			Places[Finger] = A + D0 * ((Dot * FVector::DotProduct(D1, W) - FVector::DotProduct(D0, W)) / (1.0 - Dot * Dot));
		}
		OutMiddle = FVector::ZeroVector;
		for (int32 Finger = 1; Finger < 5; ++Finger)
		{
			OutMiddle += Places[Finger] * 0.25;
		}
		// Toward the thumb's side: from the little finger's place to the index's, by a least-squares line through the four.
		OutWay = Places[1] - Places[4];
		for (int32 Round = 0; Round < 8; ++Round)
		{
			FVector Next = FVector::ZeroVector;
			for (int32 Finger = 1; Finger < 5; ++Finger)
			{
				const FVector Away = Places[Finger] - OutMiddle;
				Next += Away * FVector::DotProduct(Away, OutWay);
			}
			OutWay = Next.GetSafeNormal();
		}
		if (FVector::DotProduct(OutWay, Places[1] - Places[4]) < 0.0)
		{
			OutWay = -OutWay;
		}
		return !OutWay.IsNearlyZero();
	};
	// Whether no point of the palm's skin lies nearer the line than the handle's half thickness and the gap. The four fingers and the
	// thumb (its base, the ball of the thumb, turns across the palm in a grip) close round it by themselves; what lies beyond the hand's breadth along the line
	// (the forearm) is not in the fist's way.
	const double Least = HalfCm + Tuning.GrabGripPalmClearCm;
	const auto Clear = [&](const FVector& On, const FVector& Way)
	{
		for (int32 Point = 0; Point < SkinLocal.Num(); ++Point)
		{
			const int32 Joint = SkinJoint[Point];
			if (Joint != INDEX_NONE)
			{
				continue;
			}
			const FVector Away = Space[SkinBone[Point]].TransformPosition(SkinLocal[Point]) - On;
			const double Along = FVector::DotProduct(Away, Way);
			if (FMath::Abs(Along) <= PalmBreadthHalfCm && (Away - Way * Along).SizeSquared() < Least * Least)
			{
				return false;
			}
		}
		return true;
	};
	FVector Middle;
	FVector Axis;
	double Share = 1.0;
	double SlantDeg = 0.0;
	if (SkinLocal.Num() > 0)
	{
		// The tightest bend whose handle clears the palm, turned in the palm's plane (a handle lies across a hand on a slant, from the
		// index finger's base to the palm's far edge, past the ball of the thumb) by the least turn that clears it; the index and little
		// fingers bent less first, where a straight handle leaves the cupped palm by its edges.
		const FVector Out = HandRig.GetPalmNormal().GetSafeNormal();
		bool bFound = false;
		double EdgeShare = 1.0;
		for (Share = 1.0; Share >= GripLeastShare - 1.0e-6 && !bFound; Share -= GripShareStep)
		for (EdgeShare = Share; EdgeShare >= GripLeastShare - 1.0e-6 && !bFound; EdgeShare -= GripEdgeShareStep)
		{
			FVector AtMiddle;
			FVector AtWay;
			if (!LineAt(Share, EdgeShare, AtMiddle, AtWay))
			{
				continue;
			}
			for (int32 Step = 0; Step <= FMath::RoundToInt(PalmSlantMaxDeg / PalmSlantStepDeg) && !bFound; ++Step)
			{
				for (const double Sign : { 1.0, -1.0 })
				{
					const double Deg = Sign * Step * PalmSlantStepDeg;
					const FVector Way = FQuat(Out, FMath::DegreesToRadians(Deg)).RotateVector(AtWay);
					if (Clear(AtMiddle, Way))
					{
						Middle = AtMiddle;
						Axis = Way;
						SlantDeg = Deg;
						bFound = true;
						break;
					}
				}
			}
		}
		Share += bFound ? GripShareStep : 0.0;
		EdgeShare += bFound ? GripEdgeShareStep : 0.0;
		if (!bFound && !LineAt(GripLeastShare, GripLeastShare, Middle, Axis))
		{
			return false;
		}
		UE_LOG(LogSandbox, Display, TEXT("Effector %s: the fingers bent to %.2f of the grip's angles (the index and little fingers %.2f) and the handle turned %.0f degrees in the palm's plane to keep %.2f cm off its skin%s"),
			*Id.ToString(), Share, EdgeShare, SlantDeg, Tuning.GrabGripPalmClearCm, bFound ? TEXT("") : TEXT(" (not found: the loosest taken)"));
	}
	else if (!LineAt(1.0, 1.0, Middle, Axis))
	{
		return false;
	}
	OutPoint = HandMeshOnHand.TransformPosition(Middle);
	OutAxis = HandMeshOnHand.TransformVectorNoScale(Axis).GetSafeNormal();
	OutBaseDeg = Tuning.GrabGripBaseDeg * Share;
	OutMiddleDeg = Tuning.GrabGripMiddleDeg * Share;
	return !OutAxis.IsNearlyZero();
}

namespace
{
	/** As a finger closes on a thing: all its joints together, a step at a time to Wanted; a segment that touches (Touches(Segment, Joints))
	 * stops its joint and the ones before it (they hold it against the thing), the joints after it go on. Joints come in as where it
	 * starts, with Stopped those that do not move. */
	template <typename FTouches>
	void CloseFinger(double Wanted, int32 Steps, double (&Joints)[3], bool (&Stopped)[3], FTouches&& Touches)
	{
		for (int32 Step = 1; Step <= Steps && !(Stopped[0] && Stopped[1] && Stopped[2]); ++Step)
		{
			const double Goal = Wanted * Step / Steps;
			while (!(Stopped[0] && Stopped[1] && Stopped[2]))
			{
				double Trial[3];
				for (int32 Joint = 0; Joint < 3; ++Joint)
				{
					Trial[Joint] = Stopped[Joint] ? Joints[Joint] : FMath::Max(Joints[Joint], Goal);
				}
				int32 Hit = INDEX_NONE;
				for (int32 Segment = 0; Segment < 3 && Hit == INDEX_NONE; ++Segment)
				{
					// A segment whose joints are all stopped does not move: a touch of it is one it already had.
					if (!Stopped[Segment] && Touches(Segment, Trial))
					{
						Hit = Segment;
					}
				}
				if (Hit == INDEX_NONE)
				{
					FMemory::Memcpy(Joints, Trial, sizeof(Joints));
					break;
				}
				for (int32 Joint = 0; Joint <= Hit; ++Joint)
				{
					Stopped[Joint] = true;
				}
			}
		}
	}
}

namespace
{
	/** As a hand's finger closes round a handle that lies against it: its base joint first until a segment touches, then the next, then
	 * the tip (each joint moved alone, every segment past it tested, a step at a time to Wanted). */
	template <typename FTouches>
	void CloseFingerInTurn(double Wanted, int32 Steps, double (&Joints)[3], bool (&Touched)[3], FTouches&& Touches)
	{
		for (int32 Joint = 0; Joint < 3; ++Joint)
		{
			for (int32 Step = 1; Step <= Steps; ++Step)
			{
				double Trial[3] = { Joints[0], Joints[1], Joints[2] };
				Trial[Joint] = Wanted * Step / Steps;
				if (Trial[Joint] <= Joints[Joint])
				{
					continue;
				}
				bool bHit = false;
				for (int32 Segment = Joint; Segment < 3 && !bHit; ++Segment)
				{
					if (Touches(Segment, Trial))
					{
						Touched[Segment] = bHit = true;
					}
				}
				if (bHit)
				{
					break;
				}
				Joints[Joint] = Trial[Joint];
			}
		}
	}
}

bool FSandboxHandGrip::GripBySearch(double HalfCm, FVector& OutPoint, FVector& OutAxis, double (&OutShares)[5][3]) const
{
	const FSandboxEffectorTuning& Tuning = *TuningOf;
	SANDBOX_SCOPE(HandGripBySearch);
	if (!bHandRigBuilt || SkinLocal.Num() == 0)
	{
		return false;
	}
	const int32 Key = FMath::RoundToInt(HalfCm * 10.0);
	if (const FGripLine* Kept = GripSearchKept.Find(Key))
	{
		OutPoint = HandMeshOnHand.TransformPosition(Kept->On);
		OutAxis = HandMeshOnHand.TransformVectorNoScale(Kept->Way).GetSafeNormal();
		FMemory::Memcpy(OutShares, Kept->Shares, sizeof(OutShares));
		return true;
	}
	// The hand open with its fingers together, in the mesh's space; the frame at the middle finger's knuckle: along the finger, out of
	// the palm (the side a held thing is on), across.
	TArray<FTransform> Local;
	TArray<FTransform> Rest;
	double Open[5][3] = {};
	HandRig.Pose(CurlsAtJoints(Open, Tuning.GrabGripThumbOutDeg), Local);
	HandRig.ToMeshSpace(Local, Rest);
	const FVector Knuckle = Rest[HandRig.JointBone(2, 0)].GetLocation();
	const FVector Along = (Rest[HandRig.JointBone(2, 1)].GetLocation() - Knuckle).GetSafeNormal();
	const FVector Out = (HandRig.GetPalmNormal() - Along * FVector::DotProduct(HandRig.GetPalmNormal(), Along)).GetSafeNormal();
	const FVector Across = FVector::CrossProduct(Out, Along).GetSafeNormal();
	if (Along.IsNearlyZero() || Out.IsNearlyZero())
	{
		return false;
	}
	const double PalmLeast = HalfCm + Tuning.GrabGripPalmClearCm;
	const double SkinLeast = FMath::Max(HalfCm + Tuning.MeshWrapSkinCm - Tuning.GrabGripPressCm, 0.0);
	const auto Clear = [&](const FVector& On, const FVector& Way)
	{
		for (int32 Point = 0; Point < SkinLocal.Num(); ++Point)
		{
			// The palm's skin and the ball of the thumb (the thumb's base joint's) kept off the handle; the open fingers' and the thumb's
			// skin out of it (a segment that starts in the handle stays in it as the finger closes). The palm's and the four fingers' open
			// skin is also tested for a line that runs inside the hand.
			const int32 Joint = SkinJoint[Point];
			const FVector Away = Rest[SkinBone[Point]].TransformPosition(SkinLocal[Point]) - On;
			const double AlongWay = FVector::DotProduct(Away, Way);
			const double Squared = (Away - Way * AlongWay).SizeSquared();
			if (Joint == INDEX_NONE || Joint == 0
				? FMath::Abs(AlongWay) <= PalmBreadthHalfCm && Squared < PalmLeast * PalmLeast
				: Squared < SkinLeast * SkinLeast)
			{
				return false;
			}
			// In front of it, out of the palm, across the four fingers' width: the line would run inside the hand.
			if ((Joint == INDEX_NONE || Joint >= 3) && FMath::Abs(AlongWay) <= InsideBreadthHalfCm && FVector::DotProduct(Away, Out) > 0.0
				&& FMath::Abs(FVector::DotProduct(Away, Along)) <= HalfCm)
			{
				return false;
			}
		}
		return true;
	};
	// How tightly the fingers close on the line: the mean share of their joints, the thumb's counted half; a finger that closes past it
	// and touches it nowhere holds nothing, and counts against it (the thumb, which may close over the fingers, counts nothing then).
	TArray<FTransform> Space;
	const auto Score = [&](const FVector& On, const FVector& Way, double (*OutShares)[3])
	{
		double Total = 0.0;
		Space = Rest;
		double Shares[5][3] = {};
		for (int32 Finger = 0; Finger < 5; ++Finger)
		{
			double Joints[3] = { 0.0, 0.0, 0.0 };
			bool Stopped[3] = { false, false, false };
			CloseFingerInTurn(1.0, WrapSteps, Joints, Stopped, [&](int32 Segment, const double (&Trial)[3])
			{
				Shares[Finger][0] = Trial[0];
				Shares[Finger][1] = Trial[1];
				Shares[Finger][2] = Trial[2];
				HandRig.PoseFingerInMesh(CurlsAtJoints(Shares, Tuning.GrabGripThumbOutDeg), Finger, Space);
				for (const int32 Point : SkinTellers[Finger * 3 + Segment])
				{
					const FVector Away = Space[SkinBone[Point]].TransformPosition(SkinLocal[Point]) - On;
					if ((Away - Way * FVector::DotProduct(Away, Way)).SizeSquared() <= SkinLeast * SkinLeast)
					{
						return true;
					}
				}
				return false;
			});
			Shares[Finger][0] = Joints[0];
			Shares[Finger][1] = Joints[1];
			Shares[Finger][2] = Joints[2];
			HandRig.PoseFingerInMesh(CurlsAtJoints(Shares, Tuning.GrabGripThumbOutDeg), Finger, Space);
			const bool bTouched = Stopped[0] || Stopped[1] || Stopped[2];
			Total += !bTouched ? (Finger == 0 ? 0.0 : -UntouchedFingerCost) : (Finger == 0 ? 0.5 : 1.0) * (Joints[0] + Joints[1] + Joints[2]) / 3.0;
			if (OutShares)
			{
				FMemory::Memcpy(OutShares[Finger], Joints, sizeof(Joints));
			}
		}
		return Total / 4.5;
	};
	const auto LineOf = [&](double ForwardCm, double OutCm, double SlantDeg, FVector& On, FVector& Way)
	{
		On = Knuckle + Along * ForwardCm + Out * OutCm;
		Way = FQuat(Out, FMath::DegreesToRadians(SlantDeg)).RotateVector(Across);
	};
	// A coarse grid of lines first, then a finer one round the best.
	double Best = -1.0;
	double BestForward = 0.0;
	double BestOut = 0.0;
	double BestSlant = 0.0;
	const auto Search = [&](double ForwardFrom, double ForwardTo, double ForwardStep, double OutFrom, double OutTo, double OutStep, double SlantFrom,
		double SlantTo, double SlantStep)
	{
		for (double Forward = ForwardFrom; Forward <= ForwardTo + 1.0e-6; Forward += ForwardStep)
		for (double OutCm = OutFrom; OutCm <= OutTo + 1.0e-6; OutCm += OutStep)
		for (double Slant = SlantFrom; Slant <= SlantTo + 1.0e-6; Slant += SlantStep)
		{
			FVector On;
			FVector Way;
			LineOf(Forward, OutCm, Slant, On, Way);
			if (!Clear(On, Way))
			{
				continue;
			}
			const double Tight = Score(On, Way, nullptr);
			if (Tight > Best + 1.0e-9)
			{
				Best = Tight;
				BestForward = Forward;
				BestOut = OutCm;
				BestSlant = Slant;
			}
		}
	};
	Search(-GripSearchBackCm, GripSearchForwardCm, GripSearchStepCm, 0.0, GripSearchOutCm, GripSearchStepCm, -GripSearchSlantDeg, GripSearchSlantDeg,
		GripSearchSlantStepDeg);
	if (Best < 0.0)
	{
		return false;
	}
	const double Half = 0.5 * GripSearchStepCm;
	const double HalfSlant = 0.5 * GripSearchSlantStepDeg;
	const double F0 = BestForward;
	const double O0 = BestOut;
	const double S0 = BestSlant;
	Search(F0 - Half, F0 + Half, Half, O0 - Half, O0 + Half, Half, S0 - HalfSlant, S0 + HalfSlant, HalfSlant);
	FVector On;
	FVector Way;
	LineOf(BestForward, BestOut, BestSlant, On, Way);
	double Shares[5][3] = {};
	Score(On, Way, Shares);
	UE_LOG(LogSandbox, Display, TEXT("Effector %s: the handle %.2f cm thick laid %.2f cm along the fingers from the middle knuckle and %.2f cm out of the palm, turned %.1f degrees in the palm's plane: its fingers close to %.2f of a fist (%.2f/%.2f/%.2f %.2f/%.2f/%.2f %.2f/%.2f/%.2f %.2f/%.2f/%.2f %.2f/%.2f/%.2f, the thumb first)"),
		*Id.ToString(), HalfCm, BestForward, BestOut, BestSlant, Best, Shares[0][0], Shares[0][1], Shares[0][2], Shares[1][0], Shares[1][1], Shares[1][2],
		Shares[2][0], Shares[2][1], Shares[2][2], Shares[3][0], Shares[3][1], Shares[3][2], Shares[4][0], Shares[4][1], Shares[4][2]);
	FGripLine& Found = GripSearchKept.Add(Key);
	Found.On = On;
	Found.Way = Way;
	FMemory::Memcpy(Found.Shares, Shares, sizeof(Shares));
	FMemory::Memcpy(OutShares, Shares, sizeof(Shares));
	OutPoint = HandMeshOnHand.TransformPosition(On);
	OutAxis = HandMeshOnHand.TransformVectorNoScale(Way).GetSafeNormal();
	return true;
}

double FSandboxHandGrip::ShareOfDeg(double Deg, double OpenDeg, double FistDeg)
{
	// CurlsAtJoints' angle is Lerp(open, fist, SmoothStep(share)): the share back from the angle by the smooth step's inverse.
	const double Eased = FMath::Clamp((Deg - OpenDeg) / FMath::Max(FistDeg - OpenDeg, 1.0e-3), 0.0, 1.0);
	return 0.5 - FMath::Sin(FMath::Asin(1.0 - 2.0 * Eased) / 3.0);
}

FSandboxHandCurls FSandboxHandGrip::CurlsAtJoints(const double Shares[5][3], double ThumbOutDeg) const
{
	const FSandboxEffectorTuning& Tuning = *TuningOf;
	// Each finger at its share of the way from open to a fist (eased), the angles from the tuning: four fingers by MeshOpen*Deg and
	// MeshFist*Deg, the thumb's two outer joints by MeshThumbOpenDeg and MeshThumbFistDeg, its base across the palm by MeshThumbAcrossDeg.
	const double OpenDeg[3] = { Tuning.MeshOpenBaseDeg, Tuning.MeshOpenMiddleDeg, Tuning.MeshOpenTipDeg };
	const double FistDeg[3] = { Tuning.MeshFistBaseDeg, Tuning.MeshFistMiddleDeg, Tuning.MeshFistTipDeg };
	const double ThumbOpenDeg[3] = { -ThumbOutDeg, Tuning.MeshThumbOpenDeg, Tuning.MeshThumbOpenDeg };
	const double ThumbFistDeg[3] = { Tuning.MeshThumbAcrossDeg, Tuning.MeshThumbFistDeg, Tuning.MeshThumbFistDeg };
	FSandboxHandCurls Curls;
	for (int32 Finger = 0; Finger < 5; ++Finger)
	{
		for (int32 Joint = 0; Joint < 3; ++Joint)
		{
			const double S = FMath::SmoothStep(0.0, 1.0, FMath::Clamp(Shares[Finger][Joint], 0.0, 1.0));
			Curls.Deg[Finger][Joint] = Finger == 0 ? FMath::Lerp(ThumbOpenDeg[Joint], ThumbFistDeg[Joint], S) : FMath::Lerp(OpenDeg[Joint], FistDeg[Joint], S);
		}
		if (Finger > 0 && Tuning.MeshTogether > 0.0)
		{
			// Brought together as the knuckle closes (decision 495).
			Curls.SpreadDeg[Finger] = Tuning.MeshTogether * HandRig.TogetherDeg(Finger) * FMath::SmoothStep(0.0, 1.0, FMath::Clamp(Shares[Finger][0], 0.0, 1.0));
		}
	}
	return Curls;
}

void FSandboxHandGrip::WrapShares(const FBodyInstance* Body, const UPoseableMeshComponent* HandMesh, double Wanted, double OutShares[5]) const
{
	const FSandboxEffectorTuning& Tuning = *TuningOf;
	for (int32 Finger = 0; Finger < 5; ++Finger)
	{
		OutShares[Finger] = Wanted;
	}
	if (!HandMesh || !Body || !Body->IsValidBodyInstance())
	{
		return;
	}
	// The angles as UpdateHandMesh poses them; a finger is tried alone, the others open (each finger's joints move only its own bones).
	const FTransform MeshToWorld = HandMesh->GetComponentTransform();
	const FCollisionShape Ball = FCollisionShape::MakeSphere(static_cast<float>(Tuning.MeshWrapFingerCm));
	TArray<FTransform> Local;
	TArray<FTransform> Space;
	const auto Touches = [&](int32 Finger, double Share)
	{
		double Shares[5] = { 0.0, 0.0, 0.0, 0.0, 0.0 };
		Shares[Finger] = Share;
		HandRig.Pose(CurlsAt(Shares), Local);
		HandRig.ToMeshSpace(Local, Space);
		// The middle and last joints, the tip, and the middle of each of those two segments.
		const FVector Middle = Space[HandRig.JointBone(Finger, 1)].GetLocation();
		const FVector Last = Space[HandRig.JointBone(Finger, 2)].GetLocation();
		const FVector Tip = HandRig.TipInMeshSpace(Space, Finger);
		const FVector Points[5] = { Middle, (Middle + Last) * 0.5, Last, (Last + Tip) * 0.5, Tip };
		for (const FVector& Point : Points)
		{
			if (SandboxShapes::OverlapTest(*Body, MeshToWorld.TransformPosition(Point), FQuat::Identity, Ball))
			{
				return true;
			}
		}
		return false;
	};
	for (int32 Finger = 0; Finger < 5; ++Finger)
	{
		if (Wanted <= 0.0 || !Touches(Finger, Wanted))
		{
			continue;
		}
		// The furthest it closes and touches nothing, by halving (a finger already on the body stays open); six halvings, 1/64 of the way.
		double Free = 0.0;
		double Blocked = Wanted;
		if (Touches(Finger, 0.0))
		{
			OutShares[Finger] = 0.0;
			continue;
		}
		for (int32 Halving = 0; Halving < 6; ++Halving)
		{
			const double Mid = 0.5 * (Free + Blocked);
			(Touches(Finger, Mid) ? Blocked : Free) = Mid;
		}
		OutShares[Finger] = Free;
	}
}

void FSandboxHandGrip::WrapJoints(const FBodyInstance* Body, const UPoseableMeshComponent* HandMesh, double Wanted, double OutShares[5][3]) const
{
	const FSandboxEffectorTuning& Tuning = *TuningOf;
	for (int32 Finger = 0; Finger < 5; ++Finger)
	{
		OutShares[Finger][0] = OutShares[Finger][1] = OutShares[Finger][2] = Wanted;
	}
	if (!HandMesh || !Body || !Body->IsValidBodyInstance() || Wanted <= 0.0)
	{
		return;
	}
	const FTransform MeshToWorld = HandMesh->GetComponentTransform();
	const FCollisionShape Ball = FCollisionShape::MakeSphere(static_cast<float>(Tuning.MeshWrapFingerCm));
	TArray<FTransform> Local;
	TArray<FTransform> Space;
	const bool bSkin = Tuning.MeshWrapSkinCm > 0.0 && SkinLocal.Num() > 0;
	if (bSkin)
	{
		// The reference pose once; each finger's search poses its own bones over it.
		HandRig.Pose(FSandboxHandCurls(), Local);
		HandRig.ToMeshSpace(Local, Space);
	}
	for (int32 Finger = 0; Finger < 5; ++Finger)
	{
		// The finger alone (the others open: each finger's joints move only its own bones), its joints at Shares.
		double Shares[5][3] = {};
		// Whether its segment Segment (0 from the base joint to the middle, 1 to the last, 2 to the tip) lies in the held body: its middle
		// and its end, each a ball of mesh_wrap_finger_cm.
		const auto Touches = [&](int32 Segment, const double (&Joints)[3])
		{
			Shares[Finger][0] = Joints[0];
			Shares[Finger][1] = Joints[1];
			Shares[Finger][2] = Joints[2];
			if (bSkin)
			{
				// Its own skin within mesh_wrap_skin_cm of the body; only this finger's bones posed again.
				HandRig.PoseFingerInMesh(CurlsAtJoints(Shares), Finger, Space);
				const float Least = static_cast<float>(FMath::Square(Tuning.MeshWrapSkinCm));
				for (const int32 Point : SkinTellers[Finger * 3 + Segment])
				{
					float Squared = 0.0f;
					FVector OnBody;
					if (SandboxShapes::SquaredDistanceToBody(*Body, MeshToWorld.TransformPosition(Space[SkinBone[Point]].TransformPosition(SkinLocal[Point])), Squared, OnBody) && Squared <= Least)
					{
						return true;
					}
				}
				return false;
			}
			HandRig.Pose(CurlsAtJoints(Shares), Local);
			HandRig.ToMeshSpace(Local, Space);
			const FVector From = Space[HandRig.JointBone(Finger, Segment)].GetLocation();
			const FVector To = Segment < 2 ? Space[HandRig.JointBone(Finger, Segment + 1)].GetLocation() : HandRig.TipInMeshSpace(Space, Finger);
			for (const FVector& Point : { (From + To) * 0.5, To })
			{
				if (SandboxShapes::OverlapTest(*Body, MeshToWorld.TransformPosition(Point), FQuat::Identity, Ball))
				{
					return true;
				}
			}
			return false;
		};
		double Joints[3] = { 0.0, 0.0, 0.0 };
		if (bSkin)
		{
			// As a finger closes on a thing: all its joints together, a step at a time; a segment that touches stops its joint and the
			// ones before it (they hold it against the thing), the joints after it go on.
			bool bStopped[3] = { false, false, false };
			if (Finger > 0 && FitBaseDeg >= 0.0)
			{
				// Closed in the shape the handle was laid for (its base and middle joints in that proportion, the tip open) until a segment
				// touches (the open tip too: bent further it would go into the thing); then the middle joint and the tip go on by themselves.
				const double Base = ShareOfDeg(FitBaseDeg, Tuning.MeshOpenBaseDeg, Tuning.MeshFistBaseDeg);
				const double Middle = ShareOfDeg(FitMiddleDeg, Tuning.MeshOpenMiddleDeg, Tuning.MeshFistMiddleDeg);
				const double Most = Wanted / FMath::Max3(Base, Middle, 1.0e-3);
				for (int32 Step = 1; Step <= WrapSteps; ++Step)
				{
					const double Scale = Most * Step / WrapSteps;
					const double Trial[3] = { Base * Scale, Middle * Scale, 0.0 };
					if (Touches(0, Trial) || Touches(1, Trial) || Touches(2, Trial))
					{
						break;
					}
					FMemory::Memcpy(Joints, Trial, sizeof(Joints));
				}
				bStopped[0] = true;
			}
			for (int32 Step = 1; Step <= WrapSteps && !(bStopped[0] && bStopped[1] && bStopped[2]); ++Step)
			{
				const double Goal = Wanted * Step / WrapSteps;
				while (!(bStopped[0] && bStopped[1] && bStopped[2]))
				{
					double Trial[3];
					for (int32 Joint = 0; Joint < 3; ++Joint)
					{
						Trial[Joint] = bStopped[Joint] ? Joints[Joint] : FMath::Max(Joints[Joint], Goal);
					}
					int32 Hit = INDEX_NONE;
					for (int32 Segment = 0; Segment < 3 && Hit == INDEX_NONE; ++Segment)
					{
						// A segment whose joints are all stopped does not move: a touch of it is one it already had.
						if (!bStopped[Segment])
						{
							Hit = Touches(Segment, Trial) ? Segment : INDEX_NONE;
						}
					}
					if (Hit == INDEX_NONE)
					{
						FMemory::Memcpy(Joints, Trial, sizeof(Joints));
						break;
					}
					for (int32 Joint = 0; Joint <= Hit; ++Joint)
					{
						bStopped[Joint] = true;
					}
				}
			}
			OutShares[Finger][0] = Joints[0];
			OutShares[Finger][1] = Joints[1];
			OutShares[Finger][2] = Joints[2];
			continue;
		}
		// Each phase moves the joints from Segment on together, the ones before it kept where their own phase left them.
		double From = 0.0;
		for (int32 Segment = 0; Segment < 3; ++Segment)
		{
			const auto At = [&](double Share)
			{
				double Trial[3] = { Joints[0], Joints[1], Joints[2] };
				for (int32 Joint = Segment; Joint < 3; ++Joint)
				{
					Trial[Joint] = Share;
				}
				return Touches(Segment, Trial);
			};
			double Free = From;
			double Blocked = Wanted;
			if (!At(Wanted))
			{
				Free = Wanted;
			}
			else
			{
				if (At(From))
				{
					// It starts in the body: opened toward the joint's open angle until it is not (or all the way).
					Blocked = From;
					Free = 0.0;
				}
				// The furthest it closes and touches nothing, by halving: six halvings, 1/64 of the way.
				for (int32 Halving = 0; Halving < 6; ++Halving)
				{
					const double Mid = 0.5 * (Free + Blocked);
					(At(Mid) ? Blocked : Free) = Mid;
				}
			}
			for (int32 Joint = Segment; Joint < 3; ++Joint)
			{
				Joints[Joint] = Free;
			}
			From = Free;
		}
		OutShares[Finger][0] = Joints[0];
		OutShares[Finger][1] = Joints[1];
		OutShares[Finger][2] = Joints[2];
	}
}

void FSandboxHandVisual::Update(float DeltaTime, const FInputs& In, const FSandboxEffectorTuning& Tuning, const FSandboxHandGrip& Grip, UPoseableMeshComponent* HandMesh,
	TFunctionRef<FTransform()> HandTransform, bool& bGripLineHeld, const double (&GripLineShares)[5][3])
{
	// The fingers follow the grip, at most from open to a fist in mesh_close_s (a controller's grip reads 0 or 1); with mesh_wrap, while
	// the hand holds a body, each closes only as far as that body leaves it.
	const double Wanted = FMath::Clamp(static_cast<double>(In.Grip), 0.0, 1.0);
	double Goals[5][3];
	for (double (&Joints)[3] : Goals)
	{
		Joints[0] = Joints[1] = Joints[2] = Wanted;
	}
	const bool bWrap = Tuning.MeshWrap > 0.5 && In.bHolding;
	if (bWrap)
	{
		if (Tuning.MeshWrapJoints > 0.5)
		{
			if (bGripLineHeld)
			{
				// On the line the search laid the handle on: its fingers as it closed them, no further than the grip asks.
				for (int32 Finger = 0; Finger < 5; ++Finger)
				{
					for (int32 Joint = 0; Joint < 3; ++Joint)
					{
						Goals[Finger][Joint] = FMath::Min(Wanted, GripLineShares[Finger][Joint]);
					}
				}
			}
			else if (!bWrapKept && In.DrawLeftS > 0.0 && Tuning.MeshWrapSkinCm > 0.0)
			{
				// The thing still coming into the hand: the fingers half way, the search once it is there.
				for (double (&Joints)[3] : Goals)
				{
					Joints[0] = Joints[1] = Joints[2] = FMath::Min(Wanted, DrawCurlShare);
				}
			}
			else if (!bWrapKept)
			{
				Grip.WrapJoints(In.HeldBody, HandMesh, Wanted, Goals);
				if (In.DrawLeftS <= 0.0 && Wanted >= 1.0)
				{
					FMemory::Memcpy(WrapKept, Goals, sizeof(WrapKept));
					bWrapKept = true;
				}
			}
			else
			{
				FMemory::Memcpy(Goals, WrapKept, sizeof(WrapKept));
			}
		}
		else
		{
			double Shares[5];
			Grip.WrapShares(In.HeldBody, HandMesh, Wanted, Shares);
			for (int32 Finger = 0; Finger < 5; ++Finger)
			{
				Goals[Finger][0] = Goals[Finger][1] = Goals[Finger][2] = Shares[Finger];
			}
		}
		if (!bWrapTold && In.DrawLeftS <= 0.0)
		{
			bWrapTold = true;
			FString Joints;
			for (const double (&Each)[3] : Goals)
			{
				Joints += FString::Printf(TEXT(" %.2f/%.2f/%.2f"), Each[0], Each[1], Each[2]);
			}
			// Where the fist's handle line lies in the world, for a camera along it (a log line; it reads only).
			FString Line;
			const FBodyInstance* HeldBody = In.HeldBody;
			if (HeldBody && HeldBody->IsValidBodyInstance())
			{
				const FTransform Thing = HeldBody->GetUnrealWorldTransform();
				Line = FString::Printf(TEXT("; the thing at %s, its x along %s, the hand's palm toward %s"), *Thing.GetLocation().ToCompactString(),
					*Thing.GetRotation().GetAxisX().ToCompactString(), *HandTransform().TransformVectorNoScale(Grip.HandMeshOnHand.TransformVectorNoScale(Grip.HandRig.GetPalmNormal())).ToCompactString());
			}
			UE_LOG(LogSandbox, Display, TEXT("Effector %s: holds %s, its fingers close to%s of a fist (the thumb first, each from its base joint)%s"), *Grip.Id.ToString(),
				*In.HeldBone.ToString(), *Joints, *Line);
		}
	}
	else
	{
		bWrapTold = false;
		bWrapKept = false;
		bGripLineHeld = false;
	}
	// Posed every frame, still or not: angles tuned at run time show at once (a few dozen transforms a hand).
	for (int32 Finger = 0; Finger < 5; ++Finger)
	{
		for (int32 Joint = 0; Joint < 3; ++Joint)
		{
			double& Curl = FingerCurls[Finger][Joint];
			if (Curl < 0.0 || Tuning.MeshCloseS <= 0.0)
			{
				Curl = Goals[Finger][Joint];
			}
			else
			{
				const double Step = DeltaTime / Tuning.MeshCloseS;
				Curl += FMath::Clamp(Goals[Finger][Joint] - Curl, -Step, Step);
			}
		}
	}
	{
		const double OutGoal = bGripLineHeld ? Tuning.GrabGripThumbOutDeg : 0.0;
		const double OutStep = Tuning.MeshCloseS > 0.0 ? FMath::Abs(Tuning.GrabGripThumbOutDeg) * DeltaTime / Tuning.MeshCloseS : 1.0e9;
		ThumbOutNowDeg += FMath::Clamp(OutGoal - ThumbOutNowDeg, -OutStep, OutStep);
	}
	TArray<FTransform> Local;
	Grip.HandRig.Pose(Grip.CurlsAtJoints(FingerCurls, ThumbOutNowDeg), Local);
	if (HandMesh->BoneSpaceTransforms.Num() == Local.Num())
	{
		HandMesh->BoneSpaceTransforms = MoveTemp(Local);
		HandMesh->MarkRefreshTransformDirty();
	}}
