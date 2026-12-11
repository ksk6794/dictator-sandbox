#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyController.h"
#include "SandboxBodyBehaviour.h"

/**
 * The gaze (the controller's audit, point 9): the viewers measured and the nearest, the looks the behaviours ask for and the one the
 * arbiter gives, the goal and the neck's turn toward it step by step, and the point the face looks at. The controller's NearestViewerCm
 * and GetLookPoint forward to it.
 */
class FSandboxBodyGaze final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("body.gaze"); }
	virtual bool IsActive() const override { return true; }

	double NearestViewerCm() const;
	void MeasureViewer();
	void UpdateGaze(double DeltaTime, const FVector& Facing);
	/**
	 * A user asks for the gaze toward a point, its goal clamped to the gaze's bounds, let past them by decision 435's peek (the look at
	 * a blow, the watch of the lying body, the look about, the look at a hand that holds). The goal is worked out when asked.
	 */
	void AskGazeToward(ESandboxGazeUser User, const FVector& PointCm);
	/** The gaze stepped once, toward the goal of whoever has it this tick, or back to rest when nobody asked (AQ-12). */
	void ResolveGaze(double DeltaTime);
	bool GetLookPoint(double MaxViewerCm, FVector& OutCm, FName& OutWhat) const;
	/** The way to a point as the gaze's goal: yaw and pitch of the neck seen from the chest's reference pose, not bounded (the caller clamps). */
	void GazeGoalToward(const FVector& PointCm, double& OutYawDeg, double& OutPitchDeg) const;
	/** The viewer's head nearest the body within MaxCm over the floor, if any. */
	bool NearestViewer(double MaxCm, FVector& OutCm) const;
	/** Moves the gaze's turn toward a goal at its limited speed and acceleration. */
	void StepGaze(double DeltaTime, double GoalYawDeg, double GoalPitchDeg);
	/** Whether a look toward a blow may be made now: upright, or (life.rise_hit) getting up. */
	bool CanLookAtBlow() const;

private:
	double ViewerSeriesNextS = 0.0;
	FName GazeOn;
	double GazeOnSinceS = 0.0;
	double GazeYawRateDps = 0.0;
	double GazePitchRateDps = 0.0;
	/** The point the neck was last turned toward and when (below 0: never): kept for GetLookPoint, read by nothing of the body. */
	FVector GazePointCm = FVector::ZeroVector;
	double GazePointAtS = -1.0;
};
