#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyController.h"
#include "SandboxBodyBehaviour.h"

/**
 * The recorded clips the body's muscles are asked to follow (the controller's audit, point 9): reading and keeping them, the pose laid over
 * the body and its chain, the lead through a clip with its pace and its end, and the get-up's choice of a clip by the motion match. The
 * controller's public clip functions forward to it; its state is the controller's still where other parts read it.
 */
class FSandboxBodyClips final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("body.clips"); }
	virtual bool IsActive() const override { return true; }

	bool SetClipPose(const FString& ClipPath, double TimeS, double Rate, FString& OutError, double LeadShare);
	/** A clip read for this body's joints, from the process's clips or read now and kept there (AQ-2). */
	TSharedPtr<const FSandboxClipPose> ProcessClip(const FString& Path, const FString& Key, bool bMirror, FString& OutError) const;
	/** The clip at a path, read if it has not been yet; OutPath is the path it is kept by. Null with a reason if it cannot be read. */
	const FSandboxClipPose* FindOrReadClip(const FString& ClipPath, FString& OutPath, FString& OutError);
	/** The get-up library's clips read into the process's at Start (AQ-2). */
	void WarmClips();
	const FSandboxClipPose* ReadClip(const FString& ClipPath, FString& OutError);
	/** Makes a clip's pose the target (SetClipPose without the rule that the body then leaves its balance alone). */
	bool HoldClip(const FString& ClipPath, double TimeS, double Rate, FString& OutError);
	void ChainClipPose(const FString& ThenPath, double LeaveS, double FromS, bool bReleaseAtEnd);
	void ReleaseClipPose();
	/**
	 * R4 after decision 248 (balance.clip_lead_yield): the lead ends at once and the body is its own: the carry's share goes to 0 in this tick,
	 * the clip's pose is let go as at a lead's end (ReleaseClipPose: the feet planted where they stand, the assist anchored there), and the
	 * body judges its balance again in this tick.
	 */
	void DropClipLead(const FString& Why);
	/** Decision 274: the foot the led clip has in the air now (moving along the floor at balance.clip_lead_plant_mps or more), or INDEX_NONE. */
	int32 ClipSwingingFoot() const;
	bool GetClipPose(FString& OutClipPath, double& OutTimeS, double& OutWeight) const;
	bool GetClipPelvis(FTransform& OutPelvis, double& OutWeight) const;
	void UpdateClipPose(double DeltaTime);
	/**
	 * Decision 247 (balance.clip_lead_trunk_upright): the turn, in the world, that takes the share of the leading clip's forward lean of the
	 * trunk away at its time now; identity without a lead or at 0.
	 */
	FQuat ClipLeadUpright() const;
	/**
	 * R4's steps every way (balance.clip_lead_lay_facing): the way the body faces, level and of length 1, in the world: the start's facing (+y of
	 * the mesh, as the character stands at Start) turned about the vertical by the feet's mean turn since Start.
	 */
	FVector BodyFacing() const;
	/** Decision 244's trial: 0 while a leading clip waits for the foot it lifts next to unload (balance.clip_lead_unload_share), else 1; moves the shift. */
	double ClipLeadPace(double DeltaTime);
	/** L6 (getup.start_order): the part a bone belongs to, by its ancestors (0 the trunk and the head, 1 an arm, 2 a leg). */
	uint8 StartPartOf(int32 MeshBoneIndex) const;
	/** How far a part's own cross has come at the clip layer's share of the whole (getup.start_arms_at, _legs_at, _part_share). */
	double StartPartOver(uint8 Part) const;
	bool ReadMotionSpec(FString& OutError);
	FSandboxMatchSettings MatchSettings() const;
	bool BuildMotionLibrary(FString& OutError);
	void MatchBody(FSandboxMatchBody& OutBody) const;
	/** What the pelvis lies on now: the height of the first thing a sweep down from it meets, the character left out; false if none. Read only. */
	bool SurfaceUnderPelvis(double& OutZ) const;
	/** The fit to the floor at the clip's time (getup.fit_floor; the library's FitCm between keys), cm; 0 without a variant. */
	double FitAtCm(double TimeS) const;
	/** getup.fit_free_z: for each body of the carry, what is left of its vertical spring (0 for a body the clip has on its floor that touched the world). */
	void FreeVerticals(TArray<double>& OutShares) const;
	bool ChooseByMatch(FString& OutKey, double& OutTimeS, FTransform& OutFrame, FSandboxGetUpStart& InOutStart, FString& OutError);
	/** How far the clip, laid at Frame from TimeS, stands from the body as it lies (FSandboxGetUpStart's measures). Read only. */
	void MeasureStart(const FSandboxClipPose& Clip, double TimeS, const FTransform& Frame, FSandboxGetUpStart& InOutStart);

private:
	/**
	 * R2, step 8: the motion library's list (text), the library itself (at the first get-up), the matcher's weights, the body as the matcher sees it, and its choice: a clip's key, the time to start
	 * at and the clip's root in the world. False with a reason.
	 */
	FSandboxMotionSpec MotionSpec;
	bool bMotionSpecTried = false;
	bool bMotionSpecRead = false;
	bool bMotionLibraryFailed = false;
	FString MotionLibraryError;
};
