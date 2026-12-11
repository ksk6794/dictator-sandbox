#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyTuning.h"

class USandboxBodyController;
struct FSandboxStateTransition;

/**
 * Who may read a behaviour's own state: the controller, and the parts its code was moved into (the controller's audit, point 9), which
 * do what the controller did. A behaviour that keeps its state to itself names them in its class.
 */
#define SANDBOX_BODY_FRIENDS \
	friend class USandboxBodyController; \
	friend class FSandboxBodyFeel; \
	friend class FSandboxBodyClips; \
	friend class FSandboxBodyMuscles; \
	friend class FSandboxBodyPose; \
	friend class FSandboxBodyStateFlow; \
	friend class FSandboxBodyPalms; \
	friend class FSandboxBodyFeet; \
	friend class FSandboxBodySupport; \
	friend class FSandboxBodyGaze; \
	friend class FSandboxBodyLimbs; \
	friend class FSandboxBodySetup;

/** A pose a behaviour asks to be laid over the body's target, by a share (AQ-11; the arbiters of AQ-12 decide between them). */
struct FSandboxPoseAsk
{
	const FSandboxPose* Pose = nullptr;
	double Share = 0.0;
};

/**
 * One of the body's behaviours as an object of its own (AQ-11, `docs/architecture-audit.md`): its own state, what it does each tick
 * and on each change of state, and whether it has anything to do. The controller holds them in a list in the order its tick ran them
 * in and calls each where its update was; a behaviour reads the body through the controller (the tick's frame, the tuning, the state)
 * and another behaviour only through that one's functions, never its members.
 *
 * A behaviour whose switch is 0 at Start is not made; the controller makes it when its switch changes (MakeBehaviours).
 */
class SANDBOXBODY_API FSandboxBodyBehaviour
{
public:
	explicit FSandboxBodyBehaviour(USandboxBodyController& InBody) : Body(InBody) {}
	virtual ~FSandboxBodyBehaviour() = default;
	FSandboxBodyBehaviour(const FSandboxBodyBehaviour&) = delete;
	FSandboxBodyBehaviour& operator=(const FSandboxBodyBehaviour&) = delete;

	/** The behaviour's name, as its switch's group names it. */
	virtual const TCHAR* Name() const = 0;
	/** Whether it has anything to do this tick: its switch on, or something of it still on the body. */
	virtual bool IsActive() const = 0;
	/** Its tick, where the controller's tick ran its update. */
	virtual void Tick(double DeltaTime) {}
	/** The body changed its state: what the behaviour does on the transition (EnterState's steps). */
	virtual void Entered(const FSandboxStateTransition& Transition) {}
	/**
	 * AQ-12, the strength's layers: a muscle's values of its group (stiffness, damping, cap), which a behaviour that holds the muscle
	 * with muscles of its own lays its values over, by its share. The controller runs the layers in a fixed order (ShapeLayers): two
	 * of them on one muscle are blended one after the other.
	 */
	virtual void ShapeMuscle(ESandboxMuscleGroup Group, FName ChildBone, FSandboxMuscleTuning& Values) const {}
	/** AQ-12: how much stronger or softer the behaviour makes a muscle, a factor of the strength's product (1: as it is). */
	virtual double StrengthScale(FName ChildBone) const { return 1.0; }

protected:
	USandboxBodyController& Body;
};
