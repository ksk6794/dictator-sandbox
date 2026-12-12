// The controller's part of a run's result, "control": a function a section.

#include "ScenarioRunnerSubsystem.h"
#include "ScenarioRunnerShared.h"

#include "ScenarioTrackers.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PBDRigidsSolver.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/ConstraintInstance.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "SandboxBodyController.h"
#include "SandboxJson.h"
#include "SandboxParamStore.h"
#include "SandboxRagdollActor.h"
#include "PhysicsEngine/BodySetup.h"

using namespace ScenarioRunnerLocal;

void UScenarioRunnerSubsystem::WriteControlJson(const FFinishState& S, const TSharedRef<FJsonObject>& Root)
{
	const auto& Controller = S.Controller;
	const TSharedRef<FJsonObject> ControlJson = MakeShared<FJsonObject>();
	ControlJson->SetStringField(TEXT("mode"), Controller ? TEXT("active") : TEXT("passive"));
	if (Controller)
	{
		ControlJson->SetNumberField(TEXT("muscles"), Controller->GetMuscleCount());
		ControlJson->SetNumberField(TEXT("assist_controls"), Controller->GetAssistCount());
		WriteStepsJson(S, ControlJson);
		WritePoseJson(S, ControlJson);
		WritePerceptionJson(S, ControlJson);
		WriteBehaviourJson(S, ControlJson);
		WriteGetUpJson(S, ControlJson);
		// What the world gave the body: the old assist and the carry, by state, by body while getting up, by direction (decision 15).
		ControlJson->SetObjectField(TEXT("authority"), AuthorityTally.ToJson());
		WriteLibraryJson(S, ControlJson);
		WriteTuningJson(S, ControlJson);
		WriteBalanceJson(S, ControlJson);
		WriteFallJson(S, ControlJson);
		Natural.WriteControl(*ControlJson);
		WriteContactsJson(S, ControlJson);
	}
	Root->SetObjectField(TEXT("control"), ControlJson);
}

void UScenarioRunnerSubsystem::WriteStepsJson(const FFinishState& S, const TSharedRef<FJsonObject>& ControlJson)
{
	const auto& Mesh = S.Mesh;
	const auto& Controller = S.Controller;
	// Estimated load of the balance assist after the settle time: commanded force over body weight,
	// and commanded torque over weight times centre-of-mass height.
	Trackers->Assist.WriteLoad(*ControlJson);

	// Steps: a foot that left the floor and stood again elsewhere, while the body was upright.
	Trackers->Feet.WriteSteps(*ControlJson);

	// The controller's own recovery steps: what it planned and where the foot came down. (The steps above
	// are measured from outside, by the feet the floor touches.)
	{
		const auto Vector2 = [](double X, double Y)
		{
			TArray<TSharedPtr<FJsonValue>> Values{ MakeShared<FJsonValueNumber>(X), MakeShared<FJsonValueNumber>(Y) };
			return Values;
		};
		TArray<TSharedPtr<FJsonValue>> RecoveryJson;
		int32 RegroupSteps = 0;
		int32 FollowSteps = 0;
		int32 ChosenSteps = 0;
		int32 LedSteps = 0;
		for (const FSandboxStepRecord& Record : Controller->GetStepLog())
		{
			const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
			Entry->SetStringField(TEXT("foot"), Record.Foot.ToString());
			Entry->SetNumberField(TEXT("number"), Record.Number);
			Entry->SetNumberField(TEXT("start_t"), Record.StartS);
			Entry->SetField(TEXT("land_t"), Record.LandS >= 0.0 ? Number(Record.LandS) : Null());
			Entry->SetNumberField(TEXT("planned_length_cm"), FVector::Dist2D(Record.Target, Record.From));
			Entry->SetNumberField(TEXT("landed_length_cm"), Record.LandS >= 0.0 ? FVector::Dist2D(Record.Landed, Record.From) : 0.0);
			Entry->SetNumberField(TEXT("landing_error_cm"), Record.LandS >= 0.0 ? FVector::Dist2D(Record.Landed, Record.Target) : 0.0);
			Entry->SetArrayField(TEXT("target_cm"), Vector2(Record.Target.X - Spec.SpawnLocationCm.X, Record.Target.Y - Spec.SpawnLocationCm.Y));
			Entry->SetArrayField(TEXT("capture_point_cm"), Vector2(Record.CapturePoint.X - Spec.SpawnLocationCm.X, Record.CapturePoint.Y - Spec.SpawnLocationCm.Y));
			Entry->SetArrayField(TEXT("capture_at_landing_cm"), Vector2(Record.CaptureAtLanding.X - Spec.SpawnLocationCm.X, Record.CaptureAtLanding.Y - Spec.SpawnLocationCm.Y));
		Entry->SetNumberField(TEXT("planned_margin_cm"), Record.PlannedMarginCm);
		Entry->SetArrayField(TEXT("capture_at_touch_cm"), Vector2(Record.CaptureAtTouch.X - Spec.SpawnLocationCm.X, Record.CaptureAtTouch.Y - Spec.SpawnLocationCm.Y));
		Entry->SetNumberField(TEXT("margin_at_touch_cm"), Record.MarginAtTouchCm);
			Entry->SetBoolField(TEXT("reach_limited"), Record.bReachLimited);
			Entry->SetBoolField(TEXT("width_limited"), Record.bWidthLimited);
			Entry->SetStringField(TEXT("cross"), Record.Cross > 0 ? TEXT("front") : Record.Cross < 0 ? TEXT("behind") : TEXT("none"));
			Entry->SetStringField(TEXT("pass"), Record.Pass > 0 ? TEXT("front") : Record.Pass < 0 ? TEXT("behind") : TEXT("none"));
			Entry->SetBoolField(TEXT("touched"), Record.bTouched);
			Entry->SetBoolField(TEXT("regroup"), Record.bRegroup);
			Entry->SetBoolField(TEXT("follow"), Record.bFollow);
			Entry->SetBoolField(TEXT("chosen"), Record.bChosen);
			Entry->SetBoolField(TEXT("led"), Record.bLed);
			LedSteps += Record.bLed ? 1 : 0;
			FollowSteps += Record.bFollow ? 1 : 0;
			ChosenSteps += Record.bChosen ? 1 : 0;
			RegroupSteps += Record.bRegroup ? 1 : 0;
			RecoveryJson.Add(MakeShared<FJsonValueObject>(Entry));
		}
		ControlJson->SetArrayField(TEXT("recovery_steps"), RecoveryJson);
		ControlJson->SetNumberField(TEXT("recovery_step_count"), Controller->GetStepLog().Num());
		// Steps that only brought the feet back to their stance after the body had its balance again.
		ControlJson->SetNumberField(TEXT("regroup_step_count"), RegroupSteps);
		// How far the feet stand from their stance at the end of the run.
		ControlJson->SetNumberField(TEXT("stance_error_cm"), Controller->GetStanceErrorCm());
		// L2 (C45, C46), read only: the steps that followed a step and the chosen ones; where the feet and the pelvis ended
		// against where they stood at first (the world's x and y, cm); the feet's distance apart and fore and aft in the
		// support's frame beside the stance's; the last step's landing; the knee that carried the body.
		ControlJson->SetNumberField(TEXT("follow_step_count"), FollowSteps);
		ControlJson->SetNumberField(TEXT("chosen_step_count"), ChosenSteps);
		// R4 (balance.led_*): the chosen steps a pull that led the body asked for.
		ControlJson->SetNumberField(TEXT("led_step_count"), LedSteps);
		const TSharedRef<FJsonObject> StanceJson = MakeShared<FJsonObject>();
		FVector2D FeetTravel, FeetNow, FeetStance;
		if (Trackers->Feet.TravelCm(Controller, Mesh, FeetTravel) && Controller->GetFeetOffsetsCm(FeetNow, FeetStance))
		{
			StanceJson->SetArrayField(TEXT("feet_travel_xy_cm"), Vector2(FeetTravel.X, FeetTravel.Y));
			StanceJson->SetNumberField(TEXT("feet_travel_cm"), FeetTravel.Size());
			const FBodyInstance* Pelvis = Ragdoll->GetBodyMesh()->GetBodyInstance(Controller->GetTuning().Rig.Pelvis);
			if (Pelvis && Pelvis->IsValidBodyInstance())
			{
				const FVector Travel = Pelvis->GetUnrealWorldTransform().GetLocation() - PelvisStartCm;
				StanceJson->SetArrayField(TEXT("pelvis_travel_xy_cm"), Vector2(Travel.X, Travel.Y));
				StanceJson->SetNumberField(TEXT("pelvis_travel_cm"), Travel.Size2D());
			}
			StanceJson->SetNumberField(TEXT("feet_apart_cm"), FMath::Abs(FeetNow.X));
			StanceJson->SetNumberField(TEXT("feet_apart_stance_cm"), FMath::Abs(FeetStance.X));
			StanceJson->SetNumberField(TEXT("feet_apart_error_cm"), FMath::Abs(FMath::Abs(FeetNow.X) - FMath::Abs(FeetStance.X)));
			StanceJson->SetNumberField(TEXT("feet_fore_aft_cm"), FeetNow.Y - FeetStance.Y);
		}
		double LastLandS = -1.0;
		for (const FSandboxStepRecord& Record : Controller->GetStepLog())
		{
			LastLandS = FMath::Max(LastLandS, Record.LandS);
		}
		StanceJson->SetField(TEXT("last_step_land_t"), LastLandS >= 0.0 ? Number(LastLandS) : Null());
		Trackers->Feet.WriteStance(*StanceJson);
		ControlJson->SetObjectField(TEXT("stance"), StanceJson);
	}
}

