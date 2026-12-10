#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"

/**
 * R5, C37 (behaviour.face_hold; FR-55): a hand held to the face after a moderate blow to it, by the palm with L3 (behaviour.palm_hold),
 * and the trunk bent a little while it is there (decision 501, behaviour.face_hold_stoop). The blow arms it where the controller feels
 * it; a blow that doubles the body over takes it back. Made always: its state is read by every user of the arms, the switch's value
 * decides inside, as before.
 */
class FSandboxFaceHold final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("behaviour.face_hold"); }
	virtual bool IsActive() const override { return DueS >= 0.0 || HandSide >= 0 || StoopShare > 0.0; }
	/** The hold's start when due, its palm or hand kept on the head, and its end. */
	virtual void Tick(double DeltaTime) override;
	/** Decision 501: the stoop's share eased in while the hand is on the face of a body that stands, out otherwise. */
	void TickStoop(double DeltaTime);

	/** Which hand holds the face (-1 none). */
	int32 Hand() const { return HandSide; }

	/**
	 * AQ-14: the hand that holds a struck face: the side the blow came from when its level way crosses the trunk by at least
	 * behaviour.palm_side_share (Across, + to the right); else, from ahead or behind, the hand whose shoulder is nearer the place
	 * (squared distances; the right without both shoulders). 0 left, 1 right.
	 */
	static int32 PalmSideOf(double Across, double SideShare, bool bShoulders, double LeftDistSq, double RightDistSq)
	{
		if (FMath::Abs(Across) >= SideShare)
		{
			return Across > 0.0 ? 1 : 0;
		}
		return bShoulders && LeftDistSq + 1.0 < RightDistSq ? 0 : 1;
	}

private:
	/** When it is due (-1 none), the way the blow came from (level and unit in the world as it landed; zero for none), its size. */
	double DueS = -1.0;
	FVector FromWay = FVector::ZeroVector;
	double HitNs = 0.0;
	/** Which hand (-1 none), until when, whether placed and where its point was last (the counts are BehaviourView's). */
	int32 HandSide = -1;
	double UntilS = -1.0;
	bool bPlaced = false;
	FVector PointCm = FVector::ZeroVector;
	/** What a hold by the palm took at the hit: which hand (-1 none), the place on the head and the way out of it, in the head's frame, and whether from behind. */
	int32 PalmSide = -1;
	bool bBehind = false;
	FVector PointLocal = FVector::ZeroVector;
	FVector OutLocal = FVector::ZeroVector;
	/** Decision 501: how far in the stoop is, 0 to 1. */
	double StoopShare = 0.0;
};
