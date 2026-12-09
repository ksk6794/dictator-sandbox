// What the body is told of the world each tick, for a scenario's run and the session alike (FScenarioStage's feed, AQ-5's step 8):
// apart from the stage's building of the scene (AQ-6), so that an edit of the controller's header does not compile the scene's
// building again.
#include "ScenarioStage.h"

#include "Components/PrimitiveComponent.h"
#include "GameFramework/Actor.h"
#include "SandboxBodyController.h"
#include "SandboxEffectorComponent.h"
#include "SandboxEffectorRig.h"
#include "SandboxRagdollActor.h"
#include "SandboxTargetSource.h"

void FScenarioStage::TellBodyOfHolds(const ASandboxEffectorRig* Rig, ASandboxRagdollActor* Body)
{
	USandboxBodyController* Controller = Body ? Body->GetController() : nullptr;
	if (!Controller)
	{
		return;
	}
	TArray<FSandboxBodyHold, TInlineAllocator<2>> Holds;
	if (Rig)
	{
		for (const USandboxEffectorComponent* Effector : Rig->GetEffectors())
		{
			if (Effector && Effector->IsGrabbing() && Effector->GetGrabbedComponent() == Body->GetBodyMesh())
			{
				FSandboxBodyHold& Hold = Holds.AddDefaulted_GetRef();
				Hold.Holder = Effector->GetId();
				Hold.Bone = Effector->GetGrabbedBone();
				Hold.ForceN = Effector->GetGrabForceN();
				Hold.PullN = Effector->GetGrabPullN();
				Hold.PointCm = Effector->GetHandTransform().GetLocation();
			}
		}
	}
	// Told also when nothing is held: that is how the body learns that a hold has ended.
	if (Holds.Num() > 0 || Controller->GetHolds().Num() > 0)
	{
		Controller->TellHolds(Holds);
	}
}

void FScenarioStage::FeedBody(const ASandboxEffectorRig* Rig, ASandboxRagdollActor* Body, bool bPerception, TConstArrayView<TObjectPtr<AActor>> Things,
	const FSandboxSeen* Viewer, bool bHandsSeen)
{
	TellBodyOfHolds(Rig, Body);
	const ASandboxEffectorRig* Seen = bHandsSeen ? Rig : nullptr;
	if (bPerception || Viewer || Seen)
	{
		TellBodyWhatMoves(Seen, bPerception ? Things : TConstArrayView<TObjectPtr<AActor>>(), Body,
			Viewer ? TConstArrayView<FSandboxSeen>(Viewer, 1) : TConstArrayView<FSandboxSeen>(), /*bViewersOnly*/ !bPerception);
	}
}

void FScenarioStage::TellBodyWhatMoves(const ASandboxEffectorRig* Rig, TConstArrayView<TObjectPtr<AActor>> Props, ASandboxRagdollActor* Body,
	TConstArrayView<FSandboxSeen> Viewers, bool bViewersOnly)
{
	USandboxBodyController* Controller = Body ? Body->GetController() : nullptr;
	if (!Controller)
	{
		return;
	}
	TArray<FSandboxSeen, TInlineAllocator<8>> Seen;
	if (Rig)
	{
		for (const USandboxEffectorComponent* Effector : Rig->GetEffectors())
		{
			// A body that does not perceive is told of the player (the capsule, R10, step 1) and of the player's hands with their grips
			// (R10, step 8's rest: give_hand reaches for an open one; without perception nothing else reads them), never of the kicking foot
			// or the things.
			if (!Effector || (bViewersOnly && Effector->GetId().ToString().StartsWith(TEXT("foot"))))
			{
				continue;
			}
			FSandboxSeen& Thing = Seen.AddDefaulted_GetRef();
			Thing.Name = Effector->GetId();
			Thing.LocationCm = Effector->GetHandTransform().GetLocation();
			Thing.VelocityCmS = Effector->GetHandVelocity();
			if (Effector->GetId() == SandboxEffectors::Body)
			{
				// The player's own body is no hand coming at the body: it is the player, a viewer (R10, step 1), which N5's perception
				// does not judge.
				Thing.Kind = ESandboxSeenKind::Viewer;
			}
			else if (Effector->GetId().ToString().StartsWith(TEXT("foot")))
			{
				Thing.Kind = ESandboxSeenKind::Foot;
			}
			else
			{
				// R10, step 1: a hand with its grip as its target has it (open or a fist).
				Thing.Kind = ESandboxSeenKind::Hand;
				Thing.Grip = Effector->GetTarget().Grip;
			}
		}
	}
	Seen.Append(Viewers.GetData(), Viewers.Num());
	for (const TObjectPtr<AActor>& Prop : Props)
	{
		const UPrimitiveComponent* Box = Prop ? Cast<UPrimitiveComponent>(Prop->GetRootComponent()) : nullptr;
		if (Box)
		{
			FSandboxSeen& Thing = Seen.AddDefaulted_GetRef();
			Thing.Name = Prop->GetFName();
			Thing.Kind = ESandboxSeenKind::Thing;
			Thing.LocationCm = Box->GetComponentLocation();
			Thing.VelocityCmS = Box->GetPhysicsLinearVelocity();
			Thing.RadiusCm = Box->Bounds.SphereRadius;
		}
	}
	Controller->TellSeen(Seen);
}