void UScenarioRunnerSubsystem::WritePoseJson(const FFinishState& S, const TSharedRef<FJsonObject>& ControlJson)
{
	const TSharedRef<FJsonObject> PoseJson = MakeShared<FJsonObject>();
	PoseJson->SetNumberField(TEXT("target_offset_max_deg"), PoseOffsetMaxDeg);
	PoseJson->SetStringField(TEXT("target_offset_joint"), PoseOffsetJoint.IsNone() ? FString() : PoseOffsetJoint.ToString());
	PoseJson->SetNumberField(TEXT("error_mean_deg"), PoseErrorFrames > 0 ? PoseErrorSumDeg / PoseErrorFrames : 0.0);
	PoseJson->SetNumberField(TEXT("error_mean_max_deg"), PoseErrorMeanMaxDeg);
	PoseJson->SetNumberField(TEXT("error_worst_deg"), PoseErrorWorstDeg);
	PoseJson->SetStringField(TEXT("error_worst_joint"), PoseErrorWorstJoint.IsNone() ? FString() : PoseErrorWorstJoint.ToString());
	PoseJson->SetNumberField(TEXT("frames"), PoseErrorFrames);
	// While staggering (R4, read only): every driven joint's mean and largest error from its target, the largest first.
	{
		TArray<FName> Joints;
		StaggerErrorWorstDeg.GetKeys(Joints);
		Joints.Sort([this](const FName& A, const FName& B) { return StaggerErrorWorstDeg[A] > StaggerErrorWorstDeg[B]; });
		TArray<TSharedPtr<FJsonValue>> StaggerJson;
		for (const FName& Joint : Joints)
		{
			const TSharedRef<FJsonObject> One = MakeShared<FJsonObject>();
			One->SetStringField(TEXT("joint"), Joint.ToString());
			One->SetNumberField(TEXT("worst_deg"), StaggerErrorWorstDeg[Joint]);
			One->SetNumberField(TEXT("mean_deg"), StaggerErrorFrames > 0 ? StaggerErrorSumDeg.FindRef(Joint) / StaggerErrorFrames : 0.0);
			StaggerJson.Add(MakeShared<FJsonValueObject>(One));
		}
		PoseJson->SetArrayField(TEXT("stagger_errors"), StaggerJson);
		PoseJson->SetNumberField(TEXT("stagger_frames"), StaggerErrorFrames);
	}
	Natural.WritePose(*PoseJson);
	ControlJson->SetObjectField(TEXT("pose"), PoseJson);

	// Feet the target pose was asked to place, and how far each is from its point at the end.
	TArray<TSharedPtr<FJsonValue>> FeetJson;
	for (const FFootTarget& Placed : FootTargets)
	{
		const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetStringField(TEXT("bone"), Placed.Body.ToString());
		TArray<TSharedPtr<FJsonValue>> Offset;
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			Offset.Add(MakeShared<FJsonValueNumber>(Placed.OffsetCm[Axis]));
		}
		Entry->SetArrayField(TEXT("offset_cm"), Offset);
		Entry->SetNumberField(TEXT("weight"), Placed.Weight);
		Entry->SetNumberField(TEXT("final_error_cm"), FootTargetErrorCm(Placed));
		FeetJson.Add(MakeShared<FJsonValueObject>(Entry));
	}
	ControlJson->SetArrayField(TEXT("foot_targets"), FeetJson);
}

void UScenarioRunnerSubsystem::WritePerceptionJson(const FFinishState& S, const TSharedRef<FJsonObject>& ControlJson)
{
	const auto& Controller = S.Controller;
	// What the body made of what moved near it (N5), when the scenario asked it to look.
	if (Spec.bPerception)
	{
		const FSandboxPerceptionView& Perceived = Controller->GetPerceptionView();
		const TSharedRef<FJsonObject> PerceptionJson = MakeShared<FJsonObject>();
		PerceptionJson->SetBoolField(TEXT("on"), Perceived.bOn);
		PerceptionJson->SetNumberField(TEXT("tell_frames"), Perceived.TellFrames);
		PerceptionJson->SetNumberField(TEXT("seen_frames"), Perceived.SeenFrames);
		PerceptionJson->SetNumberField(TEXT("noticed"), Perceived.Noticed);
		PerceptionJson->SetNumberField(TEXT("threats"), Perceived.Threats.Num());
		TArray<TSharedPtr<FJsonValue>> ThreatsJson;
		for (const FSandboxThreatEvent& Threat : Perceived.Threats)
		{
			const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
			Entry->SetStringField(TEXT("name"), Threat.Name.ToString());
			Entry->SetStringField(TEXT("part"), Threat.Part.ToString());
			Entry->SetNumberField(TEXT("t"), Threat.TimeS);
			Entry->SetField(TEXT("time_to_contact_s"), Threat.TimeToContactS < 1.0e6 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(Threat.TimeToContactS)) : MakeShared<FJsonValueNull>());
			Entry->SetNumberField(TEXT("gap_cm"), Threat.GapCm);
			Entry->SetNumberField(TEXT("closing_mps"), Threat.ClosingMps);
			Entry->SetBoolField(TEXT("near"), Threat.bNear);
			ThreatsJson.Add(MakeShared<FJsonValueObject>(Entry));
		}
		PerceptionJson->SetArrayField(TEXT("threat_events"), ThreatsJson);
		PerceptionJson->SetNumberField(TEXT("gaze_frames"), Perceived.GazeFrames);
		PerceptionJson->SetNumberField(TEXT("gaze_error_mean_deg"), Perceived.GazeErrorMeanDeg());
		PerceptionJson->SetNumberField(TEXT("gaze_at_limit_frames"), Perceived.GazeAtLimitFrames);
		PerceptionJson->SetNumberField(TEXT("gaze_shifts"), Perceived.GazeShifts);
		PerceptionJson->SetNumberField(TEXT("gaze_hold_frames"), Perceived.GazeHoldFrames);
		PerceptionJson->SetNumberField(TEXT("anticipations"), Perceived.Anticipations);
		PerceptionJson->SetNumberField(TEXT("guards"), Perceived.Guards);
		PerceptionJson->SetNumberField(TEXT("guard_arms_held"), Perceived.GuardArmsHeld);
		PerceptionJson->SetNumberField(TEXT("graded_ready_s"), Perceived.GradedReadyS);
		PerceptionJson->SetNumberField(TEXT("graded_face_s"), Perceived.GradedFaceS);
		PerceptionJson->SetNumberField(TEXT("graded_fist_min_cm"), Perceived.GradedFistMinCm);
		PerceptionJson->SetField(TEXT("anticipation_lead_s"), Perceived.AnticipationLeads > 0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(Perceived.AnticipationLeadSumS / Perceived.AnticipationLeads)) : MakeShared<FJsonValueNull>());
		PerceptionJson->SetNumberField(TEXT("false_alarms"), Perceived.FalseAlarms);
		PerceptionJson->SetNumberField(TEXT("gaze_hold_error_mean_deg"), Perceived.GazeHoldFrames > 0 ? Perceived.GazeHoldErrorSumDeg / Perceived.GazeHoldFrames : 0.0);
		ControlJson->SetObjectField(TEXT("perception"), PerceptionJson);
	}
}

