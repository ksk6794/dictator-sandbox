#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"
#include "SandboxBodyController.h"

/**
 * N5 (perception.*, on in a session with -Perception): what the body sees of the hands, the foot and the things (TellSeen), a threat
 * among them, the anticipation of a blow seen coming and the guard an arm raises against it, whole or graded. The gaze is the
 * controller's (AQ-12's arbiter), as are the guard's side and its second arm, which the holds and the covers read. Made always:
 * the pose reads its anticipation.
 */
class FSandboxPerception final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("perception"); }
	virtual bool IsActive() const override { return !GuardOn.IsNone() || AnticipateWeight > 0.0; }
	virtual void Tick(double DeltaTime) override {}

private:
	void Update(double DeltaTime);
	void TickAnticipation(double DeltaTime);
	void TickGuard();
	/**
	 * Decision 203 (perception.guard_graded): both arms by the nearest fist's gap to the face, ready before the chest and then before the
	 * face; every tick while it is on or an arm is still raised. Whether an arm is free for it (nothing else holds or places it).
	 */
	void TickGradedGuard(double DeltaTime);

	/** Anticipation (N5 step 4): when it is due, from when to when it holds, how much of its pose is on, and the hit that followed. */
	double AnticipateDueS = -1.0;
	double AnticipateFromS = -1.0;
	/** Until when its pose holds; and the flinch's own pose weight this tick, which the anticipation's is not laid on top of. */
	double AnticipatePoseUntilS = -1.0;
	double AnticipateUntilS = -1.0;
	double AnticipateWeight = 0.0;
	bool bAnticipationJudged = true;
	double GuardUntilS = -1.0;
	FName GuardWantedOn;
	int32 GuardWantedSide = -1;
	FVector GuardTowardCm = FVector::ZeroVector;
	FName GuardOn;
	FVector GuardPointCm = FVector::ZeroVector;
	/** Whether the guard's hand has been placed yet; and the hand a fall's reach leaves to the guard's release for that whole fall. */
	bool bGuardPlaced = false;
};
