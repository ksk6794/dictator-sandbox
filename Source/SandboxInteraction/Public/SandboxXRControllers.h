#pragma once

#include "CoreMinimal.h"
#include "SandboxTrackedTargetSource.h"

class APlayerController;
class UInputAction;
class UInputMappingContext;

/**
 * AQ-18 (tools.headset.xr_actions): the controllers' input as actions, made here in code, one set for each hand: the grip and the trigger
 * (0 to 1), the thumbstick (x to the right, y forward) and the two face buttons. Each action is mapped to the keys of every controller
 * profile the keys were read from before (Touch, as the PS VR2 controllers answer; Index; Vive's and Windows Mixed Reality's grip buttons),
 * and the mapping is handed to the headset's OpenXR runtime before its session begins, so the runtime binds the actions (its binding page
 * lists them) and the engine puts their values into them. A made-up headset puts its values into the same actions (Feed). Made once a
 * process and kept for its life.
 */
class SANDBOXINTERACTION_API FSandboxXRActions
{
public:
	static FSandboxXRActions& Get();

	/**
	 * Hands the mapping to the XR system's input, once a process. False, with the reason in the log, if there is no XR input to take it
	 * or the runtime's actions were bound already (its session began before): the keys are read then, as before.
	 */
	bool AttachToHeadset();
	/** Puts the mapping on the player's input, so that the actions the runtime binds are active for that player and take values. */
	void AddToPlayer(const APlayerController* Player) const;
	/** The grip, trigger, stick and buttons of one hand as the player's actions have them now; the pose is left as it is. */
	void Read(const APlayerController* Player, bool bLeft, FSandboxControllerState& InOut);
	/** A made-up headset's values of one hand put into the actions, as the runtime puts a real one's: they are read in the next frame. */
	void Feed(const APlayerController* Player, bool bLeft, const FSandboxControllerState& State) const;
	/** Every action that has had a value off its rest, with how many reads found one, for the log; "none" if none has. */
	FString DescribeSeen() const;

private:
	FSandboxXRActions();
	struct FHand
	{
		UInputAction* Grip = nullptr;
		UInputAction* Trigger = nullptr;
		UInputAction* Stick = nullptr;
		UInputAction* First = nullptr;
		UInputAction* Second = nullptr;
	};
	UInputMappingContext* Context = nullptr;
	FHand Hands[2];
	TMap<FName, int32> FramesSeen;
	bool bAttachTried = false;
	bool bAttached = false;
};

/**
 * Where the headset's controllers are, asked of the engine's XR system (OpenXR, whatever runtime is behind
 * it). This file and its .cpp are the only code of the project that knows a headset exists on the player's
 * side: everything else sees an ISandboxControllerTracker.
 *
 * The pose is the runtime's grip pose with the linear and angular velocity the runtime tracks, for the time
 * the frame will be shown at. The squeeze comes from the controller's grip axis as the player's input has it
 * (the engine turns OpenXR's squeeze into keys named after the controller profiles); a profile with a grip
 * button and no axis reads 0 or 1.
 */
class SANDBOXINTERACTION_API FSandboxXRControllers : public ISandboxControllerTracker
{
public:
	/** True when the process shows the world in a headset: an XR system is there and stereo is on. */
	static bool IsHeadsetOn();

	/** Puts the tracking origin on the floor, so that the pawn's origin is the floor under the middle of the play space. */
	void Start();

	/** Whose input the squeeze is read from. Without one the squeeze reads 0. */
	void SetPlayer(APlayerController* InPlayer) { Player = InPlayer; }

	/** AQ-18: the grip, trigger, stick and buttons read from the actions (FSandboxXRActions) and not from the keys. */
	void UseActions(bool bInUseActions) { bUseActions = bInUseActions; }

	virtual bool GetController(FName Effector, FSandboxControllerState& OutState) const override;

	/** The headset's pose in tracking space, as the XR system has it for this frame. */
	virtual bool GetHead(FVector& OutLocation, FQuat& OutRotation) const override;

	/**
	 * Makes one controller vibrate at this strength, 0 to 1 (0 stops it), through the player's haptics. The
	 * engine makes a vibration last one frame, so a vibration that is to go on is asked for in every frame.
	 */
	void Buzz(bool bLeft, float Amplitude) const;

	/**
	 * How strongly a controller vibrates for the force its hand is pressing or striking with: in proportion,
	 * full strength at FullForceN and beyond.
	 */
	static float HapticAmplitude(double ContactForceN, double FullForceN);

	/** The XR system's name and version, for the log. */
	static FString DescribeSystem();

	/**
	 * Every key of a hand-held controller, of whatever profile, that has ever been down or off its rest in the
	 * player's input, by the engine's key names; "none" if none has. It tells a button that was not pressed
	 * from one that did not arrive, and names the profile the runtime answers under. Looked for only with the console variable
	 * sandbox.XR.KeyScan at 1 (AQ-7).
	 */
	FString DescribeKeysSeen() const;

private:
	float ReadSqueeze(bool bLeft) const;
	/** The thumbstick of every profile is asked, as the grip is, and the one tilted most counts. */
	FVector2D ReadStick(bool bLeft) const;
	/** The face buttons of every profile that has them (Touch, Index), as the grip is: down if any profile's is down. */
	void ReadButtons(bool bLeft, bool& bOutFirst, bool& bOutSecond) const;

	TWeakObjectPtr<APlayerController> Player;
	bool bUseActions = false;
	/** Filled as the keys are read, which is a question and changes nothing else. */
	mutable TArray<FName> KeysSeen;
	mutable TArray<FKey> ControllerKeys;
};

/**
 * AQ-18: a made-up headset's poses with its input read back from the player's actions, which the made-up headset fed
 * (FSandboxXRActions::Feed): its grip, stick and buttons take the way a runtime's do.
 */
class SANDBOXINTERACTION_API FSandboxActionInputTracker : public ISandboxControllerTracker
{
public:
	explicit FSandboxActionInputTracker(TSharedRef<ISandboxControllerTracker> InPoses) : Poses(MoveTemp(InPoses)) {}
	void SetPlayer(APlayerController* InPlayer) { Player = InPlayer; }
	virtual bool GetController(FName Effector, FSandboxControllerState& OutState) const override;
	virtual bool GetHead(FVector& OutLocation, FQuat& OutRotation) const override { return Poses->GetHead(OutLocation, OutRotation); }

private:
	TSharedRef<ISandboxControllerTracker> Poses;
	TWeakObjectPtr<APlayerController> Player;
};