void UScenarioRunnerSubsystem::WriteBehaviourJson(const FFinishState& S, const TSharedRef<FJsonObject>& ControlJson)
{
	const auto& Controller = S.Controller;
	// R10: the player as the body was told of it (step 1, read only), in every run.
	{
		const FSandboxBehaviourView& Behaviour = Controller->GetBehaviourView();
		const TSharedRef<FJsonObject> BehaviourJson = MakeShared<FJsonObject>();
		BehaviourJson->SetStringField(TEXT("viewer_from"), ViewerFrom);
		BehaviourJson->SetNumberField(TEXT("viewer_frames"), Behaviour.ViewerFrames);
		BehaviourJson->SetField(TEXT("viewer_cm"), Behaviour.ViewerLastCm >= 0.0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(Behaviour.ViewerLastCm)) : MakeShared<FJsonValueNull>());
		BehaviourJson->SetField(TEXT("viewer_min_cm"), Behaviour.ViewerMinCm >= 0.0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(Behaviour.ViewerMinCm)) : MakeShared<FJsonValueNull>());
		TArray<TSharedPtr<FJsonValue>> ViewerSeries;
		for (const FVector2D& Each : Behaviour.ViewerSeries)
		{
			ViewerSeries.Add(MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{ MakeShared<FJsonValueNumber>(Each.X), MakeShared<FJsonValueNumber>(Each.Y) }));
		}
		BehaviourJson->SetArrayField(TEXT("viewer_series"), ViewerSeries);
		// Step 4 (behaviour.fear): the fear at the end and at most, what raised it, and its series.
		BehaviourJson->SetNumberField(TEXT("fear"), Behaviour.Fear);
		BehaviourJson->SetNumberField(TEXT("fear_max"), Behaviour.FearMax);
		BehaviourJson->SetNumberField(TEXT("fear_hits"), Behaviour.FearHits);
		BehaviourJson->SetNumberField(TEXT("fear_hit_ns"), Behaviour.FearHitNs);
		BehaviourJson->SetNumberField(TEXT("fear_threats"), Behaviour.FearThreats);
		// R5 and R6 (the fifth window): what the new behaviours did, so that a scenario can expect them.
		BehaviourJson->SetNumberField(TEXT("face_holds"), Behaviour.FaceHolds);
		BehaviourJson->SetNumberField(TEXT("belly_holds"), Behaviour.BellyHolds);
		BehaviourJson->SetNumberField(TEXT("belly_curls"), Behaviour.BellyCurls);
		BehaviourJson->SetNumberField(TEXT("look_blows"), Behaviour.LookBlows);
		BehaviourJson->SetNumberField(TEXT("look_downs"), Behaviour.LookDowns);
		BehaviourJson->SetNumberField(TEXT("look_downs_lying"), Behaviour.LookDownsLying);
		BehaviourJson->SetNumberField(TEXT("foot_pulls"), Behaviour.FootPulls);
		BehaviourJson->SetNumberField(TEXT("foot_pulls_dropped"), Behaviour.FootPullsDropped);
		BehaviourJson->SetNumberField(TEXT("watch_lying_starts"), Behaviour.WatchLyingStarts);
		BehaviourJson->SetNumberField(TEXT("look_turn_max_deg"), Behaviour.LookTurnMaxDeg);
		BehaviourJson->SetNumberField(TEXT("watch_turn_max_deg"), Behaviour.WatchTurnMaxDeg);
		// L1 (behaviour.breath_front): the largest share of a breath that was the pose of a body on its chest.
		BehaviourJson->SetNumberField(TEXT("breath_front_max"), Behaviour.BreathFrontMax);
		BehaviourJson->SetNumberField(TEXT("breath_sit_max"), Behaviour.BreathSitMax);
		// Audit 10 (life.stir): the largest stir, the largest of it shown on an upright body, the glances back at the last blow.
		BehaviourJson->SetNumberField(TEXT("stir_max"), Behaviour.StirMax);
		BehaviourJson->SetNumberField(TEXT("stir_show_max"), Behaviour.StirShowMax);
		BehaviourJson->SetNumberField(TEXT("stir_glances"), Behaviour.StirGlances);
		BehaviourJson->SetNumberField(TEXT("idle_looks"), Behaviour.IdleLooks);
		BehaviourJson->SetNumberField(TEXT("idle_shifts"), Behaviour.IdleShifts);
		BehaviourJson->SetNumberField(TEXT("idle_shift_max_cm"), Behaviour.IdleShiftMaxCm);
		BehaviourJson->SetNumberField(TEXT("hold_looks"), Behaviour.HoldLooks);
		BehaviourJson->SetNumberField(TEXT("press_looks"), Behaviour.PressLooks);
		BehaviourJson->SetNumberField(TEXT("hold_hands"), Behaviour.HoldHands);
		BehaviourJson->SetNumberField(TEXT("hurt_legs"), Behaviour.HurtLegs);
		BehaviourJson->SetNumberField(TEXT("hurt_leg_shift_s"), Behaviour.HurtLegShiftS);
		BehaviourJson->SetNumberField(TEXT("hurt_leg_palms"), Behaviour.HurtLegPalms);
		BehaviourJson->SetNumberField(TEXT("hurt_leg_palm_s"), Behaviour.HurtLegPalmS);
		BehaviourJson->SetNumberField(TEXT("hurt_trunk_palms"), Behaviour.HurtTrunkPalms);
		BehaviourJson->SetNumberField(TEXT("hurt_trunk_palm_s"), Behaviour.HurtTrunkPalmS);
		BehaviourJson->SetNumberField(TEXT("arm_pulls"), Behaviour.ArmPulls);
		BehaviourJson->SetNumberField(TEXT("arm_pull_s"), Behaviour.ArmPullS);
		BehaviourJson->SetNumberField(TEXT("hold_hand_s"), Behaviour.HoldHandS);
		BehaviourJson->SetNumberField(TEXT("command_looks"), Behaviour.CommandLooks);
		BehaviourJson->SetNumberField(TEXT("cover_tire_max"), Behaviour.CoverTireMax);
		BehaviourJson->SetNumberField(TEXT("cover_tired_s"), Behaviour.CoverTiredS);
		BehaviourJson->SetNumberField(TEXT("cover_peeks"), Behaviour.CoverPeeks);
		BehaviourJson->SetNumberField(TEXT("cover_peek_max"), Behaviour.CoverPeekMax);
		BehaviourJson->SetNumberField(TEXT("rise_pace_s"), Behaviour.RisePaceS);
		BehaviourJson->SetNumberField(TEXT("rise_pace_least"), Behaviour.RisePaceLeast);
		BehaviourJson->SetNumberField(TEXT("rise_hits"), Behaviour.RiseHits);
		BehaviourJson->SetNumberField(TEXT("rise_hit_held_s"), Behaviour.RiseHitHeldS);
		BehaviourJson->SetNumberField(TEXT("regroups_soon"), Behaviour.RegroupsSoon);
		BehaviourJson->SetNumberField(TEXT("lifted_follows"), Behaviour.LiftedFollows);
		BehaviourJson->SetNumberField(TEXT("neck_reflex_max"), Behaviour.NeckReflexMax);
		BehaviourJson->SetNumberField(TEXT("neck_reflex_s"), Behaviour.NeckReflexS);
		BehaviourJson->SetNumberField(TEXT("fall_steps"), Behaviour.FallSteps);
		BehaviourJson->SetNumberField(TEXT("carry_steps"), Behaviour.CarrySteps);
		BehaviourJson->SetNumberField(TEXT("lie_rests"), Behaviour.LieRests);
		BehaviourJson->SetNumberField(TEXT("prone_turns"), Behaviour.ProneTurns);
		BehaviourJson->SetStringField(TEXT("lie_rest_way"), Behaviour.LieRestWay);
		BehaviourJson->SetBoolField(TEXT("lie_rest_mirrored"), Behaviour.bLieRestMirrored);
		BehaviourJson->SetNumberField(TEXT("variations"), Behaviour.Variations);
		BehaviourJson->SetNumberField(TEXT("vary_flinch"), Behaviour.VaryFlinch);
		BehaviourJson->SetNumberField(TEXT("vary_arm_left"), Behaviour.VaryArmLeft);
		BehaviourJson->SetNumberField(TEXT("vary_arm_right"), Behaviour.VaryArmRight);
		BehaviourJson->SetNumberField(TEXT("vary_delay"), Behaviour.VaryDelay);
		BehaviourJson->SetNumberField(TEXT("vary_hold"), Behaviour.VaryHold);
		// L3 (behaviour.palm_hold; C41 to C44): palms laid, the face hold's hand, and for each hand its palm's least gap to the struck
		// surface, how long it was within 1 cm of it and how long it held.
		BehaviourJson->SetNumberField(TEXT("palm_holds"), Behaviour.PalmHolds);
		BehaviourJson->SetNumberField(TEXT("cover_palm_holds"), Behaviour.CoverPalmHolds);
		BehaviourJson->SetNumberField(TEXT("cover_palm_hands"), Behaviour.CoverPalmHands);
		BehaviourJson->SetNumberField(TEXT("fall_hurt_side_holds"), Behaviour.FallHurtSideHolds);
		BehaviourJson->SetNumberField(TEXT("cover_head_both_s"), Behaviour.CoverHeadBothS);
		if (Behaviour.CoverHeadElbowGapMeanCm >= 0.0)
		{
			BehaviourJson->SetNumberField(TEXT("cover_head_elbow_gap_mean_cm"), Behaviour.CoverHeadElbowGapMeanCm);
			BehaviourJson->SetNumberField(TEXT("cover_head_elbow_gap_min_cm"), Behaviour.CoverHeadElbowGapMinCm);
		}
		BehaviourJson->SetNumberField(TEXT("fall_hurts"), Behaviour.FallHurts);
		BehaviourJson->SetNumberField(TEXT("fall_hurt_max_mps"), Behaviour.FallHurtMaxMps);
		BehaviourJson->SetNumberField(TEXT("knockdown_face_holds"), Behaviour.KnockdownFaceHolds);
		BehaviourJson->SetNumberField(TEXT("knockdown_face_given_up"), Behaviour.KnockdownFaceGivenUp);
		BehaviourJson->SetNumberField(TEXT("knockdown_face_s"), Behaviour.KnockdownFaceFromS >= 0.0 ? Behaviour.KnockdownFaceToS - Behaviour.KnockdownFaceFromS : 0.0);
		BehaviourJson->SetField(TEXT("face_hold_hand"), Behaviour.FaceHoldHand == 0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueString>(TEXT("left")))
			: Behaviour.FaceHoldHand == 1 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueString>(TEXT("right"))) : MakeShared<FJsonValueNull>());
		{
			TArray<TSharedPtr<FJsonValue>> Gaps;
			TArray<TSharedPtr<FJsonValue>> Touches;
			TArray<TSharedPtr<FJsonValue>> Helds;
			TArray<TSharedPtr<FJsonValue>> Contacts;
			TArray<TSharedPtr<FJsonValue>> Presses;
			for (int32 Side = 0; Side < 2; ++Side)
			{
				Contacts.Add(MakeShared<FJsonValueNumber>(Behaviour.PalmContactS[Side]));
				Presses.Add(MakeShared<FJsonValueNumber>(Behaviour.PalmPressMaxN[Side]));
				Gaps.Add(Behaviour.PalmGapMinCm[Side] >= 0.0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(Behaviour.PalmGapMinCm[Side])) : MakeShared<FJsonValueNull>());
				Touches.Add(MakeShared<FJsonValueNumber>(Behaviour.PalmTouchS[Side]));
				Helds.Add(MakeShared<FJsonValueNumber>(Behaviour.PalmHeldS[Side]));
			}
			BehaviourJson->SetArrayField(TEXT("palm_gap_min_cm"), Gaps);
			BehaviourJson->SetArrayField(TEXT("palm_touch_s"), Touches);
			BehaviourJson->SetArrayField(TEXT("palm_held_s"), Helds);
			BehaviourJson->SetArrayField(TEXT("palm_contact_s"), Contacts);
			// The longer of the two: a place both palms are laid on, whichever of them touches it.
			BehaviourJson->SetNumberField(TEXT("palm_contact_most_s"), FMath::Max(Behaviour.PalmContactS[0], Behaviour.PalmContactS[1]));
			BehaviourJson->SetArrayField(TEXT("palm_press_max_n"), Presses);
		}
		BehaviourJson->SetField(TEXT("face_hold_gap_min_cm"), Behaviour.FaceHoldGapMinCm >= 0.0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(Behaviour.FaceHoldGapMinCm)) : MakeShared<FJsonValueNull>());
		BehaviourJson->SetField(TEXT("belly_hold_gap_min_cm"), Behaviour.BellyHoldGapMinCm >= 0.0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(Behaviour.BellyHoldGapMinCm)) : MakeShared<FJsonValueNull>());
		TArray<TSharedPtr<FJsonValue>> FearSeries;
		for (const FVector2D& Each : Behaviour.FearSeries)
		{
			FearSeries.Add(MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{ MakeShared<FJsonValueNumber>(Each.X), MakeShared<FJsonValueNumber>(Each.Y) }));
		}
		BehaviourJson->SetArrayField(TEXT("fear_series"), FearSeries);
		// Step 5 (behaviour.stay_down; C33): attempts begun afraid with the player near, held back, protected, and every attempt turned back.
		BehaviourJson->SetNumberField(TEXT("begun_near_afraid"), Behaviour.BegunNearAfraid);
		BehaviourJson->SetNumberField(TEXT("held_back_s"), Behaviour.HeldBackS);
		BehaviourJson->SetNumberField(TEXT("protect_s"), Behaviour.ProtectS);
		TArray<TSharedPtr<FJsonValue>> Lowerings;
		double LoweredWithinS = -1.0;
		double HeadDownMps = 0.0;
		double PelvisDownMps = 0.0;
		for (const FSandboxBehaviourView::FLowering& Each : Behaviour.Lowerings)
		{
			const TSharedRef<FJsonObject> One = MakeShared<FJsonObject>();
			One->SetNumberField(TEXT("near_s"), Each.NearS);
			One->SetNumberField(TEXT("decided_s"), Each.DecidedS);
			One->SetNumberField(TEXT("ended_s"), Each.EndedS);
			One->SetNumberField(TEXT("from_clip_s"), Each.FromClipS);
			One->SetNumberField(TEXT("to_clip_s"), Each.ToClipS);
			One->SetNumberField(TEXT("from_pelvis_cm"), Each.FromPelvisCm);
			One->SetNumberField(TEXT("pelvis_down_mps"), Each.PelvisDownMps);
			One->SetNumberField(TEXT("head_down_mps"), Each.HeadDownMps);
			One->SetNumberField(TEXT("pelvis_down_at_s"), Each.PelvisDownAtS);
			One->SetNumberField(TEXT("head_down_at_s"), Each.HeadDownAtS);
			One->SetStringField(TEXT("ended"), Each.Ended);
			One->SetStringField(TEXT("for"), Each.For);
			Lowerings.Add(MakeShared<FJsonValueObject>(One));
			// C33: the attempt stops rising when it is turned back (decided), counted from when the player came near.
			LoweredWithinS = FMath::Max(LoweredWithinS, Each.DecidedS - Each.NearS);
			HeadDownMps = FMath::Max(HeadDownMps, Each.HeadDownMps);
			PelvisDownMps = FMath::Max(PelvisDownMps, Each.PelvisDownMps);
		}
		BehaviourJson->SetArrayField(TEXT("lowerings"), Lowerings);
		BehaviourJson->SetField(TEXT("turned_back_within_s"), Behaviour.Lowerings.Num() > 0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(LoweredWithinS)) : MakeShared<FJsonValueNull>());
		BehaviourJson->SetField(TEXT("lowered_head_down_mps"), Behaviour.Lowerings.Num() > 0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(HeadDownMps)) : MakeShared<FJsonValueNull>());
		BehaviourJson->SetField(TEXT("lowered_pelvis_down_mps"), Behaviour.Lowerings.Num() > 0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(PelvisDownMps)) : MakeShared<FJsonValueNull>());
		// Step 6 in part (behaviour.protect; C34): every cover of the head after a hit on it.
		TArray<TSharedPtr<FJsonValue>> Covers;
		for (const FSandboxBehaviourView::FCover& Each : Behaviour.Covers)
		{
			const TSharedRef<FJsonObject> One = MakeShared<FJsonObject>();
			One->SetStringField(TEXT("place"), Each.Place);
			One->SetNumberField(TEXT("hit_s"), Each.HitS);
			One->SetNumberField(TEXT("hit_ns"), Each.HitNs);
			One->SetBoolField(TEXT("gave_up"), Each.bGaveUp);
			One->SetNumberField(TEXT("one_within_s"), Each.OneWithinS);
			One->SetNumberField(TEXT("both_within_s"), Each.BothWithinS);
			One->SetField(TEXT("gap_left_cm"), Each.GapCm[0] < TNumericLimits<double>::Max() ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(Each.GapCm[0])) : MakeShared<FJsonValueNull>());
			One->SetField(TEXT("gap_right_cm"), Each.GapCm[1] < TNumericLimits<double>::Max() ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(Each.GapCm[1])) : MakeShared<FJsonValueNull>());
			One->SetNumberField(TEXT("head_down_mps"), Each.HeadDownMps);
			// behaviour.protect_held_leg: a leg's cover let go because a hand took hold of a leg (written only then).
			if (Each.LetGoForHoldS >= 0.0)
			{
				One->SetNumberField(TEXT("let_go_for_hold_s"), Each.LetGoForHoldS);
			}
			Covers.Add(MakeShared<FJsonValueObject>(One));
		}
		BehaviourJson->SetArrayField(TEXT("covers"), Covers);
		if (Behaviour.LegCoversWithheld > 0)
		{
			BehaviourJson->SetNumberField(TEXT("leg_covers_withheld"), Behaviour.LegCoversWithheld);
		}
		// Step 8's rest: every hand offered (give_hand).
		TArray<TSharedPtr<FJsonValue>> Offers;
		for (const FSandboxBehaviourView::FOffer& Each : Behaviour.Offers)
		{
			const TSharedRef<FJsonObject> One = MakeShared<FJsonObject>();
			One->SetNumberField(TEXT("tell_s"), Each.TellS);
			One->SetStringField(TEXT("side"), Each.Side);
			One->SetNumberField(TEXT("reach_s"), Each.ReachS);
			One->SetField(TEXT("reach_after_s"), Each.ReachS >= 0.0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(Each.ReachS - Each.TellS)) : MakeShared<FJsonValueNull>());
			One->SetField(TEXT("gap_min_cm"), Each.GapMinCm >= 0.0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(Each.GapMinCm)) : MakeShared<FJsonValueNull>());
			One->SetNumberField(TEXT("taken_s"), Each.TakenS);
			One->SetStringField(TEXT("ended"), Each.Ended);
			One->SetNumberField(TEXT("ended_s"), Each.EndedS);
			One->SetNumberField(TEXT("pace_min"), Each.PaceMin);
			One->SetStringField(TEXT("waited"), Each.Waited);
			Offers.Add(MakeShared<FJsonValueObject>(One));
		}
		BehaviourJson->SetArrayField(TEXT("offers"), Offers);
		// Step 7: every drag of a body that lies, and the struggle in it.
		TArray<TSharedPtr<FJsonValue>> Struggles;
		for (const FSandboxBehaviourView::FStruggle& Each : Behaviour.Struggles)
		{
			const TSharedRef<FJsonObject> One = MakeShared<FJsonObject>();
			One->SetNumberField(TEXT("start_s"), Each.StartS);
			One->SetNumberField(TEXT("holds_at_start"), Each.HoldsAtStart);
			One->SetBoolField(TEXT("struggles"), Each.bStruggles);
			One->SetNumberField(TEXT("attempts"), Each.Attempts);
			TArray<TSharedPtr<FJsonValue>> Vigours;
			for (const double Vigour : Each.Vigours)
			{
				Vigours.Add(MakeShared<FJsonValueNumber>(Vigour));
			}
			One->SetArrayField(TEXT("vigours"), Vigours);
			One->SetNumberField(TEXT("freed_s"), Each.FreedS);
			One->SetField(TEXT("freed_after_s"), Each.FreedS >= 0.0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(Each.FreedS - Each.StartS)) : MakeShared<FJsonValueNull>());
			One->SetNumberField(TEXT("ended_s"), Each.EndedS);
			Struggles.Add(MakeShared<FJsonValueObject>(One));
		}
		BehaviourJson->SetArrayField(TEXT("struggles"), Struggles);
		// Step 3: the arbiter of limbs: every change of a limb's holder, the seconds each user held each limb, and the seconds two
		// users asked for one limb at once (the holder and the one it held off).
		{
			const FSandboxLimbClaims& Claims = Controller->GetLimbClaims();
			const TSharedRef<FJsonObject> LimbsJson = MakeShared<FJsonObject>();
			TArray<TSharedPtr<FJsonValue>> ChangeList;
			for (const FSandboxLimbClaims::FChange& Change : Claims.GetChanges())
			{
				const TSharedRef<FJsonObject> One = MakeShared<FJsonObject>();
				One->SetNumberField(TEXT("t"), Change.TimeS);
				One->SetStringField(TEXT("limb"), FSandboxLimbClaims::LimbName(Change.Limb));
				One->SetStringField(TEXT("from"), FSandboxLimbClaims::UserName(Change.From));
				One->SetStringField(TEXT("to"), FSandboxLimbClaims::UserName(Change.To));
				ChangeList.Add(MakeShared<FJsonValueObject>(One));
			}
			LimbsJson->SetArrayField(TEXT("changes"), ChangeList);
			LimbsJson->SetNumberField(TEXT("changes_dropped"), Claims.GetChangesDropped());
			const TSharedRef<FJsonObject> HeldJson = MakeShared<FJsonObject>();
			TArray<TSharedPtr<FJsonValue>> ContestedList;
			double ContestedTotalS = 0.0;
			for (int32 LimbIndex = 0; LimbIndex < FSandboxLimbClaims::NumLimbs; ++LimbIndex)
			{
				const ESandboxLimb Limb = static_cast<ESandboxLimb>(LimbIndex);
				const TSharedRef<FJsonObject> ByUser = MakeShared<FJsonObject>();
				for (int32 UserIndex = 0; UserIndex < FSandboxLimbClaims::NumUsers; ++UserIndex)
				{
					const ESandboxLimbUser User = static_cast<ESandboxLimbUser>(UserIndex);
					if (Claims.GetHeldS(Limb, User) > 0.0)
					{
						ByUser->SetNumberField(FSandboxLimbClaims::UserName(User), Claims.GetHeldS(Limb, User));
					}
					for (int32 OtherIndex = 0; OtherIndex < FSandboxLimbClaims::NumUsers; ++OtherIndex)
					{
						const double Seconds = Claims.GetContestedS(Limb, User, static_cast<ESandboxLimbUser>(OtherIndex));
						if (Seconds > 0.0)
						{
							const TSharedRef<FJsonObject> One = MakeShared<FJsonObject>();
							One->SetStringField(TEXT("limb"), FSandboxLimbClaims::LimbName(Limb));
							One->SetStringField(TEXT("holder"), FSandboxLimbClaims::UserName(User));
							One->SetStringField(TEXT("held_off"), FSandboxLimbClaims::UserName(static_cast<ESandboxLimbUser>(OtherIndex)));
							One->SetNumberField(TEXT("s"), Seconds);
							ContestedList.Add(MakeShared<FJsonValueObject>(One));
							ContestedTotalS += Seconds;
						}
					}
				}
				HeldJson->SetObjectField(FSandboxLimbClaims::LimbName(Limb), ByUser);
			}
			LimbsJson->SetObjectField(TEXT("held_s"), HeldJson);
			LimbsJson->SetArrayField(TEXT("contested"), ContestedList);
			LimbsJson->SetNumberField(TEXT("contested_s"), ContestedTotalS);
			// AQ-12: the writes of a hand's or a foot's target against the claims, by the writer and the user that held the limb, and
			// how many were refused (behaviour.limbs_by_claims); written only where there was one, so that a run without keeps its keys.
			TArray<TSharedPtr<FJsonValue>> AgainstList;
			int32 AgainstTotal = 0;
			for (int32 LimbIndex = 0; LimbIndex < FSandboxLimbClaims::NumLimbs; ++LimbIndex)
			{
				for (int32 WriterIndex = 0; WriterIndex < FSandboxLimbClaims::NumUsers; ++WriterIndex)
				{
					for (int32 HolderIndex = 0; HolderIndex < FSandboxLimbClaims::NumUsers; ++HolderIndex)
					{
						const int32 Count = Claims.GetWritesAgainst(static_cast<ESandboxLimb>(LimbIndex), static_cast<ESandboxLimbUser>(WriterIndex),
							static_cast<ESandboxLimbUser>(HolderIndex));
						if (Count > 0)
						{
							const TSharedRef<FJsonObject> One = MakeShared<FJsonObject>();
							One->SetStringField(TEXT("limb"), FSandboxLimbClaims::LimbName(static_cast<ESandboxLimb>(LimbIndex)));
							One->SetStringField(TEXT("writer"), FSandboxLimbClaims::UserName(static_cast<ESandboxLimbUser>(WriterIndex)));
							One->SetStringField(TEXT("holder"), FSandboxLimbClaims::UserName(static_cast<ESandboxLimbUser>(HolderIndex)));
							One->SetNumberField(TEXT("writes"), Count);
							AgainstList.Add(MakeShared<FJsonValueObject>(One));
							AgainstTotal += Count;
						}
					}
				}
			}
			if (AgainstTotal > 0)
			{
				LimbsJson->SetArrayField(TEXT("writes_against"), AgainstList);
				LimbsJson->SetNumberField(TEXT("writes_against_count"), AgainstTotal);
				LimbsJson->SetNumberField(TEXT("writes_refused"), Claims.GetWritesRefused());
			}
			BehaviourJson->SetObjectField(TEXT("limbs"), LimbsJson);
		}
		ControlJson->SetObjectField(TEXT("behaviour"), BehaviourJson);
		// Step 8 in part (C39): every command and its answer.
		TArray<TSharedPtr<FJsonValue>> CommandList;
		for (const FSandboxBehaviourView::FCommand& Each : Behaviour.Commands)
		{
			const TSharedRef<FJsonObject> One = MakeShared<FJsonObject>();
			One->SetStringField(TEXT("command"), Each.Name);
			One->SetNumberField(TEXT("tell_s"), Each.TellS);
			One->SetStringField(TEXT("answer"), Each.Answer);
			One->SetNumberField(TEXT("answered_s"), Each.AnsweredS);
			// C39's first change of a target: the get-up begun or the arm reaching, or the cover let go for the command if that came first
			// (behaviour.command_cover_react; written only then, as cover_let_go_s).
			const double First = Each.CoverLetGoS >= 0.0 && (Each.FirstMotionS < 0.0 || Each.CoverLetGoS < Each.FirstMotionS) ? Each.CoverLetGoS : Each.FirstMotionS;
			One->SetNumberField(TEXT("first_motion_s"), First);
			One->SetField(TEXT("first_motion_after_s"), First >= 0.0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(First - Each.TellS)) : MakeShared<FJsonValueNull>());
			if (Each.CoverLetGoS >= 0.0)
			{
				One->SetNumberField(TEXT("cover_let_go_s"), Each.CoverLetGoS);
			}
			One->SetNumberField(TEXT("interrupted"), Each.Interrupted);
			CommandList.Add(MakeShared<FJsonValueObject>(One));
		}
		ControlJson->SetArrayField(TEXT("commands"), CommandList);
		// Step 2: the run's seed and every draw with its purpose.
		const FSandboxChance& Chance = Controller->GetChance();
		const TSharedRef<FJsonObject> ChanceJson = MakeShared<FJsonObject>();
		ChanceJson->SetNumberField(TEXT("seed"), Chance.GetSeed());
		TArray<TSharedPtr<FJsonValue>> Draws;
		for (const FSandboxChance::FDraw& Drawn : Chance.GetDraws())
		{
			const TSharedRef<FJsonObject> One = MakeShared<FJsonObject>();
			One->SetStringField(TEXT("purpose"), FSandboxChance::PurposeName(Drawn.Purpose));
			One->SetNumberField(TEXT("index"), Drawn.Index);
			One->SetNumberField(TEXT("value"), Drawn.Value);
			Draws.Add(MakeShared<FJsonValueObject>(One));
		}
		ChanceJson->SetArrayField(TEXT("draws"), Draws);
		ChanceJson->SetNumberField(TEXT("draw_count"), Draws.Num());
		ControlJson->SetObjectField(TEXT("chance"), ChanceJson);
	}
}

