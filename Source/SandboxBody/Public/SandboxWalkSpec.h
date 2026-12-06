#pragma once

#include "CoreMinimal.h"

/** Where a walk's start may be left for a recorded stop: the start's own time, the stop and the time in the stop it goes on from. */
struct FSandboxWalkJoin
{
	double LeaveS = 0.0;
	FString Stop;
	double FromS = 0.0;
	/** The stop's own time from which it only stands: its pelvis where it ends, both feet down for good. */
	double StandsS = 0.0;
};

/** One way a pulled body walks (Specs/pull_walks.json): the recorded start that leads it and where that start may be left for a stop. */
struct FSandboxWalkWay
{
	FString Name;
	/** The way's angle from the body's facing, degrees, positive toward the body's left. */
	double AngleDeg = 0.0;
	FString Start;
	/** How fast the start carries the pelvis along the way once it walks, at its own pace, m/s. */
	double SpeedMps = 0.0;
	/** By the time the start is left, earliest first. */
	TArray<FSandboxWalkJoin> Joins;
	/**
	 * Decision 434 (balance.pull_walk_turn): a turned walk, whose start walks straight ahead and is laid turning from the body's facing to
	 * the way at AngleDeg; it stands for the way of the same angle that is not turned, and is never the nearest way itself.
	 */
	bool bTurn = false;
};

/**
 * R4, the legs that follow a pull (balance.pull_walk): the recorded walks a pulled body is led through, one a way, as
 * Specs/pull_walks.json lists them. Pure data and arithmetic.
 */
struct SANDBOXBODY_API FSandboxWalkSpec
{
	/** The clips' folder; a clip's name may end in the motion library's mark of a mirror image. */
	FString Folder;
	TArray<FSandboxWalkWay> Ways;

	/** False with a reason for a list that is not exactly as Specs/README.md says. */
	static bool Parse(const FString& Text, FSandboxWalkSpec& Out, FString& OutError);
	static bool Read(const FString& File, FSandboxWalkSpec& Out, FString& OutError);

	/** A clip of the list as a path the controller reads. */
	FString ClipPath(const FString& Name) const;
	/**
	 * The way that is not turned nearest to an angle from the body's facing (degrees, positive to the left), and how far the angle is from that way's own,
	 * signed the same and within half a turn; INDEX_NONE without ways.
	 */
	int32 NearestWay(double AngleDeg, double& OutOffDeg) const;
	/** The turned walk (bTurn) that stands for a way that is not turned: the one with its angle, within a degree; INDEX_NONE without. */
	int32 TurnedWay(int32 WayIndex) const;
	/** The first join of a way whose start is left at TimeS or later, the last one when none is; INDEX_NONE without joins. */
	static int32 NextJoin(const FSandboxWalkWay& Way, double TimeS);
};
