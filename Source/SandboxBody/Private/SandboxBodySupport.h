#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyController.h"
#include "SandboxBodyBehaviour.h"

/**
 * The support and the balance (the controller's audit, point 9): the balance measured on the feet, the margin a decision is made on and
 * the frame of the support, the assist's goal, targets, anchors that follow the feet, carry and load, the sign of a fall and the view of
 * the controls. The controller's MeasureBalance and GetControlView forward to it.
 */
class FSandboxBodySupport final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("body.support"); }
	virtual bool IsActive() const override { return true; }

	/** How far the capture point is inside the support it is judged against: the feet that stand, or the last ones that did. cm. */
	double DecisionMarginCm() const;
	/**
	 * The support's frame from the feet's anchors: the point between them, and their mean turn about the vertical since Start
	 * after the way the body faced at Start (StartFacing), so that the frame's +y is the body's forward.
	 */
	void SupportFrame(FVector& OutLocation, FQuat& OutRotation) const;
	/** The way the body faced at Start: the mesh's turn about the vertical (the mesh faces +y), taken when the assists are set up. */
	void TakeStartFacing();
	/** The body's turn about the vertical at Start after a turn since then (both about the vertical): Turn itself for a body that faced +y. */
	FQuat FacingAfter(const FQuat& Turn) const { return bTurnedAtStart ? Turn * StartFacing : Turn; }
	/** The assist's target of a body: its anchor, moved with the lean in proportion to the body's height. */
	FTransform AssistGoal(const USandboxBodyController::FAssist& Assist) const;
	void SetAssistTarget(const USandboxBodyController::FAssist& Assist);
	void CarrySupport(double DeltaTime);
	/**
	 * Moves the assist's anchors with the support. A foot that lands after ReplantAirS in the air is planted
	 * where it landed: its anchor goes there. The anchors of pelvis, chest and head are fixed in the frame of
	 * the feet's anchors, and when that frame moves they follow it over AnchorFollowS, eased, so that no
	 * target jumps. While the feet stay where they are, nothing here touches a target.
	 */
	void FollowSupport(double DeltaTime);
	void MeasureBalance(FSandboxBalanceView& OutView) const;
	void UpdateAssistLoad();
	/** L5, item 1 (fall.ready): the sign of a fall has come and the body still flinches or staggers: the fall's run goes already. */
	bool IsFallReady() const;
	/** The capture point's margin the fall's sign is read by: the support's (Balance.CaptureMarginCm), or within fall.sign_step_support_s of a step's landing the greater of it and the margin within the stance and the step's landing. cm. */
	double FallSignMarginCm() const;
	void MeasureFallSign(float DeltaTime);
	void GetControlView(FSandboxBodyControlView& OutView) const;

private:
	/** TakeStartFacing's: the mesh's turn about the vertical at Start, and whether it is turned at all (an unturned body's frame is left exactly as it was). */
	FQuat StartFacing = FQuat::Identity;
	bool bTurnedAtStart = false;
	double FallSignHeldS = 0.0;
	bool bFallSignWasUp = false;
};