void UScenarioRunnerSubsystem::WriteGetUpJson(const FFinishState& S, const TSharedRef<FJsonObject>& ControlJson)
{
	const auto& Controller = S.Controller;
	// The get-ups: how many the body began and how many ended standing, the last one's clip and times, and what
	// the assist did while the body was getting up.
	if (Spec.bGetUp || Controller->GetGetUpView().Attempts > 0)
	{
		const FSandboxGetUpView& GetUps = Controller->GetGetUpView();
		const TSharedRef<FJsonObject> GetUpJson = MakeShared<FJsonObject>();
		GetUpJson->SetNumberField(TEXT("attempts"), GetUps.Attempts);
		// C49: the first second of each get-up (the roll that goes before a clip is of it).
		Trackers->GetUpStarts.Write(*GetUpJson, FixedDt);
		GetUpJson->SetNumberField(TEXT("successes"), GetUps.Successes);
		GetUpJson->SetStringField(TEXT("clip"), GetUps.Clip);
		GetUpJson->SetNumberField(TEXT("started_s"), GetUps.StartedS);
		GetUpJson->SetNumberField(TEXT("duration_s"), GetUps.DurationS);
		GetUpJson->SetNumberField(TEXT("stall_s"), GetUps.StallS);
		GetUpJson->SetNumberField(TEXT("paused_s"), GetUps.PausedS);
		GetUpJson->SetNumberField(TEXT("paused_ease_s"), GetUps.PausedEaseS);
		GetUpJson->SetNumberField(TEXT("paused_behind_s"), GetUps.PausedBehindS);
		GetUpJson->SetNumberField(TEXT("paused_end_s"), GetUps.PausedEndS);
		GetUpJson->SetNumberField(TEXT("behind_held_s"), GetUps.BehindHeldS);
		GetUpJson->SetNumberField(TEXT("plank_s"), GetUps.PlankS);
		GetUpJson->SetNumberField(TEXT("plank_max_cm"), GetUps.PlankMaxCm);
		GetUpJson->SetNumberField(TEXT("plank_after_s"), GetUps.PlankAfterS);
		GetUpJson->SetNumberField(TEXT("rise_feet_cm"), GetUps.RiseFeetCm);
		GetUpJson->SetNumberField(TEXT("rise_trunk_deg"), GetUps.RiseTrunkDeg);
		GetUpJson->SetNumberField(TEXT("lay_s"), GetUps.LayS);
		GetUpJson->SetStringField(TEXT("given_up"), GetUps.GivenUp);
		GetUpJson->SetNumberField(TEXT("hits"), GetUps.Hits);
		GetUpJson->SetNumberField(TEXT("pressed_max_n"), GetUps.PressedMaxN);
		GetUpJson->SetNumberField(TEXT("led_attempts"), GetUps.LedAttempts);
		GetUpJson->SetNumberField(TEXT("not_led_attempts"), GetUps.NotLedAttempts);
		GetUpJson->SetStringField(TEXT("not_led"), GetUps.NotLed);
		GetUpJson->SetNumberField(TEXT("held_s"), GetUps.HeldS);
		GetUpJson->SetNumberField(TEXT("hold_max_n"), GetUps.HoldMaxN);
		GetUpJson->SetNumberField(TEXT("pace_min"), GetUps.PaceMin);
		GetUpJson->SetNumberField(TEXT("first_started_s"), GetUps.FirstStartedS);
		GetUpJson->SetNumberField(TEXT("hit_free_min"), GetUps.HitFreeMin);
		GetUpJson->SetNumberField(TEXT("hit_off_cm"), GetUps.HitOffCm);
		GetUpJson->SetNumberField(TEXT("rise_clip_trunk_deg"), GetUps.RiseClipTrunkDeg);
		GetUpJson->SetNumberField(TEXT("rise_clip_feet_cm"), GetUps.RiseClipFeetCm);
		// Decision 202 (getup.table_palms): the palms on a tabletop.
		GetUpJson->SetNumberField(TEXT("table_attempts"), GetUps.TableAttempts);
		GetUpJson->SetNumberField(TEXT("table_palms"), GetUps.TablePalms);
		GetUpJson->SetNumberField(TEXT("table_palm_gap_min_left_cm"), GetUps.TablePalmGapMinCm[0]);
		GetUpJson->SetNumberField(TEXT("table_palm_gap_min_right_cm"), GetUps.TablePalmGapMinCm[1]);
		GetUpJson->SetNumberField(TEXT("table_palm_on_left_s"), GetUps.TablePalmOnS[0]);
		GetUpJson->SetNumberField(TEXT("table_palm_on_right_s"), GetUps.TablePalmOnS[1]);
		GetUpJson->SetNumberField(TEXT("table_palm_flat_left_s"), GetUps.TablePalmFlatS[0]);
		GetUpJson->SetNumberField(TEXT("table_palm_flat_right_s"), GetUps.TablePalmFlatS[1]);
		GetUpJson->SetNumberField(TEXT("table_steps"), GetUps.TableSteps);
		GetUpJson->SetNumberField(TEXT("table_arm_reach_max"), GetUps.TableArmReachMax);
		GetUpJson->SetNumberField(TEXT("table_released_s"), GetUps.TableReleasedS);
		// How every attempt began (R2, step 8): the clip and the time it took, how far the clip as laid stood from the body, and, when
		// the matcher chose it, the matcher's choice.
		TArray<TSharedPtr<FJsonValue>> StartsJson;
		for (const FSandboxGetUpStart& Start : GetUps.Starts)
		{
			const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
			Entry->SetNumberField(TEXT("at_s"), Start.AtS);
			Entry->SetStringField(TEXT("clip"), Start.Clip);
			Entry->SetBoolField(TEXT("mirrored"), Start.bMirrored);
			Entry->SetNumberField(TEXT("time_s"), Start.TimeS);
			Entry->SetNumberField(TEXT("pelvis_off_cm"), Start.PelvisOffCm);
			Entry->SetNumberField(TEXT("off_cm"), Start.OffCm);
			Entry->SetNumberField(TEXT("pose_deg"), Start.PoseDeg);
			Entry->SetNumberField(TEXT("floor_over_cm"), Start.FloorOverCm);
			Entry->SetNumberField(TEXT("fit_min_cm"), Start.FitMinCm);
			Entry->SetNumberField(TEXT("fit_max_cm"), Start.FitMaxCm);
			Entry->SetNumberField(TEXT("ended_s"), Start.EndedS);
			Entry->SetStringField(TEXT("ended"), Start.Ended);
			Entry->SetBoolField(TEXT("matched"), Start.bMatched);
			if (Start.bMatched)
			{
				Entry->SetNumberField(TEXT("cost_cm"), Start.CostCm);
				Entry->SetNumberField(TEXT("places_cm"), Start.PlacesCm);
				Entry->SetNumberField(TEXT("up_deg"), Start.UpDeg);
				Entry->SetNumberField(TEXT("yaw_deg"), Start.YawDeg);
				Entry->SetStringField(TEXT("next"), Start.Next);
				Entry->SetNumberField(TEXT("next_cost_cm"), Start.NextCostCm);
				Entry->SetStringField(TEXT("best_any"), Start.BestAny);
				Entry->SetNumberField(TEXT("best_any_cost_cm"), Start.BestAnyCostCm);
				Entry->SetStringField(TEXT("best_roll"), Start.BestRoll);
				Entry->SetNumberField(TEXT("best_roll_cost_cm"), Start.BestRollCostCm);
			}
			StartsJson.Add(MakeShared<FJsonValueObject>(Entry));
		}
		GetUpJson->SetArrayField(TEXT("starts"), StartsJson);
		// Every roll before a clip (R2, step 9, getup.roll): which side lay down, which way it rolled, how far and how long.
		TArray<TSharedPtr<FJsonValue>> RollsJson;
		for (const FSandboxGetUpRoll& Roll : GetUps.Rolls)
		{
			const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
			Entry->SetNumberField(TEXT("at_s"), Roll.AtS);
			Entry->SetBoolField(TEXT("on_left"), Roll.bOnLeft);
			Entry->SetBoolField(TEXT("to_front"), Roll.bToFront);
			Entry->SetNumberField(TEXT("from_deg"), Roll.FromDeg);
			Entry->SetNumberField(TEXT("to_deg"), Roll.ToDeg);
			Entry->SetNumberField(TEXT("s"), Roll.DurationS);
			Entry->SetBoolField(TEXT("done"), Roll.bDone);
			Entry->SetStringField(TEXT("ended"), Roll.Ended);
			Entry->SetBoolField(TEXT("facing_down_from"), Roll.bFacingDownFrom);
			Entry->SetBoolField(TEXT("facing_down_to"), Roll.bFacingDownTo);
			RollsJson.Add(MakeShared<FJsonValueObject>(Entry));
		}
		GetUpJson->SetArrayField(TEXT("rolls"), RollsJson);
		// Attempts given up by kind (ESandboxGiveUp), and decision 18's drag (getup.drag).
		{
			const TSharedRef<FJsonObject> ByKind = MakeShared<FJsonObject>();
			for (int32 Kind = 0; Kind < static_cast<int32>(ESandboxGiveUp::Count); ++Kind)
			{
				ByKind->SetNumberField(GiveUpName(static_cast<ESandboxGiveUp>(Kind)), GetUps.GivenUpBy[Kind]);
			}
			GetUpJson->SetObjectField(TEXT("given_up_by"), ByKind);
			GetUpJson->SetNumberField(TEXT("dragged_s"), GetUps.DraggedS);
			GetUpJson->SetNumberField(TEXT("carry_against_holds_max_n"), GetUps.CarryAgainstHoldsMaxN);
			GetUpJson->SetNumberField(TEXT("carry_against_holds_ns"), GetUps.CarryAgainstHoldsNs);
			GetUpJson->SetNumberField(TEXT("arm_yield_s"), GetUps.ArmYieldS);
			GetUpJson->SetNumberField(TEXT("arm_pull_s"), GetUps.ArmPullS);
		}
		GetUpJson->SetNumberField(TEXT("rolls_done"), GetUps.Rolls.FilterByPredicate([](const FSandboxGetUpRoll& Roll) { return Roll.bDone; }).Num());
		Trackers->Assist.WriteGetUp(*GetUpJson, FixedDt);
		ControlJson->SetObjectField(TEXT("get_up"), GetUpJson);
	}
}

void UScenarioRunnerSubsystem::WriteLibraryJson(const FFinishState& S, const TSharedRef<FJsonObject>& ControlJson)
{
	const auto& Controller = S.Controller;
	// The motion library, once it is built (R2's step 8): every motion, what it begins and ends with, its contacts
	// with its floor, its mirror's error, and which other get-up begins nearest it.
	if (Controller->GetMotionLibrary().IsBuilt())
	{
		const FSandboxMotionLibrary& Library = Controller->GetMotionLibrary();
		const TSharedRef<FJsonObject> LibraryJson = MakeShared<FJsonObject>();
		TArray<TSharedPtr<FJsonValue>> VariantsJson;
		int32 Candidates = 0;
		double AsymmetryCm = 0.0;
		for (const FSandboxMotionVariant& Variant : Library.GetVariants())
		{
			const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
			Entry->SetStringField(TEXT("key"), Variant.Key);
			Entry->SetStringField(TEXT("name"), Variant.Name);
			Entry->SetStringField(TEXT("kind"), Variant.Kind);
			Entry->SetStringField(TEXT("lies"), Variant.Lies);
			Entry->SetBoolField(TEXT("mirrored"), Variant.bMirrored);
			Entry->SetBoolField(TEXT("match"), Variant.bMatch);
			Entry->SetNumberField(TEXT("length_s"), Variant.LengthS);
			Entry->SetNumberField(TEXT("keys"), Variant.Keys);
			Entry->SetNumberField(TEXT("stands_s"), Variant.StandsS);
			Entry->SetNumberField(TEXT("window_travel_cm"), Variant.WindowTravelCm);
			Entry->SetNumberField(TEXT("mirror_error_cm"), Variant.MirrorErrorCm);
			Entry->SetNumberField(TEXT("source_asymmetry_cm"), Variant.SourceAsymmetryCm);
			Entry->SetStringField(TEXT("nearest"), Variant.Nearest);
			Entry->SetNumberField(TEXT("nearest_cost_cm"), Variant.NearestCostCm);
			const int32 PelvisFeature = Library.GetPelvisFeature();
			if (Variant.Places.Num() > 0 && Variant.Places[0].IsValidIndex(PelvisFeature))
			{
				Entry->SetArrayField(TEXT("pelvis_start_cm"), SandboxJson::VectorToArray(Variant.Places[0][PelvisFeature]));
				Entry->SetArrayField(TEXT("pelvis_end_cm"), SandboxJson::VectorToArray(Variant.Places.Last()[PelvisFeature]));
			}
			TArray<TSharedPtr<FJsonValue>> TouchingJson;
			for (int32 Bone = 0; Bone < Library.GetSpec().FeatureBones.Num() && Variant.Touches.Num() > 0; ++Bone)
			{
				if (Variant.Touches[0] & (1u << Bone))
				{
					TouchingJson.Add(MakeShared<FJsonValueString>(Library.GetSpec().FeatureBones[Bone].ToString()));
				}
			}
			Entry->SetArrayField(TEXT("touching_at_start"), TouchingJson);
			TArray<TSharedPtr<FJsonValue>> ContactsJson;
			for (const FSandboxMotionContact& Contact : Variant.Contacts)
			{
				const TSharedRef<FJsonObject> Each = MakeShared<FJsonObject>();
				Each->SetStringField(TEXT("bone"), Contact.Bone.ToString());
				Each->SetNumberField(TEXT("from_s"), Contact.FromS);
				Each->SetNumberField(TEXT("to_s"), Contact.ToS);
				Each->SetNumberField(TEXT("lowest_min_cm"), Contact.LowestMinCm);
				Each->SetNumberField(TEXT("lowest_max_cm"), Contact.LowestMaxCm);
				ContactsJson.Add(MakeShared<FJsonValueObject>(Each));
			}
			Entry->SetArrayField(TEXT("contacts"), ContactsJson);
			VariantsJson.Add(MakeShared<FJsonValueObject>(Entry));
			Candidates += Variant.bMatch ? 1 : 0;
			AsymmetryCm = FMath::Max(AsymmetryCm, Variant.SourceAsymmetryCm);
		}
		LibraryJson->SetNumberField(TEXT("variant_count"), Library.GetVariants().Num());
		LibraryJson->SetNumberField(TEXT("match_count"), Candidates);
		LibraryJson->SetNumberField(TEXT("mirror_error_max_cm"), Library.MirrorErrorMaxCm());
		LibraryJson->SetNumberField(TEXT("source_asymmetry_max_cm"), AsymmetryCm);
		LibraryJson->SetNumberField(TEXT("getups_lying_at_start"), Library.GetUpsLyingAtStart());
		LibraryJson->SetArrayField(TEXT("variants"), VariantsJson);
		ControlJson->SetObjectField(TEXT("motion_library"), LibraryJson);
	}

	// A clip's pose asked for at the end of the run, and how every clip that was read fits the body: how far
	// the two skeletons' reference poses are apart at each joint, and the furthest the clip asks a joint
	// beyond its range.
	{
		FString ClipPath;
		double ClipTimeS = 0.0;
		double ClipWeight = 0.0;
		if (Controller->GetClipPose(ClipPath, ClipTimeS, ClipWeight))
		{
			const TSharedRef<FJsonObject> Held = MakeShared<FJsonObject>();
			Held->SetStringField(TEXT("clip"), ClipPath);
			Held->SetNumberField(TEXT("time_s"), ClipTimeS);
			Held->SetNumberField(TEXT("weight"), ClipWeight);
			ControlJson->SetObjectField(TEXT("clip_pose"), Held);
		}
		// R4 after decision 248 (decision 592): the leads a hit or a fall ended, and when the first was (-1 none).
		ControlJson->SetNumberField(TEXT("clip_lead_drops"), Controller->GetClipLeadDrops());
		ControlJson->SetNumberField(TEXT("clip_lead_dropped_s"), Controller->GetClipLeadDroppedS());
		// Decision 522 (balance.lead_trip_ns): the leads a thing on the way tripped.
		ControlJson->SetNumberField(TEXT("lead_trips"), Controller->GetLeadTrips());
		// Decision 524 (getup.turn_away): the turns that went over the clear side.
		ControlJson->SetNumberField(TEXT("turns_away"), Controller->GetTurnsAway());
		// R4, the legs that follow a pull (balance.pull_walk): the walks a pull began.
		ControlJson->SetNumberField(TEXT("pull_walks"), Controller->GetPullWalks());
		ControlJson->SetNumberField(TEXT("pull_walk_turns"), Controller->GetPullWalkTurns());
		ControlJson->SetNumberField(TEXT("pull_walk_held_stops"), Controller->GetPullWalkHeldStops());
		// R4, decision 274 (balance.clip_lead_finish): the hits a lead finished its step after, and when the first was (-1 none).
		ControlJson->SetNumberField(TEXT("clip_lead_finishes"), Controller->GetClipLeadFinishes());
		ControlJson->SetNumberField(TEXT("clip_lead_finished_s"), Controller->GetClipLeadFinishedS());
		// AQ-4: what PushTuningToControls handed the muscles' and the assist's controls.
		{
			const TSharedRef<FJsonObject> Push = MakeShared<FJsonObject>();
			Push->SetNumberField(TEXT("passes"), Controller->GetPushPasses());
			Push->SetNumberField(TEXT("empty_passes"), Controller->GetPushPassesEmpty());
			Push->SetNumberField(TEXT("controls"), static_cast<double>(Controller->GetPushedControls()));
			ControlJson->SetObjectField(TEXT("push"), Push);
		}
		TArray<FString> Paths;
		Controller->GetClips().GetKeys(Paths);
		Paths.Sort();
		TArray<TSharedPtr<FJsonValue>> ClipsJson;
		const auto Triple = [](const FVector& Value)
		{
			TArray<TSharedPtr<FJsonValue>> Out;
			for (int32 Axis = 0; Axis < 3; ++Axis)
			{
				Out.Add(MakeShared<FJsonValueNumber>(Value[Axis]));
			}
			return Out;
		};
		for (const FString& Path : Paths)
		{
			const FSandboxClipPose& Clip = *Controller->GetClips()[Path];
			const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
			Entry->SetStringField(TEXT("clip"), Path);
			Entry->SetNumberField(TEXT("length_s"), Clip.GetLengthS());
			Entry->SetNumberField(TEXT("keys"), Clip.GetKeyCount());
			// Where the clip has the pelvis at its start and at its end, in the space of its root, scaled to this body.
			Entry->SetArrayField(TEXT("pelvis_start_cm"), Triple(Clip.PelvisAt(0.0).GetLocation()));
			Entry->SetArrayField(TEXT("pelvis_end_cm"), Triple(Clip.PelvisAt(Clip.GetLengthS()).GetLocation()));
			double ExcessDeg = 0.0;
			FString ExcessJoint;
			TArray<TSharedPtr<FJsonValue>> JointsJson;
			for (const FSandboxClipJointFit& Fit : Clip.GetFits())
			{
				const TSharedRef<FJsonObject> JointJson = MakeShared<FJsonObject>();
				JointJson->SetStringField(TEXT("bone"), Fit.Bone.ToString());
				JointJson->SetNumberField(TEXT("reference_turn_deg"), Fit.ReferenceTurnDeg);
				if (Fit.ReferenceDirectionDeg >= 0.0)
				{
					JointJson->SetNumberField(TEXT("reference_direction_deg"), Fit.ReferenceDirectionDeg);
				}
				JointJson->SetNumberField(TEXT("limit_excess_deg"), Fit.LimitExcessDeg);
				JointJson->SetNumberField(TEXT("limit_excess_at_s"), Fit.LimitExcessAtS);
				JointJson->SetArrayField(TEXT("limit_angles_deg"), Triple(Fit.LimitAnglesDeg));
				JointJson->SetArrayField(TEXT("limit_ranges_deg"), Triple(Fit.LimitRangeDeg));
				JointsJson.Add(MakeShared<FJsonValueObject>(JointJson));
				if (Fit.LimitExcessDeg > ExcessDeg)
				{
					ExcessDeg = Fit.LimitExcessDeg;
					ExcessJoint = Fit.Bone.ToString();
				}
			}
			Entry->SetNumberField(TEXT("limit_excess_max_deg"), ExcessDeg);
			Entry->SetStringField(TEXT("limit_excess_joint"), ExcessJoint);
			Entry->SetArrayField(TEXT("joints"), JointsJson);
			ClipsJson.Add(MakeShared<FJsonValueObject>(Entry));
		}
		if (ClipsJson.Num() > 0)
		{
			ControlJson->SetArrayField(TEXT("clips"), ClipsJson);
		}
	}
}

void UScenarioRunnerSubsystem::WriteTuningJson(const FFinishState& S, const TSharedRef<FJsonObject>& ControlJson)
{
	const auto& Controller = S.Controller;
	const auto& StateSequence = S.StateSequence;
	const auto& EndState = S.EndState;
	// The tuning the body had at the end of the run, where it came from and every change on the way,
	// so a result can always be traced back to its parameters.
	const TSharedRef<FJsonObject> TuningJson = MakeShared<FJsonObject>();
	TArray<TPair<FString, double>> TuningValues;
	Controller->GetTuning().ListValues(TuningValues);
	for (const TPair<FString, double>& Value : TuningValues)
	{
		TuningJson->SetNumberField(Value.Key, Value.Value);
	}
	ControlJson->SetObjectField(TEXT("tuning"), TuningJson);

	const FSandboxParamStore& Params = FSandboxParamStore::Get();
	const TSharedRef<FJsonObject> Source = MakeShared<FJsonObject>();
	Source->SetStringField(TEXT("directory"), Params.GetDirectory());
	TArray<FString> FileNames;
	Params.GetFileNames(FileNames);
	TArray<TSharedPtr<FJsonValue>> FileValues;
	for (const FString& FileName : FileNames)
	{
		FileValues.Add(MakeShared<FJsonValueString>(FileName));
	}
	Source->SetArrayField(TEXT("files"), FileValues);
	const TSharedRef<FJsonObject> OverridesJson = MakeShared<FJsonObject>();
	for (const TPair<FString, double>& Override : Params.GetOverrides())
	{
		OverridesJson->SetNumberField(Override.Key, Override.Value);
	}
	Source->SetObjectField(TEXT("overrides"), OverridesJson);
	ControlJson->SetObjectField(TEXT("tuning_source"), Source);

	// The state timeline: every state with the time it began and what caused it.
	ControlJson->SetArrayField(TEXT("states"), StateTimeline);
	ControlJson->SetStringField(TEXT("end_state"), EndState);
	ControlJson->SetStringField(TEXT("state_sequence"), StateSequence);
	ControlJson->SetArrayField(TEXT("tuning_changes"), TuningChanges);
}

void UScenarioRunnerSubsystem::WriteBalanceJson(const FFinishState& S, const TSharedRef<FJsonObject>& ControlJson)
{
	const auto& Controller = S.Controller;
	const auto& bHaveMargins = S.bHaveMargins;
	// Balance as the body senses it, over the settled frames in which it was upright.
	const TSharedRef<FJsonObject> BalanceJson = MakeShared<FJsonObject>();
	BalanceJson->SetNumberField(TEXT("frames"), BalanceFrames);
	BalanceJson->SetNumberField(TEXT("frames_no_foot"), FeetFrames[0]);
	BalanceJson->SetNumberField(TEXT("frames_one_foot"), FeetFrames[1]);
	BalanceJson->SetNumberField(TEXT("frames_both_feet"), FeetFrames[2]);
	BalanceJson->SetField(TEXT("com_margin_min_cm"), bHaveMargins ? Number(MinComMarginCm) : Null());
	BalanceJson->SetField(TEXT("com_margin_mean_cm"), bHaveMargins ? Number(ComMarginSum / SupportedFrames) : Null());
	BalanceJson->SetField(TEXT("capture_margin_min_cm"), bHaveMargins ? Number(MinCaptureMarginCm) : Null());
	BalanceJson->SetField(TEXT("capture_margin_mean_cm"), bHaveMargins ? Number(CaptureMarginSum / SupportedFrames) : Null());
	BalanceJson->SetNumberField(TEXT("capture_outside_frames"), CaptureOutsideFrames);
	// The floor's push on the two feet over the body's weight: 1 when the feet carry all of it.
	BalanceJson->SetField(TEXT("support_share_mean"), bHaveMargins ? Number(SupportShareSum / SupportedFrames) : Null());
	// The controller's own decisions: frames in which it needed a step, the first of them, and the lowest
	// margin it decided on.
	BalanceJson->SetNumberField(TEXT("step_needed_frames"), StepNeededFrames);
	BalanceJson->SetField(TEXT("step_needed_first_t"), FirstStepNeededFrame >= 0 ? Number(FirstStepNeededFrame * FixedDt) : Null());
	BalanceJson->SetField(TEXT("decision_margin_min_cm"), MinDecisionMarginCm != TNumericLimits<double>::Max() ? Number(MinDecisionMarginCm) : Null());
	BalanceJson->SetNumberField(TEXT("replants"), Controller->GetReplantCount());
	// The strategies: the largest lean of the legs at the ankles and bend at the hips, and the slow part's
	// shift of the centre of pressure at the end (forward, sideways).
	BalanceJson->SetNumberField(TEXT("ankle_lean_max_deg"), AnkleLeanMaxDeg);
	BalanceJson->SetNumberField(TEXT("hip_bend_max_deg"), HipBendMaxDeg);
	BalanceJson->SetNumberField(TEXT("ankle_integral_forward_cm"), Controller->GetAnkleIntegralCm().X);
	BalanceJson->SetNumberField(TEXT("ankle_integral_side_cm"), Controller->GetAnkleIntegralCm().Y);
	// A held push: the largest force felt in every frame of the pressure window, and the largest lean into it.
	BalanceJson->SetNumberField(TEXT("sustained_force_max_n"), SustainedMaxN);
	BalanceJson->SetNumberField(TEXT("lean_max_cm"), LeanMaxCm);
	ControlJson->SetObjectField(TEXT("balance"), BalanceJson);

	// Stagger: how often and how long the body had to step, and how much the assist did meanwhile.
	{
		const TSharedRef<FJsonObject> StaggerJson = MakeShared<FJsonObject>();
		int32 Entries = 0;
		for (const FSandboxStateChange& Change : Controller->GetStateLog())
		{
			Entries += Change.State == ESandboxBodyState::Stagger ? 1 : 0;
		}
		StaggerJson->SetNumberField(TEXT("count"), Entries);
		Trackers->Assist.WriteStagger(*StaggerJson, FixedDt);
		ControlJson->SetObjectField(TEXT("stagger"), StaggerJson);
	}

	// Where the assist held each body at the end, relative to the spawn point: anchors follow the support.
	{
		FSandboxBodyControlView View;
		Controller->GetControlView(View);
		TArray<TSharedPtr<FJsonValue>> TargetsJson;
		for (const FSandboxAssistView& AssistView : View.Assists)
		{
			const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
			Entry->SetStringField(TEXT("bone"), AssistView.Bone.ToString());
			const FVector Location = AssistView.Target.GetLocation() - Spec.SpawnLocationCm;
			TArray<TSharedPtr<FJsonValue>> LocationJson;
			for (int32 Axis = 0; Axis < 3; ++Axis)
			{
				LocationJson.Add(MakeShared<FJsonValueNumber>(Location[Axis]));
			}
			Entry->SetArrayField(TEXT("final_location_cm"), LocationJson);
			if (const FVector* Start = StartAnchorsCm.Find(AssistView.Bone))
			{
				Entry->SetNumberField(TEXT("shift_cm"), FVector::Dist2D(AssistView.Target.GetLocation(), *Start));
			}
			TargetsJson.Add(MakeShared<FJsonValueObject>(Entry));
		}
		ControlJson->SetArrayField(TEXT("assist_targets"), TargetsJson);
	}
}

void UScenarioRunnerSubsystem::WriteFallJson(const FFinishState& S, const TSharedRef<FJsonObject>& ControlJson)
{
	const auto& Controller = S.Controller;
	const auto& bWentDown = S.bWentDown;
	const auto& bRestAfterFall = S.bRestAfterFall;
	const auto& RestAfterFallS = S.RestAfterFallS;
	// (the angle of the centre of mass's way over the floor: 0 is +x, 90 is +y).
	const TSharedRef<FJsonObject> FallJson = MakeShared<FJsonObject>();
	const FVector FallWay = ComFinalCm - ComAtFallStartCm;
	FallJson->SetField(TEXT("started_t"), bWentDown ? Number(FallingStartFrame * FixedDt) : Null());
	FallJson->SetField(TEXT("rest_after_s"), bRestAfterFall ? Number(RestAfterFallS) : Null());
	FallJson->SetField(TEXT("distance_cm"), bWentDown ? Number(FallWay.Size2D()) : Null());
	FallJson->SetField(TEXT("direction_deg"), bWentDown ? Number(FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(FallWay.Y, FallWay.X)) + 360.0, 360.0)) : Null());
	// R3, step 1: what the first fall's sense foresaw (USandboxBodyController::GetFallSense), against what happened.
	Trackers->FallSense.Write(*FallJson);
	// L5, step 1 (fall.sign_outside_cm): the sign of a fall before it is called one, as measured.
	{
		const USandboxBodyController::FFallSignView& Sign = Controller->GetFallSignView();
		const TSharedRef<FJsonObject> SignJson = MakeShared<FJsonObject>();
		SignJson->SetNumberField(TEXT("signs"), Sign.Signs);
		TArray<TSharedPtr<FJsonValue>> Leads;
		for (const double Lead : Sign.LeadS)
		{
			Leads.Add(Number(Lead));
		}
		SignJson->SetArrayField(TEXT("lead_s"), Leads);
		SignJson->SetNumberField(TEXT("falls_without"), Sign.FallsWithout);
		SignJson->SetNumberField(TEXT("stood"), Sign.Stood);
		FallJson->SetObjectField(TEXT("sign"), SignJson);
	}
	// R3 (items a to f, docs/recon/r3_plan.md): what the controller's last fall run did, when one ran (read only).
	if (Controller->GetFallRunCount() > 0)
	{
		const TSharedRef<FJsonObject> RunJson = MakeShared<FJsonObject>();
		RunJson->SetNumberField(TEXT("runs"), Controller->GetFallRunCount());
		RunJson->SetNumberField(TEXT("start_time_to_impact_s"), Controller->GetFallRunStartTimeToImpactS());
		RunJson->SetNumberField(TEXT("turn_side"), Controller->GetFallRunTurnSide());
		RunJson->SetNumberField(TEXT("arms_caught"), Controller->GetFallRunArmsCaught());
		RunJson->SetNumberField(TEXT("hits_while_catching"), Controller->GetFallRunHitsWhileCatching());
		RunJson->SetBoolField(TEXT("held_while_catching"), Controller->GetFallRunHeldWhileCatching());
		const TCHAR* const Sides[2] = { TEXT("left"), TEXT("right") };
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const double TouchS = Controller->GetFallRunTouchS(Side);
			RunJson->SetField(FString::Printf(TEXT("hand_%s_touch_s"), Sides[Side]), TouchS >= 0.0 ? Number(TouchS - Controller->GetFallRunStartS()) : Null());
			const double PalmDeg = Controller->GetFallRunPalmToFloorDeg(Side);
			RunJson->SetField(FString::Printf(TEXT("palm_%s_to_floor_deg"), Sides[Side]), PalmDeg >= 0.0 ? Number(PalmDeg) : Null());
			const double ElbowDeg = Controller->GetFallRunElbowAtTouchDeg(Side);
			RunJson->SetField(FString::Printf(TEXT("elbow_%s_at_touch_deg"), Sides[Side]), ElbowDeg >= 0.0 ? Number(ElbowDeg) : Null());
			// The arm's reach (7 December 2026): the wrist's gap to its catch target as the catch began, its least and as the reach
			// ended, cm, and how long it reached, s.
			double GapStartCm = -1.0, GapMinCm = -1.0, GapEndCm = -1.0, ReachStartS = -1.0, ReachEndS = -1.0;
			Controller->GetFallRunReach(Side, GapStartCm, GapMinCm, GapEndCm, ReachStartS, ReachEndS);
			RunJson->SetField(FString::Printf(TEXT("reach_%s_gap_start_cm"), Sides[Side]), GapStartCm >= 0.0 ? Number(GapStartCm) : Null());
			RunJson->SetField(FString::Printf(TEXT("reach_%s_gap_min_cm"), Sides[Side]), GapMinCm >= 0.0 ? Number(GapMinCm) : Null());
			RunJson->SetField(FString::Printf(TEXT("reach_%s_gap_end_cm"), Sides[Side]), GapEndCm >= 0.0 ? Number(GapEndCm) : Null());
			RunJson->SetField(FString::Printf(TEXT("reach_%s_s"), Sides[Side]), ReachStartS >= 0.0 && ReachEndS >= ReachStartS ? Number(ReachEndS - ReachStartS) : Null());
			double TargetZ = 0.0, WristZ = 0.0;
			Controller->GetFallRunReachHeights(Side, TargetZ, WristZ);
			RunJson->SetField(FString::Printf(TEXT("reach_%s_target_end_z_cm"), Sides[Side]), GapEndCm >= 0.0 ? Number(TargetZ) : Null());
			RunJson->SetField(FString::Printf(TEXT("reach_%s_wrist_end_z_cm"), Sides[Side]), GapEndCm >= 0.0 ? Number(WristZ) : Null());
		}
		FallJson->SetObjectField(TEXT("r3"), RunJson);
	}
	Natural.WriteFall(*FallJson);
	ControlJson->SetObjectField(TEXT("fall"), FallJson);
}

void UScenarioRunnerSubsystem::WriteContactsJson(const FFinishState& S, const TSharedRef<FJsonObject>& ControlJson)
{
	const auto& Controller = S.Controller;
	// What the body took from contacts with other simulated bodies: the hits it could feel.
	ControlJson->SetNumberField(TEXT("contact_impulse_ns"), Controller->GetContactImpulseNs());
	ControlJson->SetNumberField(TEXT("contact_reports"), Controller->GetContactReportCount());
	ControlJson->SetNumberField(TEXT("double_overs"), Controller->GetDoubleOverCount());
	ControlJson->SetNumberField(TEXT("max_belly_hit_ns"), Controller->GetMaxBellyHitNs());
	if (Controller->GetWeightMaxNm() > 0.0)
	{
		// The weight torques (muscles.<group>.weight_share): the largest, and the largest change of one in a frame.
		FName StepBone;
		double StepAtS = 0.0;
		const double StepNm = Controller->GetWeightStepMaxNm(StepBone, StepAtS);
		const TSharedRef<FJsonObject> WeightJson = MakeShared<FJsonObject>();
		WeightJson->SetBoolField(TEXT("on_at_end"), Controller->IsCarryingWeight());
		WeightJson->SetNumberField(TEXT("max_nm"), Controller->GetWeightMaxNm());
		WeightJson->SetNumberField(TEXT("step_max_nm"), StepNm);
		WeightJson->SetStringField(TEXT("step_max_joint"), StepBone.ToString());
		WeightJson->SetNumberField(TEXT("step_max_t"), StepAtS);
		WeightJson->SetNumberField(TEXT("held_share_at_end"), Controller->GetWeightHeld());
		ControlJson->SetObjectField(TEXT("weight"), WeightJson);
	}
	ControlJson->SetNumberField(TEXT("knockdowns"), Controller->GetKnockdownCount());
	// L2 (reactions.knee_give): how many times a knee gave to a blow from behind, and how many such blows felled the body.
	ControlJson->SetNumberField(TEXT("knee_gives"), Controller->GetKneeGiveCount());
	ControlJson->SetNumberField(TEXT("knee_fells"), Controller->GetKneeFellCount());
	// FR-46 (reactions.sweep_fell_from_ns): kicks from a side that swept a loaded lower leg from under the body.
	ControlJson->SetNumberField(TEXT("sweep_fells"), Controller->GetSweepFellCount());
	// The fastest a thing came at each lower leg (the kick's speed as the leg met it; read only).
	ControlJson->SetNumberField(TEXT("leg_comes_left_mps"), Controller->GetLegComesMaxMps(0));
	ControlJson->SetNumberField(TEXT("leg_comes_right_mps"), Controller->GetLegComesMaxMps(1));
	// The fastest a thing came at the head of the upright body (read only), and the knockdowns by that speed (reactions.knockdown_head_from_mps).
	ControlJson->SetNumberField(TEXT("head_comes_upright_mps"), Controller->GetHeadComesMaxMps());
	ControlJson->SetNumberField(TEXT("knockdowns_by_speed"), Controller->GetKnockdownBySpeedCount());
	// C47: every blow and push of the scenario, with how far the struck body went in the 0.2 s after it began.
	Trackers->Blows.Write(*ControlJson);
	ControlJson->SetNumberField(TEXT("max_head_hit_ns"), Controller->GetMaxHeadHitNs());

	// What the body told its listeners of: every hit and every change of state, in order.
	TArray<TSharedPtr<FJsonValue>> EventsJson;
	int32 HitEvents = 0;
	int32 GrabEvents = 0;
	for (const FSandboxBodyEvent& Event : Controller->GetEvents())
	{
		const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetNumberField(TEXT("t"), Event.TimeS);
		Entry->SetStringField(TEXT("state"), FSandboxBodyTuning::StateName(Event.State));
		if (Event.Type == ESandboxBodyEventType::Hit)
		{
			++HitEvents;
			Entry->SetStringField(TEXT("type"), TEXT("hit"));
			Entry->SetStringField(TEXT("bone"), Event.Bone.ToString());
			Entry->SetNumberField(TEXT("impulse_ns"), Event.ImpulseNs.Size());
		}
		else if (Event.Type == ESandboxBodyEventType::DoubledOver)
		{
			Entry->SetStringField(TEXT("type"), TEXT("double_over"));
			Entry->SetStringField(TEXT("bone"), Event.Bone.ToString());
			Entry->SetNumberField(TEXT("impulse_ns"), Event.ImpulseNs.Size());
		}
		else if (Event.Type == ESandboxBodyEventType::Grabbed || Event.Type == ESandboxBodyEventType::Released)
		{
			GrabEvents += Event.Type == ESandboxBodyEventType::Grabbed ? 1 : 0;
			Entry->SetStringField(TEXT("type"), Event.Type == ESandboxBodyEventType::Grabbed ? TEXT("grab") : TEXT("release"));
			Entry->SetStringField(TEXT("bone"), Event.Bone.ToString());
			Entry->SetStringField(TEXT("holder"), Event.Holder.ToString());
		}
		else
		{
			Entry->SetStringField(TEXT("type"), TEXT("state"));
			Entry->SetStringField(TEXT("previous_state"), FSandboxBodyTuning::StateName(Event.PreviousState));
			Entry->SetStringField(TEXT("reason"), Event.Reason);
		}
		EventsJson.Add(MakeShared<FJsonValueObject>(Entry));
	}
	ControlJson->SetNumberField(TEXT("hit_events"), HitEvents);
	ControlJson->SetNumberField(TEXT("grab_events"), GrabEvents);
	ControlJson->SetArrayField(TEXT("events"), EventsJson);
}
