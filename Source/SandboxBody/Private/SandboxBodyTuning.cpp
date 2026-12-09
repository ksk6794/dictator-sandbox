#include "SandboxBodyTuning.h"

#include "SandboxParamStore.h"
#include "SandboxCore.h"

namespace
{
	// States of the body that may carry tuning values of their own (docs/PRD.md, "States").
	const TCHAR* const StateNames[] = { TEXT("standing"), TEXT("flinch"), TEXT("stagger"), TEXT("falling"), TEXT("lying"), TEXT("get_up") };

	// Upper bounds that catch a slipped decimal point or a wrong unit, not physical limits: a human hip
	// reaches a few thousand N*m/rad only when fully braced.
	constexpr double MaxAngularStiffness = 20000.0;
	constexpr double MaxLinearStiffness = 200000.0;
	constexpr double MaxDampingS = 2.0;
	constexpr double MaxTorque = 5000.0;

	bool CheckRange(double Value, double Max, const TCHAR* Group, const TCHAR* Field, FString& OutError)
	{
		if (FMath::IsFinite(Value) && Value >= 0.0 && Value <= Max)
		{
			return true;
		}
		OutError = FString::Printf(TEXT("%s.%s = %g is outside 0..%g"), Group, Field, Value, Max);
		return false;
	}

	/** Calls Visitor(name, value) for every tunable number. TuningType is the tuning, const or not. */
	template <typename TuningType, typename VisitorType>
	void VisitValues(TuningType& Tuning, VisitorType&& Visitor)
	{
		const auto Muscle = [&Visitor](const TCHAR* Group, auto& Values)
		{
			Visitor(FString::Printf(TEXT("muscles.%s.stiffness_nm_per_rad"), Group), Values.StiffnessNmPerRad);
			Visitor(FString::Printf(TEXT("muscles.%s.damping_s"), Group), Values.DampingS);
			Visitor(FString::Printf(TEXT("muscles.%s.max_torque_nm"), Group), Values.MaxTorqueNm);
			Visitor(FString::Printf(TEXT("muscles.%s.pose_velocity_share"), Group), Values.PoseVelocityShare);
			Visitor(FString::Printf(TEXT("muscles.%s.weight_share"), Group), Values.WeightShare);
		};
		const auto Assist = [&Visitor](const TCHAR* Group, auto& Values)
		{
			Visitor(FString::Printf(TEXT("assist.%s.horizontal_n_per_m"), Group), Values.HorizontalNPerM);
			Visitor(FString::Printf(TEXT("assist.%s.vertical_n_per_m"), Group), Values.VerticalNPerM);
			Visitor(FString::Printf(TEXT("assist.%s.angular_nm_per_rad"), Group), Values.AngularNmPerRad);
			Visitor(FString::Printf(TEXT("assist.%s.damping_s"), Group), Values.DampingS);
			Visitor(FString::Printf(TEXT("assist.%s.max_torque_nm"), Group), Values.MaxTorqueNm);
			Visitor(FString::Printf(TEXT("assist.%s.max_force_n"), Group), Values.MaxForceN);
		};
		Muscle(TEXT("spine"), Tuning.Spine);
		Muscle(TEXT("neck"), Tuning.Neck);
		Muscle(TEXT("arms"), Tuning.Arms);
		Muscle(TEXT("legs"), Tuning.Legs);
		Muscle(TEXT("toes"), Tuning.Toes);
		Visitor(FString(TEXT("muscles.weight_follow_s")), Tuning.Weight.FollowS);
		Visitor(FString(TEXT("muscles.weight_legs_by")), Tuning.Weight.LegsBy);
		Visitor(FString(TEXT("balance.ankle_as_torque")), Tuning.Weight.AnkleAsTorque);
		for (int32 Kind = 0; Kind < SandboxJointKindCount; ++Kind)
		{
			Visitor(FString::Printf(TEXT("muscles.joints.%s.stiffness_scale"), SandboxJointKinds[Kind]), Tuning.Joints[Kind].StiffnessScale);
			Visitor(FString::Printf(TEXT("muscles.joints.%s.damping_scale"), SandboxJointKinds[Kind]), Tuning.Joints[Kind].DampingScale);
			Visitor(FString::Printf(TEXT("muscles.joints.%s.max_torque_scale"), SandboxJointKinds[Kind]), Tuning.Joints[Kind].MaxTorqueScale);
		}
		{
			static const TCHAR* const Levels[SandboxToneCount] = { TEXT("limp"), TEXT("relaxed"), TEXT("ready"), TEXT("braced") };
			static const TCHAR* const Groups[5] = { TEXT("spine"), TEXT("neck"), TEXT("arms"), TEXT("legs"), TEXT("toes") };
			for (int32 Level = 0; Level < SandboxToneCount; ++Level)
			{
				for (int32 Group = 0; Group < 5; ++Group)
				{
					Visitor(FString::Printf(TEXT("tone.%s.%s.stiffness"), Levels[Level], Groups[Group]), Tuning.Tone.Stiffness[Level][Group]);
					Visitor(FString::Printf(TEXT("tone.%s.%s.damping"), Levels[Level], Groups[Group]), Tuning.Tone.Damping[Level][Group]);
				}
			}
			for (int32 Group = 0; Group < 5; ++Group)
			{
				Visitor(FString::Printf(TEXT("tone.standing.%s"), Groups[Group]), Tuning.Tone.Standing[Group]);
			}
			Visitor(FString(TEXT("tone.rise_s")), Tuning.Tone.RiseS);
			Visitor(FString(TEXT("tone.brace_from_ns")), Tuning.Tone.BraceFromNs);
			Visitor(FString(TEXT("tone.brace_delay_s")), Tuning.Tone.BraceDelayS);
			Visitor(FString(TEXT("tone.brace_hold_s")), Tuning.Tone.BraceHoldS);
			Visitor(FString(TEXT("tone.upright_only")), Tuning.Tone.UprightOnly);
			Visitor(FString(TEXT("tone.relaxed_calm_only")), Tuning.Tone.RelaxedCalmOnly);
			Visitor(FString(TEXT("tone.fall_s")), Tuning.Tone.FallS);
			for (int32 Kind = 0; Kind < SandboxJointKindCount; ++Kind)
			{
				Visitor(FString::Printf(TEXT("tone.relaxed_joints.%s.stiffness"), SandboxJointKinds[Kind]), Tuning.Tone.RelaxedJointStiffness[Kind]);
				Visitor(FString::Printf(TEXT("tone.relaxed_joints.%s.damping"), SandboxJointKinds[Kind]), Tuning.Tone.RelaxedJointDamping[Kind]);
				Visitor(FString::Printf(TEXT("tone.relaxed_joints.%s.max_torque"), SandboxJointKinds[Kind]), Tuning.Tone.RelaxedJointMaxTorque[Kind]);
			}
		}
		Visitor(FString(TEXT("perception.enabled")), Tuning.Perception.Enabled);
		Visitor(FString(TEXT("perception.view_half_angle_deg")), Tuning.Perception.ViewHalfAngleDeg);
		Visitor(FString(TEXT("perception.notice_s")), Tuning.Perception.NoticeS);
		Visitor(FString(TEXT("perception.threat_speed_mps")), Tuning.Perception.ThreatSpeedMps);
		Visitor(FString(TEXT("perception.threat_time_s")), Tuning.Perception.ThreatTimeS);
		Visitor(FString(TEXT("perception.threat_near_cm")), Tuning.Perception.ThreatNearCm);
		Visitor(FString(TEXT("perception.head_radius_cm")), Tuning.Perception.HeadRadiusCm);
		Visitor(FString(TEXT("perception.trunk_radius_cm")), Tuning.Perception.TrunkRadiusCm);
		Visitor(FString(TEXT("perception.thing_radius_cm")), Tuning.Perception.ThingRadiusCm);
		Visitor(FString(TEXT("perception.gaze")), Tuning.Perception.Gaze);
		Visitor(FString(TEXT("perception.gaze_head_share")), Tuning.Perception.GazeHeadShare);
		Visitor(FString(TEXT("perception.gaze_speed_dps")), Tuning.Perception.GazeSpeedDps);
		Visitor(FString(TEXT("perception.gaze_max_yaw_deg")), Tuning.Perception.GazeMaxYawDeg);
		Visitor(FString(TEXT("perception.gaze_max_pitch_deg")), Tuning.Perception.GazeMaxPitchDeg);
		Visitor(FString(TEXT("perception.gaze_dwell_s")), Tuning.Perception.GazeDwellS);
		Visitor(FString(TEXT("perception.gaze_move_mps")), Tuning.Perception.GazeMoveMps);
		Visitor(FString(TEXT("perception.gaze_rise_s")), Tuning.Perception.GazeRiseS);
		Visitor(FString(TEXT("perception.anticipate")), Tuning.Perception.Anticipate);
		Visitor(FString(TEXT("perception.react_s")), Tuning.Perception.ReactS);
		Visitor(FString(TEXT("perception.anticipate_hold_s")), Tuning.Perception.AnticipateHoldS);
		Visitor(FString(TEXT("perception.anticipate_near")), Tuning.Perception.AnticipateNear);
		Visitor(FString(TEXT("perception.anticipate_pose_s")), Tuning.Perception.AnticipatePoseS);
		Visitor(FString(TEXT("perception.guard")), Tuning.Perception.Guard);
		Visitor(FString(TEXT("perception.guard_time_s")), Tuning.Perception.GuardTimeS);
		Visitor(FString(TEXT("perception.guard_reach_cm")), Tuning.Perception.GuardReachCm);
		Visitor(FString(TEXT("perception.guard_hold_s")), Tuning.Perception.GuardHoldS);
		Visitor(FString(TEXT("perception.guard_blend_s")), Tuning.Perception.GuardBlendS);
		Visitor(FString(TEXT("perception.guard_both")), Tuning.Perception.GuardBoth);
		Visitor(FString(TEXT("perception.guard_near_cm")), Tuning.Perception.GuardNearCm);
		Visitor(FString(TEXT("perception.guard_spread_cm")), Tuning.Perception.GuardSpreadCm);
		Visitor(FString(TEXT("perception.guard_up_cm")), Tuning.Perception.GuardUpCm);
		Visitor(FString(TEXT("perception.guard_palm_share")), Tuning.Perception.GuardPalmShare);
		Visitor(FString(TEXT("perception.guard_graded")), Tuning.Perception.GuardGraded);
		Visitor(FString(TEXT("perception.guard_things")), Tuning.Perception.GuardThings);
		Visitor(FString(TEXT("perception.guard_ready_far_cm")), Tuning.Perception.GuardReadyFarCm);
		Visitor(FString(TEXT("perception.guard_ready_near_cm")), Tuning.Perception.GuardReadyNearCm);
		Visitor(FString(TEXT("perception.guard_face_far_cm")), Tuning.Perception.GuardFaceFarCm);
		Visitor(FString(TEXT("perception.guard_face_near_cm")), Tuning.Perception.GuardFaceNearCm);
		Visitor(FString(TEXT("perception.guard_ready_fore_cm")), Tuning.Perception.GuardReadyForeCm);
		Visitor(FString(TEXT("perception.guard_ready_up_cm")), Tuning.Perception.GuardReadyUpCm);
		Visitor(FString(TEXT("perception.guard_ready_spread_cm")), Tuning.Perception.GuardReadySpreadCm);
		Visitor(FString(TEXT("perception.guard_face_fore_cm")), Tuning.Perception.GuardFaceForeCm);
		Visitor(FString(TEXT("perception.guard_face_down_cm")), Tuning.Perception.GuardFaceDownCm);
		Visitor(FString(TEXT("perception.guard_face_spread_cm")), Tuning.Perception.GuardFaceSpreadCm);
		Visitor(FString(TEXT("perception.guard_rise_s")), Tuning.Perception.GuardRiseS);
		Visitor(FString(TEXT("perception.guard_fall_s")), Tuning.Perception.GuardFallS);
		Visitor(FString(TEXT("perception.guard_fist_grip")), Tuning.Perception.GuardFistGrip);
		Visitor(FString(TEXT("perception.guard_graded_palm_share")), Tuning.Perception.GuardGradedPalmShare);
		Visitor(FString(TEXT("perception.guard_graded_fist_share")), Tuning.Perception.GuardGradedFistShare);
		Visitor(FString(TEXT("perception.guard_graded_start")), Tuning.Perception.GuardGradedStart);
		Visitor(FString(TEXT("perception.guard_rest_arm_share")), Tuning.Perception.GuardRestArmShare);
		Visitor(FString(TEXT("perception.guard_rest_fore_cm")), Tuning.Perception.GuardRestForeCm);
		Visitor(FString(TEXT("perception.guard_rest_out_cm")), Tuning.Perception.GuardRestOutCm);
		Visitor(FString(TEXT("perception.guard_rest_kept")), Tuning.Perception.GuardRestKept);
		Visitor(FString(TEXT("perception.guard_elbow_out")), Tuning.Perception.GuardElbowOut);
		Visitor(FString(TEXT("perception.guard_elbow_back")), Tuning.Perception.GuardElbowBack);
		Visitor(FString(TEXT("perception.guard_elbow_down")), Tuning.Perception.GuardElbowDown);
		// R10 (docs/recon/r10_plan.md): fear (step 4), staying down and lowering (step 5).
		Visitor(FString(TEXT("behaviour.fear")), Tuning.Behaviour.Fear);
		Visitor(FString(TEXT("behaviour.fear_per_ns")), Tuning.Behaviour.FearPerNs);
		Visitor(FString(TEXT("behaviour.fear_per_threat")), Tuning.Behaviour.FearPerThreat);
		Visitor(FString(TEXT("behaviour.fear_fade_s")), Tuning.Behaviour.FearFadeS);
		Visitor(FString(TEXT("behaviour.stay_down")), Tuning.Behaviour.StayDown);
		Visitor(FString(TEXT("behaviour.fear_stay_down")), Tuning.Behaviour.FearStayDown);
		Visitor(FString(TEXT("behaviour.near_cm")), Tuning.Behaviour.NearCm);
		Visitor(FString(TEXT("behaviour.near_margin_cm")), Tuning.Behaviour.NearMarginCm);
		Visitor(FString(TEXT("behaviour.lower_rate")), Tuning.Behaviour.LowerRate);
		Visitor(FString(TEXT("behaviour.lower_turn_s")), Tuning.Behaviour.LowerTurnS);
		Visitor(FString(TEXT("behaviour.lower_max_mps")), Tuning.Behaviour.LowerMaxMps);
		Visitor(FString(TEXT("behaviour.lower_release_s")), Tuning.Behaviour.LowerReleaseS);
		Visitor(FString(TEXT("behaviour.commands")), Tuning.Behaviour.Commands);
		Visitor(FString(TEXT("behaviour.command_tries")), Tuning.Behaviour.CommandTries);
		Visitor(FString(TEXT("behaviour.command_react_s")), Tuning.Behaviour.CommandReactS);
		Visitor(FString(TEXT("behaviour.command_cover_react")), Tuning.Behaviour.CommandCoverReact);
		Visitor(FString(TEXT("behaviour.protect")), Tuning.Behaviour.Protect);
		Visitor(FString(TEXT("behaviour.protect_from_head_ns")), Tuning.Behaviour.ProtectFromHeadNs);
		Visitor(FString(TEXT("behaviour.protect_from_ns")), Tuning.Behaviour.ProtectFromNs);
		Visitor(FString(TEXT("behaviour.protect_hold_s")), Tuning.Behaviour.ProtectHoldS);
		Visitor(FString(TEXT("behaviour.protect_blend_s")), Tuning.Behaviour.ProtectBlendS);
		Visitor(FString(TEXT("behaviour.protect_held_leg")), Tuning.Behaviour.ProtectHeldLeg);
		Visitor(FString(TEXT("behaviour.protect_leg_wait_s")), Tuning.Behaviour.ProtectLegWaitS);
		Visitor(FString(TEXT("behaviour.protect_spine_nm_per_rad")), Tuning.Behaviour.ProtectSpineNmPerRad);
		Visitor(FString(TEXT("behaviour.protect_neck_nm_per_rad")), Tuning.Behaviour.ProtectNeckNmPerRad);
		Visitor(FString(TEXT("behaviour.protect_arms_nm_per_rad")), Tuning.Behaviour.ProtectArmsNmPerRad);
		Visitor(FString(TEXT("behaviour.protect_legs_nm_per_rad")), Tuning.Behaviour.ProtectLegsNmPerRad);
		Visitor(FString(TEXT("behaviour.protect_damping_s")), Tuning.Behaviour.ProtectDampingS);
		Visitor(FString(TEXT("behaviour.give_hand")), Tuning.Behaviour.GiveHand);
		Visitor(FString(TEXT("behaviour.offer_s")), Tuning.Behaviour.OfferS);
		Visitor(FString(TEXT("behaviour.offer_reach_cm")), Tuning.Behaviour.OfferReachCm);
		Visitor(FString(TEXT("behaviour.offer_open_grip")), Tuning.Behaviour.OfferOpenGrip);
		Visitor(FString(TEXT("behaviour.offer_blend_s")), Tuning.Behaviour.OfferBlendS);
		Visitor(FString(TEXT("behaviour.offer_arms_nm_per_rad")), Tuning.Behaviour.OfferArmsNmPerRad);
		Visitor(FString(TEXT("behaviour.offer_damping_s")), Tuning.Behaviour.OfferDampingS);
		Visitor(FString(TEXT("behaviour.offer_along_deg")), Tuning.Behaviour.OfferAlongDeg);
		Visitor(FString(TEXT("behaviour.offer_turn_back_cm")), Tuning.Behaviour.OfferTurnBackCm);
		Visitor(FString(TEXT("behaviour.struggle")), Tuning.Behaviour.Struggle);
		Visitor(FString(TEXT("life.stir")), Tuning.Life.Stir);
		Visitor(FString(TEXT("life.stir_per_ns")), Tuning.Life.StirPerNs);
		Visitor(FString(TEXT("life.stir_stagger")), Tuning.Life.StirStagger);
		Visitor(FString(TEXT("life.stir_fall")), Tuning.Life.StirFall);
		Visitor(FString(TEXT("life.stir_getup")), Tuning.Life.StirGetUp);
		Visitor(FString(TEXT("life.stir_fade_s")), Tuning.Life.StirFadeS);
		Visitor(FString(TEXT("life.stir_breath")), Tuning.Life.StirBreath);
		Visitor(FString(TEXT("life.stir_stoop")), Tuning.Life.StirStoop);
		Visitor(FString(TEXT("life.stir_in_s")), Tuning.Life.StirInS);
		Visitor(FString(TEXT("life.stir_glance_from")), Tuning.Life.StirGlanceFrom);
		Visitor(FString(TEXT("life.stir_glance_every_s")), Tuning.Life.StirGlanceEveryS);
		Visitor(FString(TEXT("life.stir_glance_s")), Tuning.Life.StirGlanceS);
		Visitor(FString(TEXT("life.head_level")), Tuning.Life.HeadLevel);
		Visitor(FString(TEXT("life.head_level_max_deg")), Tuning.Life.HeadLevelMaxDeg);
		Visitor(FString(TEXT("life.head_level_follow_s")), Tuning.Life.HeadLevelFollowS);
		Visitor(FString(TEXT("life.head_level_in_s")), Tuning.Life.HeadLevelInS);
		Visitor(FString(TEXT("life.head_level_out_s")), Tuning.Life.HeadLevelOutS);
		Visitor(FString(TEXT("life.idle_look")), Tuning.Life.IdleLook);
		Visitor(FString(TEXT("life.idle_after_s")), Tuning.Life.IdleAfterS);
		Visitor(FString(TEXT("life.idle_look_every_s")), Tuning.Life.IdleLookEveryS);
		Visitor(FString(TEXT("life.idle_look_every_more_s")), Tuning.Life.IdleLookEveryMoreS);
		Visitor(FString(TEXT("life.idle_look_yaw_deg")), Tuning.Life.IdleLookYawDeg);
		Visitor(FString(TEXT("life.idle_look_pitch_deg")), Tuning.Life.IdleLookPitchDeg);
		Visitor(FString(TEXT("life.idle_look_s")), Tuning.Life.IdleLookS);
		Visitor(FString(TEXT("life.idle_shift")), Tuning.Life.IdleShift);
		Visitor(FString(TEXT("life.idle_shift_cm")), Tuning.Life.IdleShiftCm);
		Visitor(FString(TEXT("life.idle_shift_every_s")), Tuning.Life.IdleShiftEveryS);
		Visitor(FString(TEXT("life.idle_shift_every_more_s")), Tuning.Life.IdleShiftEveryMoreS);
		Visitor(FString(TEXT("life.idle_shift_in_s")), Tuning.Life.IdleShiftInS);
		Visitor(FString(TEXT("life.hold_look")), Tuning.Life.HoldLook);
		Visitor(FString(TEXT("life.hold_look_delay_s")), Tuning.Life.HoldLookDelayS);
		Visitor(FString(TEXT("life.hold_look_s")), Tuning.Life.HoldLookS);
		Visitor(FString(TEXT("life.hold_look_away_s")), Tuning.Life.HoldLookAwayS);
		Visitor(FString(TEXT("life.hold_hand")), Tuning.Life.HoldHand);
		Visitor(FString(TEXT("life.hold_hand_delay_s")), Tuning.Life.HoldHandDelayS);
		Visitor(FString(TEXT("life.hold_hand_s")), Tuning.Life.HoldHandS);
		Visitor(FString(TEXT("life.hurt_leg")), Tuning.Life.HurtLeg);
		Visitor(FString(TEXT("life.hurt_leg_from_ns")), Tuning.Life.HurtLegFromNs);
		Visitor(FString(TEXT("life.hurt_leg_s")), Tuning.Life.HurtLegS);
		Visitor(FString(TEXT("life.hurt_leg_cm")), Tuning.Life.HurtLegCm);
		Visitor(FString(TEXT("life.hurt_leg_palm_delay_s")), Tuning.Life.HurtLegPalmDelayS);
		Visitor(FString(TEXT("life.hurt_leg_palm_s")), Tuning.Life.HurtLegPalmS);
		Visitor(FString(TEXT("life.arm_pull")), Tuning.Life.ArmPull);
		Visitor(FString(TEXT("life.arm_pull_delay_s")), Tuning.Life.ArmPullDelayS);
		Visitor(FString(TEXT("life.arm_pull_s")), Tuning.Life.ArmPullS);
		Visitor(FString(TEXT("life.arm_pull_rest_s")), Tuning.Life.ArmPullRestS);
		Visitor(FString(TEXT("life.arm_pull_in_s")), Tuning.Life.ArmPullInS);
		Visitor(FString(TEXT("life.arm_pull_max_n")), Tuning.Life.ArmPullMaxN);
		Visitor(FString(TEXT("life.stagger_hands")), Tuning.Life.StaggerHands);
		Visitor(FString(TEXT("life.hurt_trunk")), Tuning.Life.HurtTrunk);
		Visitor(FString(TEXT("life.hurt_trunk_from_ns")), Tuning.Life.HurtTrunkFromNs);
		Visitor(FString(TEXT("life.hurt_trunk_delay_s")), Tuning.Life.HurtTrunkDelayS);
		Visitor(FString(TEXT("life.hurt_trunk_within_s")), Tuning.Life.HurtTrunkWithinS);
		Visitor(FString(TEXT("life.hurt_trunk_s")), Tuning.Life.HurtTrunkS);
		Visitor(FString(TEXT("life.hurt_trunk_lying")), Tuning.Life.HurtTrunkLying);
		Visitor(FString(TEXT("life.hurt_trunk_lying_from_ns")), Tuning.Life.HurtTrunkLyingFromNs);
		Visitor(FString(TEXT("life.press_look")), Tuning.Life.PressLook);
		Visitor(FString(TEXT("life.prone_turn")), Tuning.Life.ProneTurn);
		Visitor(FString(TEXT("life.prone_turn_after_s")), Tuning.Life.ProneTurnAfterS);
		Visitor(FString(TEXT("life.prone_turn_yaw_deg")), Tuning.Life.ProneTurnYawDeg);
		Visitor(FString(TEXT("life.prone_turn_dps")), Tuning.Life.ProneTurnDps);
		Visitor(FString(TEXT("life.prone_legs")), Tuning.Life.ProneLegs);
		Visitor(FString(TEXT("life.prone_legs_share")), Tuning.Life.ProneLegsShare);
		Visitor(FString(TEXT("life.press_look_from_n")), Tuning.Life.PressLookFromN);
		Visitor(FString(TEXT("life.command_look")), Tuning.Life.CommandLook);
		Visitor(FString(TEXT("life.command_look_s")), Tuning.Life.CommandLookS);
		Visitor(FString(TEXT("life.vary")), Tuning.Life.Vary);
		Visitor(FString(TEXT("life.vary_flinch")), Tuning.Life.VaryFlinch);
		Visitor(FString(TEXT("life.vary_arms")), Tuning.Life.VaryArms);
		Visitor(FString(TEXT("life.vary_times")), Tuning.Life.VaryTimes);
		Visitor(FString(TEXT("life.vary_in_s")), Tuning.Life.VaryInS);
		Visitor(FString(TEXT("life.cover_tire")), Tuning.Life.CoverTire);
		Visitor(FString(TEXT("life.cover_tire_after_s")), Tuning.Life.CoverTireAfterS);
		Visitor(FString(TEXT("life.cover_tire_in_s")), Tuning.Life.CoverTireInS);
		Visitor(FString(TEXT("life.cover_tire_share")), Tuning.Life.CoverTireShare);
		Visitor(FString(TEXT("life.cover_peek")), Tuning.Life.CoverPeek);
		Visitor(FString(TEXT("life.cover_peek_after_s")), Tuning.Life.CoverPeekAfterS);
		Visitor(FString(TEXT("life.cover_peek_every_min_s")), Tuning.Life.CoverPeekEveryMinS);
		Visitor(FString(TEXT("life.cover_peek_every_max_s")), Tuning.Life.CoverPeekEveryMaxS);
		Visitor(FString(TEXT("life.cover_peek_s")), Tuning.Life.CoverPeekS);
		Visitor(FString(TEXT("life.cover_peek_in_s")), Tuning.Life.CoverPeekInS);
		Visitor(FString(TEXT("life.cover_peek_yaw_deg")), Tuning.Life.CoverPeekYawDeg);
		Visitor(FString(TEXT("life.cover_peek_pitch_deg")), Tuning.Life.CoverPeekPitchDeg);
		Visitor(FString(TEXT("life.lie_rest")), Tuning.Life.LieRest);
		Visitor(FString(TEXT("life.lie_rest_after_s")), Tuning.Life.LieRestAfterS);
		Visitor(FString(TEXT("life.lie_rest_blend_s")), Tuning.Life.LieRestBlendS);
		Visitor(FString(TEXT("life.lie_rest_hold_s")), Tuning.Life.LieRestHoldS);
		Visitor(FString(TEXT("life.lie_rest_legs_nm_per_rad")), Tuning.Life.LieRestLegsNmPerRad);
		Visitor(FString(TEXT("life.lie_rest_arms_nm_per_rad")), Tuning.Life.LieRestArmsNmPerRad);
		Visitor(FString(TEXT("life.lie_rest_damping_s")), Tuning.Life.LieRestDampingS);
		Visitor(FString(TEXT("life.supine_arms")), Tuning.Life.SupineArms);
		Visitor(FString(TEXT("life.supine_arms_nm_per_rad")), Tuning.Life.SupineArmsNmPerRad);
		Visitor(FString(TEXT("life.supine_arms_damping_s")), Tuning.Life.SupineArmsDampingS);
		Visitor(FString(TEXT("life.supine_arms_hold_s")), Tuning.Life.SupineArmsHoldS);
		Visitor(FString(TEXT("life.supine_arms_yield")), Tuning.Life.SupineArmsYield);
		Visitor(FString(TEXT("life.fall_step")), Tuning.Life.FallStep);
		Visitor(FString(TEXT("life.fall_step_in_s")), Tuning.Life.FallStepInS);
		Visitor(FString(TEXT("life.fall_step_out_s")), Tuning.Life.FallStepOutS);
		Visitor(FString(TEXT("life.rise_pace")), Tuning.Life.RisePace);
		Visitor(FString(TEXT("life.rise_pace_rise_mps")), Tuning.Life.RisePaceRiseMps);
		Visitor(FString(TEXT("life.rise_pace_foot_mps")), Tuning.Life.RisePaceFootMps);
		Visitor(FString(TEXT("life.rise_pace_min")), Tuning.Life.RisePaceMin);
		Visitor(FString(TEXT("life.rise_end_s")), Tuning.Life.RiseEndS);
		Visitor(FString(TEXT("life.rise_end_rate")), Tuning.Life.RiseEndRate);
		Visitor(FString(TEXT("life.rise_hit")), Tuning.Life.RiseHit);
		Visitor(FString(TEXT("life.rise_hit_from_ns")), Tuning.Life.RiseHitFromNs);
		Visitor(FString(TEXT("life.rise_hit_pause_s")), Tuning.Life.RiseHitPauseS);
		Visitor(FString(TEXT("life.rise_hit_back_s")), Tuning.Life.RiseHitBackS);
		Visitor(FString(TEXT("life.arm_swing")), Tuning.Life.ArmSwing);
		Visitor(FString(TEXT("life.arm_swing_in_s")), Tuning.Life.ArmSwingInS);
		Visitor(FString(TEXT("life.regroup_soon")), Tuning.Life.RegroupSoon);
		Visitor(FString(TEXT("life.regroup_soon_wait_s")), Tuning.Life.RegroupSoonWaitS);
		Visitor(FString(TEXT("life.regroup_soon_within_s")), Tuning.Life.RegroupSoonWithinS);
		Visitor(FString(TEXT("life.regroup_soon_max_cm")), Tuning.Life.RegroupSoonMaxCm);
		Visitor(FString(TEXT("life.pull_foot_out_cm")), Tuning.Life.PullFootOutCm);
		Visitor(FString(TEXT("life.pull_foot_out_after_s")), Tuning.Life.PullFootOutAfterS);
		Visitor(FString(TEXT("life.regroup_shift_min_s")), Tuning.Life.RegroupShiftMinS);
		Visitor(FString(TEXT("life.neck_reflex_forward_mps")), Tuning.Life.NeckReflexForwardMps);
		Visitor(FString(TEXT("life.hurt_palm_tilt_deg")), Tuning.Life.HurtPalmTiltDeg);
		Visitor(FString(TEXT("life.hurt_leg_reach_share")), Tuning.Life.HurtLegReachShare);
		Visitor(FString(TEXT("life.hurt_trunk_elbow_out")), Tuning.Life.HurtTrunkElbowOut);
		Visitor(FString(TEXT("life.hurt_trunk_elbow_fore")), Tuning.Life.HurtTrunkElbowFore);
		Visitor(FString(TEXT("life.hurt_trunk_elbow_down")), Tuning.Life.HurtTrunkElbowDown);
		Visitor(FString(TEXT("life.hurt_leg_bend")), Tuning.Life.HurtLegBend);
		Visitor(FString(TEXT("life.hurt_leg_turn")), Tuning.Life.HurtLegTurn);
		Visitor(FString(TEXT("life.hurt_leg_tilt_deg")), Tuning.Life.HurtLegTiltDeg);
		Visitor(FString(TEXT("life.hurt_leg_bend_in_s")), Tuning.Life.HurtLegBendInS);
		Visitor(FString(TEXT("life.hurt_leg_bend_out_s")), Tuning.Life.HurtLegBendOutS);
		Visitor(FString(TEXT("life.lead_fall")), Tuning.Life.LeadFall);
		Visitor(FString(TEXT("life.follow_lifted_s")), Tuning.Life.FollowLiftedS);
		Visitor(FString(TEXT("life.follow_lifted_time_s")), Tuning.Life.FollowLiftedTimeS);
		Visitor(FString(TEXT("life.follow_lifted_lift_cm")), Tuning.Life.FollowLiftedLiftCm);
		Visitor(FString(TEXT("life.follow_lifted_below_n")), Tuning.Life.FollowLiftedBelowN);
		Visitor(FString(TEXT("life.follow_lifted_wide_cm")), Tuning.Life.FollowLiftedWideCm);
		Visitor(FString(TEXT("life.straddle_side_cm")), Tuning.Life.StraddleSideCm);
		Visitor(FString(TEXT("life.straddle_fore_cm")), Tuning.Life.StraddleForeCm);
		Visitor(FString(TEXT("life.straddle_below_ns")), Tuning.Life.StraddleBelowNs);
		Visitor(FString(TEXT("life.neck_reflex")), Tuning.Life.NeckReflex);
		Visitor(FString(TEXT("life.neck_reflex_after_head_hit_s")), Tuning.Life.NeckReflexAfterHeadHitS);
		Visitor(FString(TEXT("life.neck_reflex_from_deg")), Tuning.Life.NeckReflexFromDeg);
		Visitor(FString(TEXT("life.neck_reflex_full_deg")), Tuning.Life.NeckReflexFullDeg);
		Visitor(FString(TEXT("life.neck_reflex_stiffness")), Tuning.Life.NeckReflexStiffness);
		Visitor(FString(TEXT("life.neck_reflex_damping")), Tuning.Life.NeckReflexDamping);
		Visitor(FString(TEXT("behaviour.breath")), Tuning.Behaviour.Breath);
		Visitor(FString(TEXT("behaviour.breath_rest_per_min")), Tuning.Behaviour.BreathRestPerMin);
		Visitor(FString(TEXT("behaviour.breath_effort_per_min")), Tuning.Behaviour.BreathEffortPerMin);
		Visitor(FString(TEXT("behaviour.breath_settle_s")), Tuning.Behaviour.BreathSettleS);
		Visitor(FString(TEXT("behaviour.breath_effort_depth")), Tuning.Behaviour.BreathEffortDepth);
		Visitor(FString(TEXT("behaviour.breath_in_s")), Tuning.Behaviour.BreathInS);
		Visitor(FString(TEXT("behaviour.breath_after_s")), Tuning.Behaviour.BreathAfterS);
		Visitor(FString(TEXT("behaviour.breath_front")), Tuning.Behaviour.BreathFront);
		Visitor(FString(TEXT("behaviour.breath_front_from_deg")), Tuning.Behaviour.BreathFrontFromDeg);
		Visitor(FString(TEXT("behaviour.breath_front_full_deg")), Tuning.Behaviour.BreathFrontFullDeg);
		Visitor(FString(TEXT("behaviour.breath_front_turn_s")), Tuning.Behaviour.BreathFrontTurnS);
		Visitor(FString(TEXT("behaviour.breath_sit")), Tuning.Behaviour.BreathSit);
		Visitor(FString(TEXT("behaviour.breath_sit_from_deg")), Tuning.Behaviour.BreathSitFromDeg);
		Visitor(FString(TEXT("behaviour.breath_sit_full_deg")), Tuning.Behaviour.BreathSitFullDeg);
		Visitor(FString(TEXT("behaviour.face_hold")), Tuning.Behaviour.FaceHold);
		Visitor(FString(TEXT("behaviour.face_hold_from_ns")), Tuning.Behaviour.FaceHoldFromNs);
		Visitor(FString(TEXT("behaviour.face_hold_delay_s")), Tuning.Behaviour.FaceHoldDelayS);
		Visitor(FString(TEXT("behaviour.face_hold_s")), Tuning.Behaviour.FaceHoldS);
		Visitor(FString(TEXT("behaviour.face_hold_reach_cm")), Tuning.Behaviour.FaceHoldReachCm);
		Visitor(FString(TEXT("behaviour.face_hold_blend_s")), Tuning.Behaviour.FaceHoldBlendS);
		Visitor(FString(TEXT("behaviour.face_hold_stoop")), Tuning.Behaviour.FaceHoldStoop);
		Visitor(FString(TEXT("behaviour.face_hold_stoop_in_s")), Tuning.Behaviour.FaceHoldStoopInS);
		Visitor(FString(TEXT("behaviour.face_hold_stoop_out_s")), Tuning.Behaviour.FaceHoldStoopOutS);
		Visitor(FString(TEXT("behaviour.face_hold_stoop_neck")), Tuning.Behaviour.FaceHoldStoopNeck);
		Visitor(FString(TEXT("behaviour.look_at_blow")), Tuning.Behaviour.LookAtBlow);
		Visitor(FString(TEXT("behaviour.look_from_ns")), Tuning.Behaviour.LookFromNs);
		Visitor(FString(TEXT("behaviour.look_thing_ns")), Tuning.Behaviour.LookThingNs);
		Visitor(FString(TEXT("behaviour.look_thing_from_mps")), Tuning.Behaviour.LookThingFromMps);
		Visitor(FString(TEXT("behaviour.look_down_struck")), Tuning.Behaviour.LookDownStruck);
		Visitor(FString(TEXT("behaviour.look_lying_struck")), Tuning.Behaviour.LookLyingStruck);
		Visitor(FString(TEXT("behaviour.look_delay_s")), Tuning.Behaviour.LookDelayS);
		Visitor(FString(TEXT("behaviour.look_hold_s")), Tuning.Behaviour.LookHoldS);
		Visitor(FString(TEXT("behaviour.look_reach_cm")), Tuning.Behaviour.LookReachCm);
		Visitor(FString(TEXT("behaviour.look_viewer_cm")), Tuning.Behaviour.LookViewerCm);
		Visitor(FString(TEXT("behaviour.look_viewer_together_cm")), Tuning.Behaviour.LookViewerTogetherCm);
		Visitor(FString(TEXT("behaviour.watch_lying")), Tuning.Behaviour.WatchLying);
		Visitor(FString(TEXT("behaviour.watch_lying_cm")), Tuning.Behaviour.WatchLyingCm);
		Visitor(FString(TEXT("behaviour.watch_lying_after_s")), Tuning.Behaviour.WatchLyingAfterS);
		Visitor(FString(TEXT("behaviour.belly_hold")), Tuning.Behaviour.BellyHold);
		Visitor(FString(TEXT("behaviour.belly_hold_out_cm")), Tuning.Behaviour.BellyHoldOutCm);
		Visitor(FString(TEXT("behaviour.belly_hold_spread_cm")), Tuning.Behaviour.BellyHoldSpreadCm);
		Visitor(FString(TEXT("behaviour.belly_hold_blend_s")), Tuning.Behaviour.BellyHoldBlendS);
		Visitor(FString(TEXT("behaviour.palm_hold")), Tuning.Behaviour.PalmHold);
		Visitor(FString(TEXT("behaviour.palm_hold_behind")), Tuning.Behaviour.PalmHoldBehind);
		Visitor(FString(TEXT("behaviour.palm_hold_s")), Tuning.Behaviour.PalmHoldS);
		Visitor(FString(TEXT("behaviour.palm_blend_s")), Tuning.Behaviour.PalmBlendS);
		Visitor(FString(TEXT("behaviour.palm_release_s")), Tuning.Behaviour.PalmReleaseS);
		Visitor(FString(TEXT("behaviour.palm_press_cm")), Tuning.Behaviour.PalmPressCm);
		Visitor(FString(TEXT("behaviour.palm_along_cm")), Tuning.Behaviour.PalmAlongCm);
		Visitor(FString(TEXT("behaviour.palm_servo_per_s")), Tuning.Behaviour.PalmServoPerS);
		Visitor(FString(TEXT("behaviour.palm_servo_max_cm")), Tuning.Behaviour.PalmServoMaxCm);
		Visitor(FString(TEXT("behaviour.palm_side_share")), Tuning.Behaviour.PalmSideShare);
		Visitor(FString(TEXT("behaviour.palm_elbow_out")), Tuning.Behaviour.PalmElbowOut);
		Visitor(FString(TEXT("behaviour.palm_elbow_back")), Tuning.Behaviour.PalmElbowBack);
		Visitor(FString(TEXT("behaviour.palm_elbow_fore")), Tuning.Behaviour.PalmElbowFore);
		Visitor(FString(TEXT("behaviour.palm_elbow_low_out")), Tuning.Behaviour.PalmElbowLowOut);
		Visitor(FString(TEXT("behaviour.palm_elbow_low_down")), Tuning.Behaviour.PalmElbowLowDown);
		Visitor(FString(TEXT("behaviour.palm_stack_cm")), Tuning.Behaviour.PalmStackCm);
		Visitor(FString(TEXT("behaviour.belly_hold_up_cm")), Tuning.Behaviour.BellyHoldUpCm);
		Visitor(FString(TEXT("behaviour.palm_stack_side_cm")), Tuning.Behaviour.PalmStackSideCm);
		Visitor(FString(TEXT("behaviour.palm_reach_min_share")), Tuning.Behaviour.PalmReachMinShare);
		Visitor(FString(TEXT("behaviour.palm_in_chest")), Tuning.Behaviour.PalmInChest);
		Visitor(FString(TEXT("behaviour.palm_arm_strength")), Tuning.Behaviour.PalmArmStrength);
		Visitor(FString(TEXT("behaviour.palm_servo_after_s")), Tuning.Behaviour.PalmServoAfterS);
		Visitor(FString(TEXT("behaviour.palm_press_max_n")), Tuning.Behaviour.PalmPressMaxN);
		Visitor(FString(TEXT("behaviour.palm_ease_cm_per_s")), Tuning.Behaviour.PalmEaseCmPerS);
		Visitor(FString(TEXT("behaviour.palm_seek_cm_per_s")), Tuning.Behaviour.PalmSeekCmPerS);
		Visitor(FString(TEXT("behaviour.palm_press_min_n")), Tuning.Behaviour.PalmPressMinN);
		Visitor(FString(TEXT("behaviour.palm_seek_still_cm_per_s")), Tuning.Behaviour.PalmSeekStillCmPerS);
		Visitor(FString(TEXT("behaviour.palm_arm_damping_s")), Tuning.Behaviour.PalmArmDampingS);
		Visitor(FString(TEXT("behaviour.palm_arm_strength_lying")), Tuning.Behaviour.PalmArmStrengthLying);
		Visitor(FString(TEXT("behaviour.palm_approach_cm")), Tuning.Behaviour.PalmApproachCm);
		Visitor(FString(TEXT("behaviour.palm_approach_near_cm")), Tuning.Behaviour.PalmApproachNearCm);
		Visitor(FString(TEXT("behaviour.palm_approach_max_s")), Tuning.Behaviour.PalmApproachMaxS);
		Visitor(FString(TEXT("behaviour.palm_approach_in_s")), Tuning.Behaviour.PalmApproachInS);
		Visitor(FString(TEXT("behaviour.palm_behind_elbow_out")), Tuning.Behaviour.PalmBehindElbowOut);
		Visitor(FString(TEXT("behaviour.palm_behind_elbow_up")), Tuning.Behaviour.PalmBehindElbowUp);
		Visitor(FString(TEXT("behaviour.palm_behind_elbow_fore")), Tuning.Behaviour.PalmBehindElbowFore);
		Visitor(FString(TEXT("behaviour.cover_head_palms")), Tuning.Behaviour.CoverHeadPalms);
		Visitor(FString(TEXT("behaviour.fall_hurt_side")), Tuning.Behaviour.FallHurtSide);
		Visitor(FString(TEXT("behaviour.cover_head_spread_cm")), Tuning.Behaviour.CoverHeadSpreadCm);
		Visitor(FString(TEXT("behaviour.cover_head_floor_share")), Tuning.Behaviour.CoverHeadFloorShare);
		Visitor(FString(TEXT("behaviour.cover_leg_across")), Tuning.Behaviour.CoverLegAcross);
		Visitor(FString(TEXT("behaviour.palm_head_elbow_out")), Tuning.Behaviour.PalmHeadElbowOut);
		Visitor(FString(TEXT("behaviour.palm_head_elbow_up")), Tuning.Behaviour.PalmHeadElbowUp);
		Visitor(FString(TEXT("behaviour.palm_head_elbow_fore")), Tuning.Behaviour.PalmHeadElbowFore);
		Visitor(FString(TEXT("behaviour.palm_turn_out_s")), Tuning.Behaviour.PalmTurnOutS);
		Visitor(FString(TEXT("behaviour.palm_lower_lying")), Tuning.Behaviour.PalmLowerLying);
		Visitor(FString(TEXT("behaviour.cover_prone_legs")), Tuning.Behaviour.CoverProneLegs);
		Visitor(FString(TEXT("behaviour.palm_lower_s")), Tuning.Behaviour.PalmLowerS);
		Visitor(FString(TEXT("behaviour.palm_lower_out_cm")), Tuning.Behaviour.PalmLowerOutCm);
		Visitor(FString(TEXT("behaviour.palm_lower_side_cm")), Tuning.Behaviour.PalmLowerSideCm);
		Visitor(FString(TEXT("behaviour.palm_aim_fade_from_deg")), Tuning.Behaviour.PalmAimFadeFromDeg);
		Visitor(FString(TEXT("behaviour.palm_aim_fade_to_deg")), Tuning.Behaviour.PalmAimFadeToDeg);
		Visitor(FString(TEXT("behaviour.palm_under_arm_cm")), Tuning.Behaviour.PalmUnderArmCm);
		Visitor(FString(TEXT("behaviour.palm_head_high_cm")), Tuning.Behaviour.PalmHeadHighCm);
		Visitor(FString(TEXT("behaviour.cover_palms")), Tuning.Behaviour.CoverPalms);
		Visitor(FString(TEXT("behaviour.fall_hurt")), Tuning.Behaviour.FallHurt);
		Visitor(FString(TEXT("behaviour.fall_hurt_from_mps")), Tuning.Behaviour.FallHurtFromMps);
		Visitor(FString(TEXT("behaviour.knockdown_face_give_up_s")), Tuning.Behaviour.KnockdownFaceGiveUpS);
		Visitor(FString(TEXT("behaviour.knockdown_face_give_up_cm")), Tuning.Behaviour.KnockdownFaceGiveUpCm);
		Visitor(FString(TEXT("behaviour.knockdown_face_reach_s")), Tuning.Behaviour.KnockdownFaceReachS);
		Visitor(FString(TEXT("behaviour.palm_carry_n")), Tuning.Behaviour.PalmCarryN);
		Visitor(FString(TEXT("behaviour.palm_carry_hold_s")), Tuning.Behaviour.PalmCarryHoldS);
		Visitor(FString(TEXT("behaviour.knockdown_face")), Tuning.Behaviour.KnockdownFace);
		Visitor(FString(TEXT("behaviour.knockdown_face_after_s")), Tuning.Behaviour.KnockdownFaceAfterS);
		Visitor(FString(TEXT("behaviour.knockdown_face_s")), Tuning.Behaviour.KnockdownFaceS);
		Visitor(FString(TEXT("behaviour.knockdown_face_wait_s")), Tuning.Behaviour.KnockdownFaceWaitS);
		Visitor(FString(TEXT("behaviour.knockdown_face_spread_cm")), Tuning.Behaviour.KnockdownFaceSpreadCm);
		Visitor(FString(TEXT("behaviour.belly_curl")), Tuning.Behaviour.BellyCurl);
		Visitor(FString(TEXT("behaviour.belly_curl_from_ns")), Tuning.Behaviour.BellyCurlFromNs);
		Visitor(FString(TEXT("behaviour.belly_curl_wait_s")), Tuning.Behaviour.BellyCurlWaitS);
		Visitor(FString(TEXT("behaviour.struggle_chance")), Tuning.Behaviour.StruggleChance);
		Visitor(FString(TEXT("behaviour.struggle_every_s")), Tuning.Behaviour.StruggleEveryS);
		Visitor(FString(TEXT("behaviour.struggle_attempt_s")), Tuning.Behaviour.StruggleAttemptS);
		Visitor(FString(TEXT("behaviour.struggle_vigour_min")), Tuning.Behaviour.StruggleVigourMin);
		Visitor(FString(TEXT("behaviour.struggle_pull_in_cm")), Tuning.Behaviour.StrugglePullInCm);
		Visitor(FString(TEXT("behaviour.struggle_leg_in_cm")), Tuning.Behaviour.StruggleLegInCm);
		Visitor(FString(TEXT("behaviour.struggle_arms_nm_per_rad")), Tuning.Behaviour.StruggleArmsNmPerRad);
		Visitor(FString(TEXT("behaviour.struggle_legs_nm_per_rad")), Tuning.Behaviour.StruggleLegsNmPerRad);
		Visitor(FString(TEXT("behaviour.struggle_blend_s")), Tuning.Behaviour.StruggleBlendS);
		Visitor(FString(TEXT("behaviour.struggle_target_mps")), Tuning.Behaviour.StruggleTargetMps);
		Visitor(FString(TEXT("behaviour.struggle_target_arc")), Tuning.Behaviour.StruggleTargetArc);
		Visitor(FString(TEXT("behaviour.struggle_from_n")), Tuning.Behaviour.StruggleFromN);
		Visitor(FString(TEXT("behaviour.struggle_max_torque_nm")), Tuning.Behaviour.StruggleMaxTorqueNm);
		Visitor(FString(TEXT("fall.aim")), Tuning.FallAim.Aim);
		Visitor(FString(TEXT("fall.reach_ahead_cm")), Tuning.FallAim.ReachAheadCm);
		Visitor(FString(TEXT("fall.hand_height_cm")), Tuning.FallAim.HandHeightCm);
		Visitor(FString(TEXT("fall.reach_blend_s")), Tuning.FallAim.ReachBlendS);
		Visitor(FString(TEXT("fall.way_follow_s")), Tuning.FallAim.WayFollowS);
		Visitor(FString(TEXT("fall.arm_reach_stiffness")), Tuning.FallAim.ReachStiffness);
		Visitor(FString(TEXT("fall.arm_reach_damping")), Tuning.FallAim.ReachDamping);
		Visitor(FString(TEXT("fall.reach_back")), Tuning.FallAim.ReachBack);
		Visitor(FString(TEXT("fall.arm_yield_stiffness")), Tuning.FallAim.YieldStiffness);
		Visitor(FString(TEXT("fall.arm_yield_damping")), Tuning.FallAim.YieldDamping);
		Visitor(FString(TEXT("fall.blend")), Tuning.FallAim.Blend);
		Visitor(FString(TEXT("fall.blend_share")), Tuning.FallAim.BlendShare);
		Visitor(FString(TEXT("fall.blend_follow_s")), Tuning.FallAim.BlendFollowS);
		Visitor(FString(TEXT("fall.blend_clip_s")), Tuning.FallAim.BlendClipS);
		Visitor(FString(TEXT("fall.arm_curve")), Tuning.FallAim.ArmCurve);
		Visitor(FString(TEXT("fall.arm_brace_from_s")), Tuning.FallAim.ArmBraceFromS);
		Visitor(FString(TEXT("fall.arm_far_stiffness")), Tuning.FallAim.ArmFarStiffness);
		Visitor(FString(TEXT("fall.arm_far_damping")), Tuning.FallAim.ArmFarDamping);
		Visitor(FString(TEXT("fall.arm_brace_stiffness")), Tuning.FallAim.ArmBraceStiffness);
		Visitor(FString(TEXT("fall.arm_brace_damping")), Tuning.FallAim.ArmBraceDamping);
		Visitor(FString(TEXT("fall.arm_touch_stiffness")), Tuning.FallAim.ArmTouchStiffness);
		Visitor(FString(TEXT("fall.arm_touch_damping")), Tuning.FallAim.ArmTouchDamping);
		Visitor(FString(TEXT("fall.catch")), Tuning.FallAim.Catch);
		Visitor(FString(TEXT("fall.catch_tilt_deg")), Tuning.FallAim.CatchTiltDeg);
		Visitor(FString(TEXT("fall.catch_ahead")), Tuning.FallAim.CatchAhead);
		Visitor(FString(TEXT("fall.catch_reach")), Tuning.FallAim.CatchReach);
		Visitor(FString(TEXT("fall.catch_reach_forward")), Tuning.FallAim.CatchReachForward);
		Visitor(FString(TEXT("fall.catch_follow_s")), Tuning.FallAim.CatchFollowS);
		Visitor(FString(TEXT("fall.catch_hold_s")), Tuning.FallAim.CatchHoldS);
		Visitor(FString(TEXT("fall.catch_blend_s")), Tuning.FallAim.CatchBlendS);
		Visitor(FString(TEXT("fall.catch_back")), Tuning.FallAim.CatchBack);
		Visitor(FString(TEXT("fall.catch_max_torque_scale")), Tuning.FallAim.CatchMaxTorqueScale);
		Visitor(FString(TEXT("fall.catch_turn_deg")), Tuning.FallAim.CatchTurnDeg);
		Visitor(FString(TEXT("fall.catch_joint_blend")), Tuning.FallAim.CatchJointBlend);
		Visitor(FString(TEXT("fall.catch_let_go_at_trunk")), Tuning.FallAim.CatchLetGoAtTrunk);
		Visitor(FString(TEXT("fall.catch_hold_fixed")), Tuning.FallAim.CatchHoldFixed);
		Visitor(FString(TEXT("fall.catch_tilt_forward_deg")), Tuning.FallAim.CatchTiltForwardDeg);
		Visitor(FString(TEXT("fall.catch_in_chest")), Tuning.FallAim.CatchInChest);
		Visitor(FString(TEXT("fall.dragged_lies")), Tuning.FallAim.DraggedLies);
		Visitor(FString(TEXT("fall.head")), Tuning.FallAim.Head);
		Visitor(FString(TEXT("fall.head_stiffness")), Tuning.FallAim.HeadStiffness);
		Visitor(FString(TEXT("fall.head_damping")), Tuning.FallAim.HeadDamping);
		Visitor(FString(TEXT("fall.head_follow_s")), Tuning.FallAim.HeadFollowS);
		Visitor(FString(TEXT("fall.head_back_deg")), Tuning.FallAim.HeadBackDeg);
		Visitor(FString(TEXT("fall.head_forward_deg")), Tuning.FallAim.HeadForwardDeg);
		Visitor(FString(TEXT("fall.head_side_deg")), Tuning.FallAim.HeadSideDeg);
		Visitor(FString(TEXT("fall.curl")), Tuning.FallAim.Curl);
		Visitor(FString(TEXT("fall.curl_below_s")), Tuning.FallAim.CurlBelowS);
		Visitor(FString(TEXT("fall.curl_from_ns")), Tuning.FallAim.CurlFromNs);
		Visitor(FString(TEXT("fall.sit")), Tuning.FallAim.Sit);
		Visitor(FString(TEXT("fall.sit_from")), Tuning.FallAim.SitFrom);
		Visitor(FString(TEXT("fall.sit_blend_s")), Tuning.FallAim.SitBlendS);
		Visitor(FString(TEXT("fall.sit_leg_stiffness")), Tuning.FallAim.SitLegStiffness);
		Visitor(FString(TEXT("fall.turn")), Tuning.FallAim.Turn);
		Visitor(FString(TEXT("fall.turn_min_s")), Tuning.FallAim.TurnMinS);
		Visitor(FString(TEXT("fall.turn_blend_s")), Tuning.FallAim.TurnBlendS);
		Visitor(FString(TEXT("fall.turn_side_min")), Tuning.FallAim.TurnSideMin);
		Visitor(FString(TEXT("fall.turn_side_fall")), Tuning.FallAim.TurnSideFall);
		Visitor(FString(TEXT("fall.catch_across")), Tuning.FallAim.CatchAcross);
		Visitor(FString(TEXT("fall.far_arm_forward")), Tuning.FallAim.FarArmForward);
		Visitor(FString(TEXT("fall.catch_surface")), Tuning.FallAim.CatchSurface);
		Visitor(FString(TEXT("fall.catch_thing")), Tuning.FallAim.CatchThing);
		Visitor(FString(TEXT("fall.catch_thing_spread_cm")), Tuning.FallAim.CatchThingSpreadCm);
		Visitor(FString(TEXT("fall.catch_surface_over_floor_cm")), Tuning.FallAim.CatchSurfaceOverFloorCm);
		Visitor(FString(TEXT("fall.catch_surface_hand_cm")), Tuning.FallAim.CatchSurfaceHandCm);
		Visitor(FString(TEXT("fall.turn_head")), Tuning.FallAim.TurnHead);
		Visitor(FString(TEXT("fall.palms")), Tuning.FallAim.Palms);
		Visitor(FString(TEXT("fall.palm_share")), Tuning.FallAim.PalmShare);
		Visitor(FString(TEXT("fall.crouch")), Tuning.FallAim.Crouch);
		Visitor(FString(TEXT("fall.crouch_blend_s")), Tuning.FallAim.CrouchBlendS);
		Visitor(FString(TEXT("fall.sign_outside_cm")), Tuning.FallAim.SignOutsideCm);
		Visitor(FString(TEXT("fall.sign_hold_s")), Tuning.FallAim.SignHoldS);
		Visitor(FString(TEXT("fall.sign_step_support_s")), Tuning.FallAim.SignStepSupportS);
		Visitor(FString(TEXT("fall.ready")), Tuning.FallAim.Ready);
		Visitor(FString(TEXT("fall.ready_catch_sign")), Tuning.FallAim.ReadyCatchSign);
		Visitor(FString(TEXT("fall.plain_falls")), Tuning.FallAim.PlainFalls);
		Visitor(FString(TEXT("fall.plain_back_share")), Tuning.FallAim.PlainBackShare);
		Visitor(FString(TEXT("fall.knockout_back")), Tuning.FallAim.KnockoutBack);
		Visitor(FString(TEXT("fall.knockout_front_share")), Tuning.FallAim.KnockoutFrontShare);
		Visitor(FString(TEXT("fall.knockout_neck_s")), Tuning.FallAim.KnockoutNeckS);
		Visitor(FString(TEXT("fall.knockout_neck_share")), Tuning.FallAim.KnockoutNeckShare);
		Visitor(FString(TEXT("fall.plain_blow_ns")), Tuning.FallAim.PlainBlowNs);
		Visitor(FString(TEXT("fall.plain_forward_share")), Tuning.FallAim.PlainForwardShare);
		Visitor(FString(TEXT("assist.internal_share")), Tuning.Weight.InternalShare);
		Visitor(FString(TEXT("assist.internal_hips")), Tuning.Weight.InternalHips);
		Visitor(FString(TEXT("assist.stagger_hold_after_hit_s")), Tuning.Weight.StaggerHoldAfterHitS);
		Visitor(FString(TEXT("assist.stagger_hold_fade_s")), Tuning.Weight.StaggerHoldFadeS);
		Assist(TEXT("pelvis"), Tuning.Pelvis);
		Assist(TEXT("chest"), Tuning.Chest);
		Assist(TEXT("head"), Tuning.Head);
		Assist(TEXT("feet"), Tuning.Feet);
		Visitor(FString(TEXT("solver.position_iterations")), Tuning.Solver.PositionIterations);
		Visitor(FString(TEXT("solver.velocity_iterations")), Tuning.Solver.VelocityIterations);
		Visitor(FString(TEXT("solver.projection_iterations")), Tuning.Solver.ProjectionIterations);
		Visitor(FString(TEXT("surface.friction")), Tuning.Surface.Friction);
		Visitor(FString(TEXT("surface.feet_friction")), Tuning.Surface.FeetFriction);
		Visitor(FString(TEXT("surface.restitution")), Tuning.Surface.Restitution);
		Visitor(FString(TEXT("surface.friction_combine")), Tuning.Surface.FrictionCombine);
		Visitor(FString(TEXT("surface.restitution_combine")), Tuning.Surface.RestitutionCombine);
		Visitor(FString(TEXT("face.eye_look_up")), Tuning.Face.EyeLookUp);
		Visitor(FString(TEXT("face.eye_widen")), Tuning.Face.EyeWiden);
		Visitor(FString(TEXT("face.wrinkle_maps")), Tuning.Face.WrinkleMaps);
		Visitor(FString(TEXT("face.wrinkle_lids")), Tuning.Face.WrinkleLids);
		Visitor(FString(TEXT("face.wrinkle_brows")), Tuning.Face.WrinkleBrows);
		Visitor(FString(TEXT("face.wrinkle_cheeks")), Tuning.Face.WrinkleCheeks);
		Visitor(FString(TEXT("face.wrinkle_mouth")), Tuning.Face.WrinkleMouth);
		Visitor(FString(TEXT("face.wrinkle_neck")), Tuning.Face.WrinkleNeck);
		Visitor(FString(TEXT("face.lid_close")), Tuning.Face.LidClose);
		Visitor(FString(TEXT("face.blend_s")), Tuning.Face.BlendS);
		Visitor(FString(TEXT("face.blink")), Tuning.Face.Blink);
		Visitor(FString(TEXT("face.blink_min_s")), Tuning.Face.BlinkMinS);
		Visitor(FString(TEXT("face.blink_max_s")), Tuning.Face.BlinkMaxS);
		Visitor(FString(TEXT("face.blink_close_s")), Tuning.Face.BlinkCloseS);
		Visitor(FString(TEXT("face.blink_hold_s")), Tuning.Face.BlinkHoldS);
		Visitor(FString(TEXT("face.blink_open_s")), Tuning.Face.BlinkOpenS);
		Visitor(FString(TEXT("face.gaze")), Tuning.Face.Gaze);
		Visitor(FString(TEXT("face.gaze_speed_dps")), Tuning.Face.GazeSpeedDps);
		Visitor(FString(TEXT("face.gaze_max_yaw_deg")), Tuning.Face.GazeMaxYawDeg);
		Visitor(FString(TEXT("face.gaze_max_pitch_deg")), Tuning.Face.GazeMaxPitchDeg);
		Visitor(FString(TEXT("face.gaze_viewer_cm")), Tuning.Face.GazeViewerCm);
		Visitor(FString(TEXT("face.pupil_aim")), Tuning.Face.PupilAim);
		Visitor(FString(TEXT("face.lid_follow")), Tuning.Face.LidFollow);
		Visitor(FString(TEXT("face.lid_follow_deg")), Tuning.Face.LidFollowDeg);
		Visitor(FString(TEXT("face.lid_follow_upper")), Tuning.Face.LidFollowUpper);
		Visitor(FString(TEXT("face.lid_follow_widen_l")), Tuning.Face.LidFollowWidenL);
		Visitor(FString(TEXT("face.lid_follow_widen_r")), Tuning.Face.LidFollowWidenR);
		Visitor(FString(TEXT("face.lid_follow_lower_l")), Tuning.Face.LidFollowLowerL);
		Visitor(FString(TEXT("face.lid_follow_lower_r")), Tuning.Face.LidFollowLowerR);
		Visitor(FString(TEXT("face.darts")), Tuning.Face.Darts);
		Visitor(FString(TEXT("face.dart_min_s")), Tuning.Face.DartMinS);
		Visitor(FString(TEXT("face.dart_max_s")), Tuning.Face.DartMaxS);
		Visitor(FString(TEXT("face.dart_deg")), Tuning.Face.DartDeg);
		Visitor(FString(TEXT("face.react")), Tuning.Face.React);
		Visitor(FString(TEXT("face.pain_from_ns")), Tuning.Face.PainFromNs);
		Visitor(FString(TEXT("face.pain_full_ns")), Tuning.Face.PainFullNs);
		Visitor(FString(TEXT("face.pain_least")), Tuning.Face.PainLeast);
		Visitor(FString(TEXT("face.pain_hold_s")), Tuning.Face.PainHoldS);
		Visitor(FString(TEXT("face.pain_fade_s")), Tuning.Face.PainFadeS);
		Visitor(FString(TEXT("face.blow_shut_s")), Tuning.Face.BlowShutS);
		Visitor(FString(TEXT("face.wince_s")), Tuning.Face.WinceS);
		Visitor(FString(TEXT("face.effort")), Tuning.Face.Effort);
		Visitor(FString(TEXT("face.flush")), Tuning.Face.Flush);
		Visitor(FString(TEXT("face.flush_red")), Tuning.Face.FlushRed);
		Visitor(FString(TEXT("face.flush_green")), Tuning.Face.FlushGreen);
		Visitor(FString(TEXT("face.flush_blue")), Tuning.Face.FlushBlue);
		Visitor(FString(TEXT("face.flush_rise_s")), Tuning.Face.FlushRiseS);
		Visitor(FString(TEXT("face.flush_fall_s")), Tuning.Face.FlushFallS);
		Visitor(FString(TEXT("thresholds.flinch_impulse_ns")), Tuning.Thresholds.FlinchImpulseNs);
		Visitor(FString(TEXT("thresholds.flinch_window_s")), Tuning.Thresholds.FlinchWindowS);
		Visitor(FString(TEXT("thresholds.fall_pelvis_drop_cm")), Tuning.Thresholds.FallPelvisDropCm);
		Visitor(FString(TEXT("thresholds.fall_tilt_deg")), Tuning.Thresholds.FallTiltDeg);
		Visitor(FString(TEXT("thresholds.fall_tilt_by_pose")), Tuning.Thresholds.FallTiltByPose);
		Visitor(FString(TEXT("thresholds.rest_speed_mps")), Tuning.Thresholds.RestSpeedMps);
		Visitor(FString(TEXT("thresholds.rest_angular_speed_rads")), Tuning.Thresholds.RestAngularSpeedRadS);
		Visitor(FString(TEXT("thresholds.rest_time_s")), Tuning.Thresholds.RestTimeS);
		Visitor(FString(TEXT("thresholds.held_time_s")), Tuning.Thresholds.HeldTimeS);
		Visitor(FString(TEXT("thresholds.held_descent_cm")), Tuning.Thresholds.HeldDescentCm);
		Visitor(FString(TEXT("thresholds.impact_let_go_s")), Tuning.Thresholds.ImpactLetGoS);
		Visitor(FString(TEXT("balance.foot_contact_min_n")), Tuning.Balance.FootContactMinN);
		Visitor(FString(TEXT("balance.sole_tolerance_cm")), Tuning.Balance.SoleToleranceCm);
		Visitor(FString(TEXT("balance.recoverable_cm")), Tuning.Balance.RecoverableCm);
		Visitor(FString(TEXT("balance.step_reach_cm")), Tuning.Balance.StepReachCm);
		Visitor(FString(TEXT("balance.step_time_s")), Tuning.Balance.StepTimeS);
		Visitor(FString(TEXT("balance.decision_s")), Tuning.Balance.DecisionS);
		Visitor(FString(TEXT("balance.anchor_follow_s")), Tuning.Balance.AnchorFollowS);
		Visitor(FString(TEXT("balance.replant_air_s")), Tuning.Balance.ReplantAirS);
		Visitor(FString(TEXT("balance.lift_grace_s")), Tuning.Balance.LiftGraceS);
		Visitor(FString(TEXT("balance.ankle_gain")), Tuning.Balance.AnkleGain);
		Visitor(FString(TEXT("balance.ankle_integral_s")), Tuning.Balance.AnkleIntegralS);
		Visitor(FString(TEXT("balance.ankle_integral_max_cm")), Tuning.Balance.AnkleIntegralMaxCm);
		Visitor(FString(TEXT("balance.ankle_max_deg")), Tuning.Balance.AnkleMaxDeg);
		Visitor(FString(TEXT("balance.hip_deg_per_cm")), Tuning.Balance.HipDegPerCm);
		Visitor(FString(TEXT("balance.hip_max_deg")), Tuning.Balance.HipMaxDeg);
		Visitor(FString(TEXT("balance.upright_share")), Tuning.Balance.UprightShare);
		Visitor(FString(TEXT("balance.upright_max_deg")), Tuning.Balance.UprightMaxDeg);
		Visitor(FString(TEXT("balance.upright_damping_s")), Tuning.Balance.UprightDampingS);
		Visitor(FString(TEXT("balance.follow_wait_tilt_deg_per_s")), Tuning.Balance.FollowWaitTiltDegPerS);
		Visitor(FString(TEXT("balance.lean_hips_level")), Tuning.Balance.LeanHipsLevel);
		Visitor(FString(TEXT("balance.capture_spin_per_s")), Tuning.Balance.CaptureSpinPerS);
		Visitor(FString(TEXT("balance.capture_spin_flip")), Tuning.Balance.CaptureSpinFlip);
		Visitor(FString(TEXT("balance.quick_follow_after_needed")), Tuning.Balance.QuickFollowAfterNeeded);
		Visitor(FString(TEXT("balance.swing_counter_deg_per_cm")), Tuning.Balance.SwingCounterDegPerCm);
		Visitor(FString(TEXT("balance.swing_counter_max_deg")), Tuning.Balance.SwingCounterMaxDeg);
		Visitor(FString(TEXT("balance.lift_by_com")), Tuning.Balance.LiftByCom);
		Visitor(FString(TEXT("balance.lift_com_inside_cm")), Tuning.Balance.LiftComInsideCm);
		Visitor(FString(TEXT("balance.shift_com_gain")), Tuning.Balance.ShiftComGain);
		Visitor(FString(TEXT("balance.shift_com_max_cm")), Tuning.Balance.ShiftComMaxCm);
		Visitor(FString(TEXT("balance.asked_step_carry")), Tuning.Balance.AskedStepCarry);
		Visitor(FString(TEXT("balance.asked_step_stance_follow")), Tuning.Balance.AskedStepStanceFollow);
		Visitor(FString(TEXT("balance.clip_lead_scale")), Tuning.Balance.ClipLeadScale);
		Visitor(FString(TEXT("balance.clip_lead_vertical")), Tuning.Balance.ClipLeadVertical);
		Visitor(FString(TEXT("balance.clip_lead_anchor_s")), Tuning.Balance.ClipLeadAnchorS);
		Visitor(FString(TEXT("balance.clip_lead_plant_mps")), Tuning.Balance.ClipLeadPlantMps);
		Visitor(FString(TEXT("balance.clip_lead_feet_held")), Tuning.Balance.ClipLeadFeetHeld);
		Visitor(FString(TEXT("balance.clip_lead_lay_by_stance")), Tuning.Balance.ClipLeadLayByStance);
		Visitor(FString(TEXT("balance.clip_lead_unload_share")), Tuning.Balance.ClipLeadUnloadShare);
		Visitor(FString(TEXT("balance.clip_lead_shift_cm_per_s")), Tuning.Balance.ClipLeadShiftCmPerS);
		Visitor(FString(TEXT("balance.clip_lead_shift_max_cm")), Tuning.Balance.ClipLeadShiftMaxCm);
		Visitor(FString(TEXT("balance.clip_lead_wait_max_s")), Tuning.Balance.ClipLeadWaitMaxS);
		Visitor(FString(TEXT("balance.clip_lead_unload_first")), Tuning.Balance.ClipLeadUnloadFirst);
		Visitor(FString(TEXT("balance.clip_lead_foot_ik")), Tuning.Balance.ClipLeadFootIk);
		Visitor(FString(TEXT("balance.clip_lead_swing_lift_cm")), Tuning.Balance.ClipLeadSwingLiftCm);
		Visitor(FString(TEXT("balance.clip_lead_foot_ik_blend_s")), Tuning.Balance.ClipLeadFootIkBlendS);
		Visitor(FString(TEXT("balance.clip_lead_feet_own")), Tuning.Balance.ClipLeadFeetOwn);
		Visitor(FString(TEXT("balance.clip_lead_start_blend_s")), Tuning.Balance.ClipLeadStartBlendS);
		Visitor(FString(TEXT("balance.clip_lead_cross_s")), Tuning.Balance.ClipLeadCrossS);
		Visitor(FString(TEXT("balance.clip_lead_end_bend")), Tuning.Balance.ClipLeadEndBend);
		Visitor(FString(TEXT("balance.clip_lead_touch_mps")), Tuning.Balance.ClipLeadTouchMps);
		Visitor(FString(TEXT("balance.clip_lead_trunk_upright")), Tuning.Balance.ClipLeadTrunkUpright);
		Visitor(FString(TEXT("balance.clip_lead_assist_off")), Tuning.Balance.ClipLeadAssistOff);
		Visitor(FString(TEXT("balance.clip_lead_yield")), Tuning.Balance.ClipLeadYield);
		Visitor(FString(TEXT("balance.clip_lead_drop_ns")), Tuning.Balance.ClipLeadDropNs);
		Visitor(FString(TEXT("balance.lead_trip_ns")), Tuning.Balance.LeadTripNs);
		Visitor(FString(TEXT("balance.clip_lead_lay_facing")), Tuning.Balance.ClipLeadLayFacing);
		Visitor(FString(TEXT("balance.clip_lead_lay_pelvis")), Tuning.Balance.ClipLeadLayPelvis);
		Visitor(FString(TEXT("balance.clip_lead_legs_own")), Tuning.Balance.ClipLeadLegsOwn);
		Visitor(FString(TEXT("balance.clip_stumble")), Tuning.Balance.ClipStumble);
		Visitor(FString(TEXT("balance.clip_lead_drop_ready_s")), Tuning.Balance.ClipLeadDropReadyS);
		Visitor(FString(TEXT("balance.clip_lead_drop_calm_s")), Tuning.Balance.ClipLeadDropCalmS);
		Visitor(FString(TEXT("balance.clip_lead_drop_needed_s")), Tuning.Balance.ClipLeadDropNeededS);
		Visitor(FString(TEXT("balance.clip_lead_finish")), Tuning.Balance.ClipLeadFinish);
		Visitor(FString(TEXT("balance.clip_lead_finish_full_ns")), Tuning.Balance.ClipLeadFinishFullNs);
		Visitor(FString(TEXT("balance.clip_lead_finish_max_s")), Tuning.Balance.ClipLeadFinishMaxS);
		Visitor(FString(TEXT("balance.clip_lead_finish_to_stop")), Tuning.Balance.ClipLeadFinishToStop);
		Visitor(FString(TEXT("balance.clip_lead_drop_regroup_wait_s")), Tuning.Balance.ClipLeadDropRegroupWaitS);
		Visitor(FString(TEXT("balance.clip_lead_drop_regroup_max_cm")), Tuning.Balance.ClipLeadDropRegroupMaxCm);
		Visitor(FString(TEXT("balance.clip_stumble_after_s")), Tuning.Balance.ClipStumbleAfterS);
		Visitor(FString(TEXT("balance.clip_stumble_min_mps")), Tuning.Balance.ClipStumbleMinMps);
		Visitor(FString(TEXT("balance.clip_stumble_cone_deg")), Tuning.Balance.ClipStumbleConeDeg);
		Visitor(FString(TEXT("balance.clip_stumble_led")), Tuning.Balance.ClipStumbleLed);
		Visitor(FString(TEXT("balance.clip_stumble_led_yield_ns")), Tuning.Balance.ClipStumbleLedYieldNs);
		Visitor(FString(TEXT("balance.clip_stumble_led_back_s")), Tuning.Balance.ClipStumbleLedBackS);
		Visitor(FString(TEXT("balance.clip_stumble_led_free_s")), Tuning.Balance.ClipStumbleLedFreeS);
		Visitor(FString(TEXT("balance.clip_stumble_led_max_ns")), Tuning.Balance.ClipStumbleLedMaxNs);
		Visitor(FString(TEXT("balance.clip_stumble_led_fall_deg")), Tuning.Balance.ClipStumbleLedFallDeg);
		Visitor(FString(TEXT("balance.pull_walk")), Tuning.Balance.PullWalk);
		Visitor(FString(TEXT("balance.pull_walk_from_n")), Tuning.Balance.PullWalkFromN);
		Visitor(FString(TEXT("balance.pull_walk_wait_s")), Tuning.Balance.PullWalkWaitS);
		Visitor(FString(TEXT("balance.pull_walk_min_mps")), Tuning.Balance.PullWalkMinMps);
		Visitor(FString(TEXT("balance.pull_walk_level_deg")), Tuning.Balance.PullWalkLevelDeg);
		Visitor(FString(TEXT("balance.pull_walk_hit_ends")), Tuning.Balance.PullWalkHitEnds);
		Visitor(FString(TEXT("balance.pull_walk_early_release_s")), Tuning.Balance.PullWalkEarlyReleaseS);
		Visitor(FString(TEXT("balance.pull_walk_held_yield")), Tuning.Balance.PullWalkHeldYield);
		Visitor(FString(TEXT("balance.pull_walk_stop_mps")), Tuning.Balance.PullWalkStopMps);
		Visitor(FString(TEXT("balance.pull_walk_stop_n")), Tuning.Balance.PullWalkStopN);
		Visitor(FString(TEXT("balance.pull_walk_stop_s")), Tuning.Balance.PullWalkStopS);
		Visitor(FString(TEXT("balance.pull_walk_rate_min")), Tuning.Balance.PullWalkRateMin);
		Visitor(FString(TEXT("balance.pull_walk_rate_max")), Tuning.Balance.PullWalkRateMax);
		Visitor(FString(TEXT("balance.pull_walk_taut_n")), Tuning.Balance.PullWalkTautN);
		Visitor(FString(TEXT("balance.pull_walk_full_n")), Tuning.Balance.PullWalkFullN);
		Visitor(FString(TEXT("balance.pull_walk_catch_up")), Tuning.Balance.PullWalkCatchUp);
		Visitor(FString(TEXT("balance.pull_walk_cone_deg")), Tuning.Balance.PullWalkConeDeg);
		Visitor(FString(TEXT("balance.pull_walk_turn")), Tuning.Balance.PullWalkTurn);
		Visitor(FString(TEXT("balance.pull_walk_turn_first_share")), Tuning.Balance.PullWalkTurnFirstShare);
		Visitor(FString(TEXT("balance.pull_walk_turn_s")), Tuning.Balance.PullWalkTurnS);
		Visitor(FString(TEXT("balance.pull_walk_turn_passed_cm")), Tuning.Balance.PullWalkTurnPassedCm);
		Visitor(FString(TEXT("balance.pull_walk_turn_stop_past_cm")), Tuning.Balance.PullWalkTurnStopPastCm);
		Visitor(FString(TEXT("balance.pull_walk_turn_stop")), Tuning.Balance.PullWalkTurnStop);
		Visitor(FString(TEXT("balance.pull_walk_turn_fade_s")), Tuning.Balance.PullWalkTurnFadeS);
		Visitor(FString(TEXT("balance.own_lead_carry_n_per_m_per_kg")), Tuning.Balance.OwnLeadCarryNPerMPerKg);
		Visitor(FString(TEXT("balance.own_lead_carry_nm_per_rad_per_kg")), Tuning.Balance.OwnLeadCarryNmPerRadPerKg);
		Visitor(FString(TEXT("balance.own_lead_carry_damping_s")), Tuning.Balance.OwnLeadCarryDampingS);
		Visitor(FString(TEXT("balance.own_lead_carry_max_weights")), Tuning.Balance.OwnLeadCarryMaxWeights);
		Visitor(FString(TEXT("balance.own_lead_carry_max_up_weights")), Tuning.Balance.OwnLeadCarryMaxUpWeights);
		Visitor(FString(TEXT("balance.own_lead_carry_max_nm_per_kg")), Tuning.Balance.OwnLeadCarryMaxNmPerKg);
		Visitor(FString(TEXT("balance.own_lead_scale")), Tuning.Balance.OwnLeadScale);
		Visitor(FString(TEXT("balance.own_lead_lay_by_stance")), Tuning.Balance.OwnLeadLayByStance);
		Visitor(FString(TEXT("balance.own_lead_feet_own")), Tuning.Balance.OwnLeadFeetOwn);
		Visitor(FString(TEXT("balance.own_lead_start_blend_s")), Tuning.Balance.OwnLeadStartBlendS);
		Visitor(FString(TEXT("balance.own_lead_unload_share")), Tuning.Balance.OwnLeadUnloadShare);
		Visitor(FString(TEXT("balance.own_lead_unload_first")), Tuning.Balance.OwnLeadUnloadFirst);
		Visitor(FString(TEXT("balance.own_lead_lay_pelvis")), Tuning.Balance.OwnLeadLayPelvis);
		Visitor(FString(TEXT("balance.own_lead_legs_own")), Tuning.Balance.OwnLeadLegsOwn);
		Visitor(FString(TEXT("balance.own_lead_trunk_upright")), Tuning.Balance.OwnLeadTrunkUpright);
		Visitor(FString(TEXT("balance.own_lead_legs_velocity_share")), Tuning.Balance.OwnLeadLegsVelocityShare);
		Visitor(FString(TEXT("balance.clip_stumble_left_from_s")), Tuning.Balance.ClipStumbleLeftFromS);
		Visitor(FString(TEXT("balance.clip_stumble_left_leave_s")), Tuning.Balance.ClipStumbleLeftLeaveS);
		Visitor(FString(TEXT("balance.clip_stumble_left_stop_from_s")), Tuning.Balance.ClipStumbleLeftStopFromS);
		Visitor(FString(TEXT("balance.clip_stumble_right_from_s")), Tuning.Balance.ClipStumbleRightFromS);
		Visitor(FString(TEXT("balance.clip_stumble_right_leave_s")), Tuning.Balance.ClipStumbleRightLeaveS);
		Visitor(FString(TEXT("balance.clip_stumble_right_stop_from_s")), Tuning.Balance.ClipStumbleRightStopFromS);
		Visitor(FString(TEXT("balance.response_s")), Tuning.Balance.ResponseS);
		Visitor(FString(TEXT("balance.lean_max_cm")), Tuning.Balance.LeanMaxCm);
		Visitor(FString(TEXT("balance.recover_s")), Tuning.Balance.RecoverS);
		Visitor(FString(TEXT("balance.recover_speed_mps")), Tuning.Balance.RecoverSpeedMps);
		Visitor(FString(TEXT("balance.rest_step_s")), Tuning.Balance.RestStepS);
		Visitor(FString(TEXT("balance.step_margin_cm")), Tuning.Balance.StepMarginCm);
		Visitor(FString(TEXT("balance.step_margin_goal_cm")), Tuning.Balance.StepMarginGoalCm);
		Visitor(FString(TEXT("balance.step_lift_cm")), Tuning.Balance.StepLiftCm);
		Visitor(FString(TEXT("balance.step_press_cm")), Tuning.Balance.StepPressCm);
		Visitor(FString(TEXT("balance.step_settle_s")), Tuning.Balance.StepSettleS);
		Visitor(FString(TEXT("balance.step_over_share")), Tuning.Balance.StepOverShare);
		Visitor(FString(TEXT("balance.step_descent_share")), Tuning.Balance.StepDescentShare);
		Visitor(FString(TEXT("balance.swing_stiffness_scale")), Tuning.Balance.SwingStiffnessScale);
		Visitor(FString(TEXT("balance.swing_damping_scale")), Tuning.Balance.SwingDampingScale);
		Visitor(FString(TEXT("balance.swing_pose_velocity_share")), Tuning.Balance.SwingPoseVelocityShare);
		Visitor(FString(TEXT("balance.step_width_min_cm")), Tuning.Balance.StepWidthMinCm);
		Visitor(FString(TEXT("balance.cross_offset_cm")), Tuning.Balance.CrossOffsetCm);
		Visitor(FString(TEXT("balance.step_ease_s")), Tuning.Balance.StepEaseS);
		Visitor(FString(TEXT("balance.step_ease_tilt_deg_per_s")), Tuning.Balance.StepEaseTiltDegPerS);
		Visitor(FString(TEXT("balance.reaim_max_cm_per_s")), Tuning.Balance.ReaimMaxCmPerS);
		Visitor(FString(TEXT("balance.lift_smooth")), Tuning.Balance.LiftSmooth);
		Visitor(FString(TEXT("balance.settle_smooth")), Tuning.Balance.SettleSmooth);
		Visitor(FString(TEXT("balance.release_smooth")), Tuning.Balance.ReleaseSmooth);
		Visitor(FString(TEXT("balance.land_ease_s")), Tuning.Balance.LandEaseS);
		Visitor(FString(TEXT("balance.fall_ease_s")), Tuning.Balance.FallEaseS);
		Visitor(FString(TEXT("balance.stance_follow")), Tuning.Balance.StanceFollow);
		Visitor(FString(TEXT("balance.leg_extension_max")), Tuning.Balance.LegExtensionMax);
		Visitor(FString(TEXT("balance.step_shift_share")), Tuning.Balance.StepShiftShare);
		Visitor(FString(TEXT("balance.step_shift_ready_cm")), Tuning.Balance.StepShiftReadyCm);
		Visitor(FString(TEXT("balance.step_shift_s")), Tuning.Balance.StepShiftS);
		Visitor(FString(TEXT("balance.step_shift_max_s")), Tuning.Balance.StepShiftMaxS);
		Visitor(FString(TEXT("balance.step_asked_time_s")), Tuning.Balance.StepAskedTimeS);
		Visitor(FString(TEXT("balance.anchor_room_share")), Tuning.Balance.AnchorRoomShare);
		Visitor(FString(TEXT("balance.glide_loaded_soles")), Tuning.Balance.GlideLoadedSoles);
		Visitor(FString(TEXT("balance.lower_s")), Tuning.Balance.LowerS);
		Visitor(FString(TEXT("balance.lower_max_cm")), Tuning.Balance.LowerMaxCm);
		Visitor(FString(TEXT("balance.cross_past_cm")), Tuning.Balance.CrossPastCm);
		Visitor(FString(TEXT("balance.stagger_damping_s")), Tuning.Balance.StaggerDampingS);
		Visitor(FString(TEXT("balance.regroup_wait_s")), Tuning.Balance.RegroupWaitS);
		Visitor(FString(TEXT("balance.regroup_tolerance_cm")), Tuning.Balance.RegroupToleranceCm);
		Visitor(FString(TEXT("balance.chosen_step")), Tuning.Balance.ChosenStep);
		Visitor(FString(TEXT("balance.chosen_step_from_ns")), Tuning.Balance.ChosenStepFromNs);
		Visitor(FString(TEXT("balance.chosen_step_head_from_ns")), Tuning.Balance.ChosenStepHeadFromNs);
		Visitor(FString(TEXT("balance.chosen_step_above")), Tuning.Balance.ChosenStepAbove);
		Visitor(FString(TEXT("balance.chosen_step_cm_per_ns")), Tuning.Balance.ChosenStepCmPerNs);
		Visitor(FString(TEXT("balance.chosen_step_min_cm")), Tuning.Balance.ChosenStepMinCm);
		Visitor(FString(TEXT("balance.chosen_step_shift_max_s")), Tuning.Balance.ChosenStepShiftMaxS);
		Visitor(FString(TEXT("balance.chosen_step_wait_s")), Tuning.Balance.ChosenStepWaitS);
		Visitor(FString(TEXT("balance.chosen_step_carry")), Tuning.Balance.ChosenStepCarry);
		Visitor(FString(TEXT("balance.chosen_step_brake")), Tuning.Balance.ChosenStepBrake);
		Visitor(FString(TEXT("balance.chosen_step_hold")), Tuning.Balance.ChosenStepHold);
		Visitor(FString(TEXT("balance.follow_quick_catch")), Tuning.Balance.FollowQuickCatch);
		Visitor(FString(TEXT("balance.follow_quick_carried_mps")), Tuning.Balance.FollowQuickCarriedMps);
		Visitor(FString(TEXT("balance.follow_quick_width_cm")), Tuning.Balance.FollowQuickWidthCm);
		Visitor(FString(TEXT("balance.follow_quick_fore_aft_cm")), Tuning.Balance.FollowQuickForeAftCm);
		Visitor(FString(TEXT("balance.follow_shift_min_s")), Tuning.Balance.FollowShiftMinS);
		Visitor(FString(TEXT("balance.chosen_step_again")), Tuning.Balance.ChosenStepAgain);
		Visitor(FString(TEXT("balance.led_from_n")), Tuning.Balance.LedFromN);
		Visitor(FString(TEXT("balance.led_wait_s")), Tuning.Balance.LedWaitS);
		Visitor(FString(TEXT("balance.led_step_cm")), Tuning.Balance.LedStepCm);
		Visitor(FString(TEXT("balance.led_lean_share")), Tuning.Balance.LedLeanShare);
		Visitor(FString(TEXT("balance.leg_anatomic_hinge")), Tuning.Balance.LegAnatomicHinge);
		Visitor(FString(TEXT("balance.arm_twist_hold")), Tuning.Balance.ArmTwistHold);
		Visitor(FString(TEXT("balance.settle_follow_s")), Tuning.Balance.SettleFollowS);
		Visitor(FString(TEXT("balance.chosen_step_hold_back_s")), Tuning.Balance.ChosenStepHoldBackS);
		Visitor(FString(TEXT("balance.chosen_step_push")), Tuning.Balance.ChosenStepPush);
		Visitor(FString(TEXT("balance.follow_quick_s")), Tuning.Balance.FollowQuickS);
		Visitor(FString(TEXT("balance.follow_quick_margin_cm")), Tuning.Balance.FollowQuickMarginCm);
		Visitor(FString(TEXT("balance.follow_time_s")), Tuning.Balance.FollowTimeS);
		Visitor(FString(TEXT("balance.straight_step_foot")), Tuning.Balance.StraightStepFoot);
		Visitor(FString(TEXT("balance.follow_step")), Tuning.Balance.FollowStep);
		Visitor(FString(TEXT("balance.follow_wait_s")), Tuning.Balance.FollowWaitS);
		Visitor(FString(TEXT("balance.follow_shift_gain_per_s")), Tuning.Balance.FollowShiftGainPerS);
		Visitor(FString(TEXT("balance.regroup_always")), Tuning.Balance.RegroupAlways);
		Visitor(FString(TEXT("balance.regroup_held_n")), Tuning.Balance.RegroupHeldN);
		Visitor(FString(TEXT("balance.leg_step")), Tuning.Balance.LegStep);
		Visitor(FString(TEXT("balance.leg_step_from_ns")), Tuning.Balance.LegStepFromNs);
		Visitor(FString(TEXT("balance.regroup_max_steps")), Tuning.Balance.RegroupMaxSteps);
		Visitor(FString(TEXT("balance.regroup_inside_share")), Tuning.Balance.RegroupInsideShare);
		Visitor(FString(TEXT("balance.regroup_lead_gain")), Tuning.Balance.RegroupLeadGain);
		Visitor(FString(TEXT("balance.regroup_shift_gain_per_s")), Tuning.Balance.RegroupShiftGainPerS);
		Visitor(FString(TEXT("balance.regroup_lead_max_cm")), Tuning.Balance.RegroupLeadMaxCm);
		Visitor(FString(TEXT("balance.regroup_margin_cm")), Tuning.Balance.RegroupMarginCm);
		Visitor(FString(TEXT("balance.regroup_shift_max_s")), Tuning.Balance.RegroupShiftMaxS);
		Visitor(FString(TEXT("balance.arm_dead_cm")), Tuning.Balance.ArmDeadCm);
		Visitor(FString(TEXT("balance.arm_full_cm")), Tuning.Balance.ArmFullCm);
		Visitor(FString(TEXT("balance.arm_response_s")), Tuning.Balance.ArmResponseS);
		Visitor(FString(TEXT("reactions.flinch_weakening")), Tuning.Reactions.FlinchWeakening);
		Visitor(FString(TEXT("reactions.flinch_recovery_s")), Tuning.Reactions.FlinchRecoveryS);
		Visitor(FString(TEXT("reactions.flinch_pose_full_ns")), Tuning.Reactions.FlinchPoseFullNs);
		Visitor(FString(TEXT("reactions.flinch_give_deg")), Tuning.Reactions.FlinchGiveDeg);
		Visitor(FString(TEXT("reactions.double_over_ns")), Tuning.Reactions.DoubleOverNs);
		Visitor(FString(TEXT("reactions.double_over_s")), Tuning.Reactions.DoubleOverS);
		Visitor(FString(TEXT("reactions.double_over_in_s")), Tuning.Reactions.DoubleOverInS);
		Visitor(FString(TEXT("reactions.double_over_out_s")), Tuning.Reactions.DoubleOverOutS);
		Visitor(FString(TEXT("reactions.double_over_from")), Tuning.Reactions.DoubleOverFrom);
		Visitor(FString(TEXT("reactions.double_over_to")), Tuning.Reactions.DoubleOverTo);
		Visitor(FString(TEXT("reactions.knockdown_head_ns")), Tuning.Reactions.KnockdownHeadNs);
		Visitor(FString(TEXT("reactions.reflex_delay_s")), Tuning.Reactions.ReflexDelayS);
		Visitor(FString(TEXT("reactions.knee_give")), Tuning.Reactions.KneeGive);
		Visitor(FString(TEXT("reactions.lying_flinch")), Tuning.Reactions.LyingFlinch);
		Visitor(FString(TEXT("reactions.rising_flinch")), Tuning.Reactions.RisingFlinch);
		Visitor(FString(TEXT("reactions.knee_give_from_ns")), Tuning.Reactions.KneeGiveFromNs);
		Visitor(FString(TEXT("reactions.knee_give_full_ns")), Tuning.Reactions.KneeGiveFullNs);
		Visitor(FString(TEXT("reactions.knee_give_reach_cm")), Tuning.Reactions.KneeGiveReachCm);
		Visitor(FString(TEXT("reactions.knee_give_s")), Tuning.Reactions.KneeGiveS);
		Visitor(FString(TEXT("reactions.knee_give_weakening")), Tuning.Reactions.KneeGiveWeakening);
		Visitor(FString(TEXT("reactions.knee_give_hip")), Tuning.Reactions.KneeGiveHip);
		Visitor(FString(TEXT("reactions.knee_give_bend_deg")), Tuning.Reactions.KneeGiveBendDeg);
		Visitor(FString(TEXT("reactions.knee_fell_from_ns")), Tuning.Reactions.KneeFellFromNs);
		Visitor(FString(TEXT("reactions.sweep_fell_from_ns")), Tuning.Reactions.SweepFellFromNs);
		Visitor(FString(TEXT("reactions.sweep_load_share")), Tuning.Reactions.SweepLoadShare);
		Visitor(FString(TEXT("reactions.sweep_fell_from_mps")), Tuning.Reactions.SweepFellFromMps);
		Visitor(FString(TEXT("reactions.knockdown_head_from_mps")), Tuning.Reactions.KnockdownHeadFromMps);
		Visitor(FString(TEXT("reactions.sharp_from_mps")), Tuning.Reactions.SharpFromMps);
		Visitor(FString(TEXT("reactions.sharp_full_mps")), Tuning.Reactions.SharpFullMps);
		Visitor(FString(TEXT("reactions.sharp_ns")), Tuning.Reactions.SharpNs);
		Visitor(FString(TEXT("reactions.sharp_head_thing_ns")), Tuning.Reactions.SharpHeadThingNs);
		Visitor(FString(TEXT("reactions.sharp_head_from_mps")), Tuning.Reactions.SharpHeadFromMps);
		Visitor(FString(TEXT("reactions.sharp_head_full_mps")), Tuning.Reactions.SharpHeadFullMps);
		Visitor(FString(TEXT("reactions.sharp_leg_thing_ns")), Tuning.Reactions.SharpLegThingNs);
		Visitor(FString(TEXT("reactions.sharp_leg_from_mps")), Tuning.Reactions.SharpLegFromMps);
		Visitor(FString(TEXT("reactions.sharp_leg_full_mps")), Tuning.Reactions.SharpLegFullMps);
		Visitor(FString(TEXT("reactions.sharp_trunk_thing_ns")), Tuning.Reactions.SharpTrunkThingNs);
		Visitor(FString(TEXT("reactions.sharp_arm_thing_ns")), Tuning.Reactions.SharpArmThingNs);
		Visitor(FString(TEXT("reactions.sharp_trunk_light_ns")), Tuning.Reactions.SharpTrunkLightNs);
		Visitor(FString(TEXT("reactions.sharp_arm_from_mps")), Tuning.Reactions.SharpArmFromMps);
		Visitor(FString(TEXT("reactions.sharp_arm_full_mps")), Tuning.Reactions.SharpArmFullMps);
		Visitor(FString(TEXT("reactions.fell_by_speed_min_kg")), Tuning.Reactions.FellBySpeedMinKg);
		Visitor(FString(TEXT("reactions.fell_by_speed_driven_share")), Tuning.Reactions.FellBySpeedDrivenShare);
		Visitor(FString(TEXT("reactions.knockdown_head_speed_hands_only")), Tuning.Reactions.KnockdownHeadSpeedHandsOnly);
		Visitor(FString(TEXT("reactions.head_steady_damping")), Tuning.Reactions.HeadSteadyDamping);
		Visitor(FString(TEXT("reactions.head_steady_after_hit_s")), Tuning.Reactions.HeadSteadyAfterHitS);
		Visitor(FString(TEXT("reactions.second_blow_within_s")), Tuning.Reactions.SecondBlowWithinS);
		Visitor(FString(TEXT("reactions.pressure_s")), Tuning.Reactions.PressureS);
		Visitor(FString(TEXT("reactions.held_push_s")), Tuning.Reactions.HeldPushS);
		Visitor(FString(TEXT("reactions.thing_support")), Tuning.Reactions.ThingSupport);
		Visitor(FString(TEXT("reactions.hold_felt")), Tuning.Reactions.HoldFelt);
		Visitor(FString(TEXT("reactions.thing_support_max_up_mps")), Tuning.Reactions.ThingSupportMaxUpMps);
		Visitor(FString(TEXT("reactions.hit_by_speed")), Tuning.Reactions.HitBySpeed);
		Visitor(FString(TEXT("reactions.hit_none_mps")), Tuning.Reactions.HitNoneMps);
		Visitor(FString(TEXT("reactions.hit_full_mps")), Tuning.Reactions.HitFullMps);
		Visitor(FString(TEXT("reactions.hit_seen_margin_cm")), Tuning.Reactions.HitSeenMarginCm);
		Visitor(FString(TEXT("poses.blend_s")), Tuning.Poses.BlendS);
		const auto Pose = [&Visitor](const TCHAR* Name, auto& Values)
		{
			for (int32 Index = 0; Index < SandboxPoseJointCount; ++Index)
			{
				Visitor(FString::Printf(TEXT("poses.%s.%s.swing1_deg"), Name, SandboxPoseJoints[Index]), Values.Joints[Index].Swing1Deg);
				Visitor(FString::Printf(TEXT("poses.%s.%s.swing2_deg"), Name, SandboxPoseJoints[Index]), Values.Joints[Index].Swing2Deg);
				Visitor(FString::Printf(TEXT("poses.%s.%s.twist_deg"), Name, SandboxPoseJoints[Index]), Values.Joints[Index].TwistDeg);
			}
		};
		Pose(TEXT("stance"), Tuning.Poses.Stance);
		Pose(TEXT("flinch"), Tuning.Poses.Flinch);
		Pose(TEXT("double_over"), Tuning.Poses.DoubleOver);
		Visitor(FString(TEXT("poses.fall_blend_s")), Tuning.Poses.FallBlendS);
		Pose(TEXT("fall_back"), Tuning.Poses.FallBack);
		Pose(TEXT("fall_knockout"), Tuning.Poses.FallKnockout);
		Pose(TEXT("fall_forward"), Tuning.Poses.FallForward);
		Pose(TEXT("fall_side"), Tuning.Poses.FallSide);
		Pose(TEXT("balance_back"), Tuning.Poses.BalanceBack);
		Pose(TEXT("balance_forward"), Tuning.Poses.BalanceForward);
		Pose(TEXT("balance_side"), Tuning.Poses.BalanceSide);
		Pose(TEXT("roll_to_back"), Tuning.Poses.RollToBack);
		Pose(TEXT("roll_to_front"), Tuning.Poses.RollToFront);
		Pose(TEXT("roll_front_support"), Tuning.Poses.RollFrontSupport);
		Pose(TEXT("roll_back_support"), Tuning.Poses.RollBackSupport);
		Pose(TEXT("turn_gather"), Tuning.Poses.TurnGather);
		Pose(TEXT("turn_push"), Tuning.Poses.TurnPush);
		Pose(TEXT("turn_over"), Tuning.Poses.TurnOver);
		Pose(TEXT("turn_settle"), Tuning.Poses.TurnSettle);
		Pose(TEXT("fall_curl"), Tuning.Poses.FallCurl);
		Pose(TEXT("fall_sit"), Tuning.Poses.FallSit);
		Pose(TEXT("fall_turn"), Tuning.Poses.FallTurn);
		Pose(TEXT("fall_crouch"), Tuning.Poses.FallCrouch);
		Pose(TEXT("protect_head"), Tuning.Poses.ProtectHead);
		Pose(TEXT("protect_trunk"), Tuning.Poses.ProtectTrunk);
		Pose(TEXT("protect_groin"), Tuning.Poses.ProtectGroin);
		Pose(TEXT("protect_leg"), Tuning.Poses.ProtectLeg);
		Pose(TEXT("breath"), Tuning.Poses.Breath);
		Pose(TEXT("breath_front"), Tuning.Poses.BreathFront);
		Pose(TEXT("breath_sit"), Tuning.Poses.BreathSit);
		Pose(TEXT("breath_stand"), Tuning.Poses.BreathStand);
		Pose(TEXT("stoop"), Tuning.Poses.Stoop);
		Pose(TEXT("hurt_thigh"), Tuning.Poses.HurtThigh);
		Pose(TEXT("lie_back"), Tuning.Poses.LieBack);
		Pose(TEXT("fall_step_back"), Tuning.Poses.FallStepBack);
		Pose(TEXT("arm_pull"), Tuning.Poses.ArmPull);
		Pose(TEXT("fall_step_forward"), Tuning.Poses.FallStepForward);
		Pose(TEXT("fall_step_side"), Tuning.Poses.FallStepSide);
		Visitor(FString(TEXT("poses.fingers.weight")), Tuning.Poses.Fingers.Weight);
		Visitor(FString(TEXT("poses.fingers.blend_s")), Tuning.Poses.Fingers.BlendS);
		const auto Fingers = [&Visitor](const TCHAR* Name, auto& Values)
		{
			static const TCHAR* const FingerNames[5] = { TEXT("thumb"), TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky") };
			for (int32 Finger = 0; Finger < 5; ++Finger)
			{
				Visitor(FString::Printf(TEXT("poses.fingers.%s.%s_deg"), Name, FingerNames[Finger]), Values.CurlDeg[Finger]);
			}
			Visitor(FString::Printf(TEXT("poses.fingers.%s.spread_deg"), Name), Values.SpreadDeg);
		};
		Fingers(TEXT("rest"), Tuning.Poses.Fingers.Rest);
		Fingers(TEXT("fist"), Tuning.Poses.Fingers.Fist);
		Fingers(TEXT("splayed"), Tuning.Poses.Fingers.Splayed);
		Fingers(TEXT("flat"), Tuning.Poses.Fingers.Flat);
		Visitor(FString(TEXT("poses.idle.weight")), Tuning.Poses.IdleWeight);
		Visitor(FString(TEXT("poses.idle.sway_weight")), Tuning.Poses.IdleSwayWeight);
		Visitor(FString(TEXT("poses.idle.rate_wander")), Tuning.Poses.IdleRateWander);
		Visitor(FString(TEXT("poses.idle.wander_a_s")), Tuning.Poses.IdleWanderAS);
		Visitor(FString(TEXT("poses.idle.wander_b_s")), Tuning.Poses.IdleWanderBS);
		Visitor(FString(TEXT("getup.rest_s")), Tuning.GetUp.RestS);
		Visitor(FString(TEXT("getup.ease_s")), Tuning.GetUp.EaseS);
		Visitor(FString(TEXT("getup.rate")), Tuning.GetUp.Rate);
		Visitor(FString(TEXT("getup.end_s")), Tuning.GetUp.EndS);
		Visitor(FString(TEXT("getup.hold_force_n")), Tuning.GetUp.HoldForceN);
		Visitor(FString(TEXT("getup.stall_s")), Tuning.GetUp.StallS);
		Visitor(FString(TEXT("getup.wait_s")), Tuning.GetUp.WaitS);
		Visitor(FString(TEXT("getup.lost_cm")), Tuning.GetUp.LostCm);
		Visitor(FString(TEXT("getup.upright_deg")), Tuning.GetUp.UprightDeg);
		Visitor(FString(TEXT("getup.rest_per_ns_s")), Tuning.GetUp.RestPerNsS);
		Visitor(FString(TEXT("getup.rest_max_s")), Tuning.GetUp.RestMaxS);
		Visitor(FString(TEXT("getup.carry_n_per_m_per_kg")), Tuning.GetUp.CarryNPerMPerKg);
		Visitor(FString(TEXT("getup.carry_nm_per_rad_per_kg")), Tuning.GetUp.CarryNmPerRadPerKg);
		Visitor(FString(TEXT("getup.carry_damping_s")), Tuning.GetUp.CarryDampingS);
		Visitor(FString(TEXT("getup.carry_step_mps")), Tuning.GetUp.CarryStepMps);
		Visitor(FString(TEXT("getup.carry_max_weights")), Tuning.GetUp.CarryMaxWeights);
		Visitor(FString(TEXT("getup.carry_max_up_weights")), Tuning.GetUp.CarryMaxUpWeights);
		Visitor(FString(TEXT("getup.carry_max_nm_per_kg")), Tuning.GetUp.CarryMaxNmPerKg);
		Visitor(FString(TEXT("getup.carry_release_s")), Tuning.GetUp.CarryReleaseS);
		Visitor(FString(TEXT("getup.carry_yield_ns")), Tuning.GetUp.CarryYieldNs);
		Visitor(FString(TEXT("getup.hold_chain")), Tuning.GetUp.HoldChain);
		Visitor(FString(TEXT("getup.hold_chain_full_n")), Tuning.GetUp.HoldChainFullN);
		Visitor(FString(TEXT("getup.hold_chain_share")), Tuning.GetUp.HoldChainShare);
		Visitor(FString(TEXT("getup.hold_rest_full_n")), Tuning.GetUp.HoldRestFullN);
		Visitor(FString(TEXT("getup.hold_slow_from_n")), Tuning.GetUp.HoldSlowFromN);
		Visitor(FString(TEXT("getup.hold_press_pace")), Tuning.GetUp.HoldPressPace);
		Visitor(FString(TEXT("getup.hit_back_s")), Tuning.GetUp.HitBackS);
		Visitor(FString(TEXT("getup.hit_frees_part")), Tuning.GetUp.HitFreesPart);
		Visitor(FString(TEXT("getup.hit_frees_links")), Tuning.GetUp.HitFreesLinks);
		Visitor(FString(TEXT("getup.hit_frees_full_ns")), Tuning.GetUp.HitFreesFullNs);
		Visitor(FString(TEXT("getup.strict_release")), Tuning.GetUp.StrictRelease);
		Visitor(FString(TEXT("getup.start_blend_s")), Tuning.GetUp.StartBlendS);
		Visitor(FString(TEXT("getup.start_order")), Tuning.GetUp.StartOrder);
		Visitor(FString(TEXT("getup.start_order_roll")), Tuning.GetUp.StartOrderRoll);
		Visitor(FString(TEXT("getup.start_from_target")), Tuning.GetUp.StartFromTarget);
		Visitor(FString(TEXT("getup.give_up_lie_cm")), Tuning.GetUp.GiveUpLieCm);
		Visitor(FString(TEXT("getup.lag_pace")), Tuning.GetUp.LagPace);
		Visitor(FString(TEXT("getup.lag_pace_from_deg")), Tuning.GetUp.LagPaceFromDeg);
		Visitor(FString(TEXT("getup.lag_pace_to_deg")), Tuning.GetUp.LagPaceToDeg);
		Visitor(FString(TEXT("getup.lag_pace_min")), Tuning.GetUp.LagPaceMin);
		Visitor(FString(TEXT("getup.lag_pace_s")), Tuning.GetUp.LagPaceS);
		Visitor(FString(TEXT("getup.start_order_s")), Tuning.GetUp.StartOrderS);
		Visitor(FString(TEXT("getup.start_arms_at")), Tuning.GetUp.StartArmsAt);
		Visitor(FString(TEXT("getup.start_legs_at")), Tuning.GetUp.StartLegsAt);
		Visitor(FString(TEXT("getup.start_part_share")), Tuning.GetUp.StartPartShare);
		Visitor(FString(TEXT("getup.start_knees_first")), Tuning.GetUp.StartKneesFirst);
		Visitor(FString(TEXT("getup.start_knees_at")), Tuning.GetUp.StartKneesAt);
		Visitor(FString(TEXT("getup.ease_damping_floor")), Tuning.GetUp.EaseDampingFloor);
		Visitor(FString(TEXT("getup.match_window_s")), Tuning.GetUp.MatchWindowS);
		Visitor(FString(TEXT("getup.match_pelvis")), Tuning.GetUp.MatchPelvis);
		Visitor(FString(TEXT("getup.match_trunk")), Tuning.GetUp.MatchTrunk);
		Visitor(FString(TEXT("getup.match_hands")), Tuning.GetUp.MatchHands);
		Visitor(FString(TEXT("getup.match_elbows")), Tuning.GetUp.MatchElbows);
		Visitor(FString(TEXT("getup.match_feet")), Tuning.GetUp.MatchFeet);
		Visitor(FString(TEXT("getup.match_knees")), Tuning.GetUp.MatchKnees);
		Visitor(FString(TEXT("getup.match_up_cm_per_deg")), Tuning.GetUp.MatchUpCmPerDeg);
		Visitor(FString(TEXT("getup.match_given_up_cm")), Tuning.GetUp.MatchGivenUpCm);
		Visitor(FString(TEXT("getup.match_late_cm_per_s")), Tuning.GetUp.MatchLateCmPerS);
		Visitor(FString(TEXT("getup.roll")), Tuning.GetUp.Roll);
		Visitor(FString(TEXT("getup.roll_side_deg")), Tuning.GetUp.RollSideDeg);
		Visitor(FString(TEXT("getup.roll_done_deg")), Tuning.GetUp.RollDoneDeg);
		Visitor(FString(TEXT("getup.roll_s")), Tuning.GetUp.RollS);
		Visitor(FString(TEXT("getup.roll_way")), Tuning.GetUp.RollWay);
		Visitor(FString(TEXT("getup.roll_blend_s")), Tuning.GetUp.RollBlendS);
		Visitor(FString(TEXT("getup.roll_push")), Tuning.GetUp.RollPush);
		Visitor(FString(TEXT("getup.roll_staged")), Tuning.GetUp.RollStaged);
		Visitor(FString(TEXT("getup.roll_limbs_s")), Tuning.GetUp.RollLimbsS);
		Visitor(FString(TEXT("getup.roll_trunk_s")), Tuning.GetUp.RollTrunkS);
		Visitor(FString(TEXT("getup.turn_front")), Tuning.GetUp.TurnFront);
		Visitor(FString(TEXT("getup.turn_away")), Tuning.GetUp.TurnAway);
		Visitor(FString(TEXT("getup.turn_palm")), Tuning.GetUp.TurnPalm);
		Visitor(FString(TEXT("getup.turn_palm_from_deg")), Tuning.GetUp.TurnPalmFromDeg);
		Visitor(FString(TEXT("getup.turn_palm_out_cm")), Tuning.GetUp.TurnPalmOutCm);
		Visitor(FString(TEXT("getup.turn_palm_back_cm")), Tuning.GetUp.TurnPalmBackCm);
		Visitor(FString(TEXT("getup.turn_palm_blend_s")), Tuning.GetUp.TurnPalmBlendS);
		Visitor(FString(TEXT("getup.turn_palm_release_s")), Tuning.GetUp.TurnPalmReleaseS);
		Visitor(FString(TEXT("getup.turn_palm_prop_s")), Tuning.GetUp.TurnPalmPropS);
		Visitor(FString(TEXT("getup.turn_palm_hold_s")), Tuning.GetUp.TurnPalmHoldS);
		Visitor(FString(TEXT("getup.turn_gather_s")), Tuning.GetUp.TurnGatherS);
		Visitor(FString(TEXT("getup.turn_push_s")), Tuning.GetUp.TurnPushS);
		Visitor(FString(TEXT("getup.turn_over_s")), Tuning.GetUp.TurnOverS);
		Visitor(FString(TEXT("getup.turn_settle_s")), Tuning.GetUp.TurnSettleS);
		Visitor(FString(TEXT("getup.turn_free_s")), Tuning.GetUp.TurnFreeS);
		Visitor(FString(TEXT("getup.turn_prop_from_s")), Tuning.GetUp.TurnPropFromS);
		Visitor(FString(TEXT("getup.roll_still_s")), Tuning.GetUp.RollStillS);
		Visitor(FString(TEXT("getup.roll_still_dps")), Tuning.GetUp.RollStillDps);
		Visitor(FString(TEXT("getup.roll_still_propped")), Tuning.GetUp.RollStillPropped);
		Visitor(FString(TEXT("getup.turn_wait_s")), Tuning.GetUp.TurnWaitS);
		Visitor(FString(TEXT("getup.turn_side_deg")), Tuning.GetUp.TurnSideDeg);
		Visitor(FString(TEXT("getup.fit_surface")), Tuning.GetUp.FitSurface);
		Visitor(FString(TEXT("getup.over_surface")), Tuning.GetUp.OverSurface);
		Visitor(FString(TEXT("getup.over_surface_cm")), Tuning.GetUp.OverSurfaceCm);
		Visitor(FString(TEXT("getup.over_feet_cm")), Tuning.GetUp.OverFeetCm);
		Visitor(FString(TEXT("getup.over_from_s")), Tuning.GetUp.OverFromS);
		Visitor(FString(TEXT("getup.over_to_s")), Tuning.GetUp.OverToS);
		Visitor(FString(TEXT("getup.stood_one_foot_s")), Tuning.GetUp.StoodOneFootS);
		Visitor(FString(TEXT("getup.held_up_carry")), Tuning.GetUp.HeldUpCarry);
		Visitor(FString(TEXT("getup.lift_cap_share")), Tuning.GetUp.LiftCapShare);
		Visitor(FString(TEXT("getup.lift_drop_s")), Tuning.GetUp.LiftDropS);
		Visitor(FString(TEXT("getup.lift_back_s")), Tuning.GetUp.LiftBackS);
		Visitor(FString(TEXT("getup.lift_release_share")), Tuning.GetUp.LiftReleaseShare);
		Visitor(FString(TEXT("getup.stood_one_foot_share")), Tuning.GetUp.StoodOneFootShare);
		Visitor(FString(TEXT("getup.keep_risen_stance_cm")), Tuning.GetUp.KeepRisenStanceCm);
		Visitor(FString(TEXT("getup.over_shins_cm")), Tuning.GetUp.OverShinsCm);
		Visitor(FString(TEXT("getup.over_lost_cm")), Tuning.GetUp.OverLostCm);
		Visitor(FString(TEXT("getup.table_palms")), Tuning.GetUp.TablePalms);
		Visitor(FString(TEXT("getup.table_palm_out_cm")), Tuning.GetUp.TablePalmOutCm);
		Visitor(FString(TEXT("getup.table_palm_back_cm")), Tuning.GetUp.TablePalmBackCm);
		Visitor(FString(TEXT("getup.table_palm_approach_cm")), Tuning.GetUp.TablePalmApproachCm);
		Visitor(FString(TEXT("getup.table_palm_press_cm")), Tuning.GetUp.TablePalmPressCm);
		Visitor(FString(TEXT("getup.table_palm_blend_s")), Tuning.GetUp.TablePalmBlendS);
		Visitor(FString(TEXT("getup.table_palm_in_s")), Tuning.GetUp.TablePalmInS);
		Visitor(FString(TEXT("getup.table_palm_s")), Tuning.GetUp.TablePalmS);
		Visitor(FString(TEXT("getup.table_palm_strength")), Tuning.GetUp.TablePalmStrength);
		Visitor(FString(TEXT("getup.table_palm_min_cm")), Tuning.GetUp.TablePalmMinCm);
		Visitor(FString(TEXT("getup.table_palm_reach_min_share")), Tuning.GetUp.TablePalmReachMinShare);
		Visitor(FString(TEXT("getup.table_palm_travel_strength")), Tuning.GetUp.TablePalmTravelStrength);
		Visitor(FString(TEXT("getup.table_palm_on_s")), Tuning.GetUp.TablePalmOnS);
		Visitor(FString(TEXT("getup.table_palm_on_cm")), Tuning.GetUp.TablePalmOnCm);
		Visitor(FString(TEXT("getup.table_palm_lift_s")), Tuning.GetUp.TablePalmLiftS);
		Visitor(FString(TEXT("getup.table_palm_lift_back_cm")), Tuning.GetUp.TablePalmLiftBackCm);
		Visitor(FString(TEXT("getup.table_palm_lift_out_cm")), Tuning.GetUp.TablePalmLiftOutCm);
		Visitor(FString(TEXT("getup.table_palm_aim_fade_from_deg")), Tuning.GetUp.TablePalmAimFadeFromDeg);
		Visitor(FString(TEXT("getup.table_palm_aim_fade_to_deg")), Tuning.GetUp.TablePalmAimFadeToDeg);
		Visitor(FString(TEXT("getup.table_rate")), Tuning.GetUp.TableRate);
		Visitor(FString(TEXT("getup.table_palm_edge_cm")), Tuning.GetUp.TablePalmEdgeCm);
		Visitor(FString(TEXT("getup.table_palm_elbow_out")), Tuning.GetUp.TablePalmElbowOut);
		Visitor(FString(TEXT("getup.table_palm_elbow_back")), Tuning.GetUp.TablePalmElbowBack);
		Visitor(FString(TEXT("getup.table_palm_elbow_down")), Tuning.GetUp.TablePalmElbowDown);
		Visitor(FString(TEXT("getup.table_palm_ahead_cm")), Tuning.GetUp.TablePalmAheadCm);
		Visitor(FString(TEXT("getup.table_palm_elbow_fore")), Tuning.GetUp.TablePalmElbowFore);
		Visitor(FString(TEXT("getup.table_push_s")), Tuning.GetUp.TablePushS);
		Visitor(FString(TEXT("getup.table_push_legs_at")), Tuning.GetUp.TablePushLegsAt);
		Visitor(FString(TEXT("getup.table_push_spine_at")), Tuning.GetUp.TablePushSpineAt);
		Visitor(FString(TEXT("getup.table_push_chest_at")), Tuning.GetUp.TablePushChestAt);
		Visitor(FString(TEXT("getup.table_push_head_at")), Tuning.GetUp.TablePushHeadAt);
		Visitor(FString(TEXT("getup.table_push_part_share")), Tuning.GetUp.TablePushPartShare);
		Visitor(FString(TEXT("getup.table_step")), Tuning.GetUp.TableStep);
		Visitor(FString(TEXT("getup.table_step_at")), Tuning.GetUp.TableStepAt);
		Visitor(FString(TEXT("getup.table_step_cm")), Tuning.GetUp.TableStepCm);
		Visitor(FString(TEXT("getup.table_step_lift_cm")), Tuning.GetUp.TableStepLiftCm);
		Visitor(FString(TEXT("getup.table_step_s")), Tuning.GetUp.TableStepS);
		Visitor(FString(TEXT("getup.table_step_blend_s")), Tuning.GetUp.TableStepBlendS);
		Visitor(FString(TEXT("getup.table_release_share")), Tuning.GetUp.TableReleaseShare);
		Visitor(FString(TEXT("getup.table_release_s")), Tuning.GetUp.TableReleaseS);
		Visitor(FString(TEXT("getup.table_legs")), Tuning.GetUp.TableLegs);
		Visitor(FString(TEXT("getup.table_from_s")), Tuning.GetUp.TableFromS);
		Visitor(FString(TEXT("getup.table_to_s")), Tuning.GetUp.TableToS);
		Visitor(FString(TEXT("getup.fit_floor")), Tuning.GetUp.FitFloor);
		Visitor(FString(TEXT("getup.fit_ease_s")), Tuning.GetUp.FitEaseS);
		Visitor(FString(TEXT("getup.fit_free_z")), Tuning.GetUp.FitFreeZ);
		Visitor(FString(TEXT("getup.drag")), Tuning.GetUp.Drag);
		Visitor(FString(TEXT("getup.drag_force_n")), Tuning.GetUp.DragForceN);
		Visitor(FString(TEXT("getup.drag_s")), Tuning.GetUp.DragS);
		Visitor(FString(TEXT("getup.drag_mps")), Tuning.GetUp.DragMps);
		Visitor(FString(TEXT("getup.drag_free_s")), Tuning.GetUp.DragFreeS);
		Visitor(FString(TEXT("getup.arm_answer")), Tuning.GetUp.ArmAnswer);
		Visitor(FString(TEXT("getup.arm_yield_scale")), Tuning.GetUp.ArmYieldScale);
		Visitor(FString(TEXT("getup.arm_reach_cm")), Tuning.GetUp.ArmReachCm);
		Visitor(FString(TEXT("getup.arm_pull_scale")), Tuning.GetUp.ArmPullScale);
		Visitor(FString(TEXT("getup.arm_pull_in_cm")), Tuning.GetUp.ArmPullInCm);
		Visitor(FString(TEXT("getup.arm_follow_s")), Tuning.GetUp.ArmFollowS);
		Visitor(FString(TEXT("motion.contact_cm")), Tuning.Motion.ContactCm);
		Visitor(FString(TEXT("motion.contact_mps")), Tuning.Motion.ContactMps);
	}

	const TCHAR* const IdleAnimationKey = TEXT("poses.idle.animation");

	/** Calls Visitor(name, text) for every clip of the fall's blend, and the motion library's list (the get-up's clips are its). */
	template <typename TuningType, typename VisitorType>
	void VisitClips(TuningType& Tuning, VisitorType&& Visitor)
	{
		Visitor(TEXT("motion.library"), Tuning.Motion.Library);
		Visitor(TEXT("fall.clip_reach_forward"), Tuning.FallAim.ClipReachForward);
		Visitor(TEXT("fall.clip_reach_back"), Tuning.FallAim.ClipReachBack);
		Visitor(TEXT("fall.clip_reach_left"), Tuning.FallAim.ClipReachLeft);
		Visitor(TEXT("fall.clip_reach_right"), Tuning.FallAim.ClipReachRight);
		Visitor(TEXT("balance.clip_stumble_left"), Tuning.Balance.ClipStumbleLeft);
		Visitor(TEXT("balance.clip_stumble_left_stop"), Tuning.Balance.ClipStumbleLeftStop);
		Visitor(TEXT("balance.clip_stumble_right"), Tuning.Balance.ClipStumbleRight);
		Visitor(TEXT("balance.clip_stumble_right_stop"), Tuning.Balance.ClipStumbleRightStop);
		Visitor(TEXT("balance.pull_walk_ways"), Tuning.Balance.PullWalkWays);
	}
}

FSandboxPose FSandboxPoseTuning::Mirrored(const FSandboxPose& Pose)
{
	FSandboxPose Result;
	for (int32 Index = 0; Index < SandboxPoseJointCount; ++Index)
	{
		const FString Name(SandboxPoseJoints[Index]);
		const bool bLeft = Name.EndsWith(TEXT("_l"));
		const bool bRight = Name.EndsWith(TEXT("_r"));
		if (!bLeft && !bRight)
		{
			// A joint of the trunk: bending forward and back stays, bending sideways and twisting turn round.
			Result.Joints[Index] = Pose.Joints[Index];
			Result.Joints[Index].Swing2Deg = -Pose.Joints[Index].Swing2Deg;
			Result.Joints[Index].TwistDeg = -Pose.Joints[Index].TwistDeg;
			continue;
		}
		// The same angles on the joint of the other side give the mirror-image motion.
		const FString Other = Name.LeftChop(1) + (bLeft ? TEXT("r") : TEXT("l"));
		for (int32 From = 0; From < SandboxPoseJointCount; ++From)
		{
			if (Other == SandboxPoseJoints[From])
			{
				Result.Joints[Index] = Pose.Joints[From];
			}
		}
	}
	return Result;
}

const TCHAR* const SandboxJointKinds[SandboxJointKindCount] = {
	TEXT("spine_02"), TEXT("spine_04"), TEXT("neck_01"), TEXT("head"), TEXT("clavicle"), TEXT("upperarm"), TEXT("lowerarm"), TEXT("hand"),
	TEXT("thigh"), TEXT("calf"), TEXT("foot"), TEXT("ball") };

const FSandboxJointScale* FSandboxBodyTuning::JointScale(FName ChildBone) const
{
	return JointScaleOfKind(JointKindOf(ChildBone));
}

int32 FSandboxBodyTuning::JointKindOf(FName ChildBone)
{
	FString Kind = ChildBone.ToString();
	if (Kind.EndsWith(TEXT("_l")) || Kind.EndsWith(TEXT("_r")))
	{
		Kind = Kind.LeftChop(2);
	}
	for (int32 Index = 0; Index < SandboxJointKindCount; ++Index)
	{
		if (Kind == SandboxJointKinds[Index])
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

const TCHAR* const SandboxPoseJoints[SandboxPoseJointCount] = {
	TEXT("spine_02"), TEXT("spine_04"), TEXT("neck_01"),
	TEXT("clavicle_l"), TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"),
	TEXT("clavicle_r"), TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"),
	TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"),
	TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r") };

void FSandboxBodyTuning::ListValues(TArray<TPair<FString, double>>& OutValues) const
{
	OutValues.Reset();
	VisitValues(*this, [&OutValues](const FString& Key, const double& Value) { OutValues.Emplace(Key, Value); });
}

bool FSandboxBodyTuning::SetValue(const FString& Key, double Value, FString& OutError)
{
	bool bFound = false;
	VisitValues(*this, [&](const FString& Candidate, double& Target)
	{
		if (Candidate == Key)
		{
			Target = Value;
			bFound = true;
		}
	});
	if (!bFound)
	{
		OutError = FString::Printf(TEXT("'%s' is not a tuning value"), *Key);
	}
	return bFound;
}

namespace
{
	/** Calls Visitor(name, bone) for every bone of the rig. */
	template <typename RigType, typename VisitorType>
	void VisitRig(RigType& Rig, VisitorType&& Visitor)
	{
		Visitor(TEXT("rig.pelvis"), Rig.Pelvis);
		Visitor(TEXT("rig.chest"), Rig.Chest);
		Visitor(TEXT("rig.head"), Rig.Head);
		Visitor(TEXT("rig.head_if_own"), Rig.HeadIfOwn);
		Visitor(TEXT("rig.foot_left"), Rig.FootLeft);
		Visitor(TEXT("rig.foot_right"), Rig.FootRight);
	}
}

void FSandboxBodyTuning::DeclareParams(FSandboxParamStore& Params)
{
	FSandboxBodyTuning Names;
	VisitValues(Names, [&Params](const FString& Key, double&) { Params.DeclareNumber(Key); });
	VisitRig(Names.Rig, [&Params](const TCHAR* Key, FName&) { Params.DeclareString(Key); });
	Params.DeclareString(IdleAnimationKey);
	VisitClips(Names, [&Params](const TCHAR* Key, FString&) { Params.DeclareString(Key); });
	for (const TCHAR* State : StateNames)
	{
		Params.DeclareState(State);
	}

	// The base values, and every state that sets something, must give a tuning the body can use.
	Params.AddValidator([](const FSandboxParamStore& Store, FString& OutError)
	{
		FSandboxBodyTuning Tuning;
		if (!FromParams(Store, FString(), Tuning, OutError))
		{
			return false;
		}
		TArray<FString> States;
		Store.GetStatesInUse(States);
		for (const FString& State : States)
		{
			if (!FromParams(Store, State, Tuning, OutError))
			{
				OutError = FString::Printf(TEXT("state '%s': %s"), *State, *OutError);
				return false;
			}
		}
		return true;
	});
}

bool FSandboxBodyTuning::FromParams(const FSandboxParamStore& Params, const FString& State, FSandboxBodyTuning& OutTuning, FString& OutError)
{
	OutTuning = FSandboxBodyTuning();
	FString Missing;
	VisitValues(OutTuning, [&](const FString& Key, double& Target)
	{
		if (!Params.FindNumber(Key, State, Target) && Missing.IsEmpty())
		{
			Missing = Key;
		}
	});
	VisitRig(OutTuning.Rig, [&](const TCHAR* Key, FName& Bone)
	{
		FString Name;
		if (Params.FindString(Key, Name))
		{
			Bone = FName(*Name);
		}
		else if (Missing.IsEmpty())
		{
			Missing = Key;
		}
	});
	if (!Params.FindString(IdleAnimationKey, OutTuning.Poses.IdleAnimation) && Missing.IsEmpty())
	{
		Missing = IdleAnimationKey;
	}
	VisitClips(OutTuning, [&](const TCHAR* Key, FString& Path)
	{
		if (!Params.FindString(Key, Path) && Missing.IsEmpty())
		{
			Missing = Key;
		}
	});
	if (!Missing.IsEmpty())
	{
		OutError = FString::Printf(TEXT("'%s' is missing from the tuning files"), *Missing);
		return false;
	}
	return OutTuning.Validate(OutError);
}

namespace
{
	/** Each visited value's place in the struct by its name, or none when a value lies outside it. Made once a process. */
	const TMap<FString, int32>* ValuePlaces()
	{
		static const TOptional<TMap<FString, int32>> Places = []() -> TOptional<TMap<FString, int32>>
		{
			static FSandboxBodyTuning Probe;
			const UPTRINT Start = reinterpret_cast<UPTRINT>(&Probe);
			TMap<FString, int32> Out;
			bool bInside = true;
			VisitValues(Probe, [&](const FString& Key, double& Target)
			{
				const UPTRINT At = reinterpret_cast<UPTRINT>(&Target);
				if (At < Start || At + sizeof(double) > Start + sizeof(FSandboxBodyTuning) || Out.Contains(Key))
				{
					bInside = false;
					return;
				}
				Out.Add(Key, static_cast<int32>(At - Start));
			});
			if (!bInside)
			{
				UE_LOG(LogSandbox, Warning, TEXT("Body tuning: a value lies outside the struct or is visited twice; each state's tuning is read by name"));
				return {};
			}
			return Out;
		}();
		return Places.IsSet() ? &Places.GetValue() : nullptr;
	}
}

bool FSandboxBodyTuning::ValuesHavePlaces()
{
	return ValuePlaces() != nullptr;
}

bool FSandboxBodyTuning::FromParamsOver(const FSandboxParamStore& Params, const FString& State, const FSandboxBodyTuning& Base, FSandboxBodyTuning& OutTuning, FString& OutError)
{
	const TMap<FString, int32>* Places = ValuePlaces();
	if (!Places)
	{
		return FromParams(Params, State, OutTuning, OutError);
	}
	// FromParams takes for each name the state's own value if it has one, else the value without a state: the base, with the state's
	// numbers over it. A state's number that is no value of the body's (another module's) is one FromParams never asks for.
	OutTuning = Base;
	uint8* const Into = reinterpret_cast<uint8*>(&OutTuning);
	for (const TPair<FString, double>& Entry : Params.GetStateNumbers(State))
	{
		if (const int32* Place = Places->Find(Entry.Key))
		{
			*reinterpret_cast<double*>(Into + *Place) = Entry.Value;
		}
	}
	return OutTuning.Validate(OutError);
}

bool FSandboxBodyTuning::HasSameValues(const FSandboxBodyTuning& Other) const
{
	TArray<TPair<FString, double>> Mine, Theirs;
	ListValues(Mine);
	Other.ListValues(Theirs);
	return Mine == Theirs;
}

bool FSandboxBodyTuning::HasSameTexts(const FSandboxBodyTuning& Other) const
{
	TArray<FString> Mine = { Poses.IdleAnimation };
	TArray<FString> Theirs = { Other.Poses.IdleAnimation };
	VisitClips(*this, [&Mine](const TCHAR*, const FString& Text) { Mine.Add(Text); });
	VisitClips(Other, [&Theirs](const TCHAR*, const FString& Text) { Theirs.Add(Text); });
	return Mine == Theirs;
}

const FSandboxMuscleTuning& FSandboxBodyTuning::Muscle(ESandboxMuscleGroup Group) const
{
	switch (Group)
	{
	case ESandboxMuscleGroup::Neck: return Neck;
	case ESandboxMuscleGroup::Arms: return Arms;
	case ESandboxMuscleGroup::Legs: return Legs;
	case ESandboxMuscleGroup::Toes: return Toes;
	default: return Spine;
	}
}

bool FSandboxBodyTuning::Validate(FString& OutError) const
{
	const TPair<const TCHAR*, const FSandboxMuscleTuning*> Muscles[] = {
		{ TEXT("muscles.spine"), &Spine }, { TEXT("muscles.neck"), &Neck }, { TEXT("muscles.arms"), &Arms }, { TEXT("muscles.legs"), &Legs }, { TEXT("muscles.toes"), &Toes } };
	for (const TPair<const TCHAR*, const FSandboxMuscleTuning*>& Entry : Muscles)
	{
		if (!CheckRange(Entry.Value->StiffnessNmPerRad, MaxAngularStiffness, Entry.Key, TEXT("stiffness_nm_per_rad"), OutError) ||
			!CheckRange(Entry.Value->DampingS, MaxDampingS, Entry.Key, TEXT("damping_s"), OutError) ||
			!CheckRange(Entry.Value->MaxTorqueNm, MaxTorque, Entry.Key, TEXT("max_torque_nm"), OutError) ||
			!CheckRange(Entry.Value->PoseVelocityShare, 1.0, Entry.Key, TEXT("pose_velocity_share"), OutError) ||
			!CheckRange(Entry.Value->WeightShare, 1.5, Entry.Key, TEXT("weight_share"), OutError))
		{
			return false;
		}
	}

	for (int32 Kind = 0; Kind < SandboxJointKindCount; ++Kind)
	{
		if (!CheckRange(Joints[Kind].StiffnessScale, 20.0, SandboxJointKinds[Kind], TEXT("stiffness_scale"), OutError) ||
			!CheckRange(Joints[Kind].DampingScale, 20.0, SandboxJointKinds[Kind], TEXT("damping_scale"), OutError) ||
			!CheckRange(Joints[Kind].MaxTorqueScale, 20.0, SandboxJointKinds[Kind], TEXT("max_torque_scale"), OutError))
		{
			return false;
		}
	}
	for (int32 Level = 0; Level < SandboxToneCount; ++Level)
	{
		for (int32 Group = 0; Group < 5; ++Group)
		{
			if (!CheckRange(Tone.Stiffness[Level][Group], 20.0, TEXT("tone"), TEXT("stiffness"), OutError) || !CheckRange(Tone.Damping[Level][Group], 20.0, TEXT("tone"), TEXT("damping"), OutError))
			{
				return false;
			}
		}
	}
	for (int32 Group = 0; Group < 5; ++Group)
	{
		if (!CheckRange(Tone.Standing[Group], 3.0, TEXT("tone.standing"), TEXT("level"), OutError) || Tone.Standing[Group] != FMath::RoundToDouble(Tone.Standing[Group]))
		{
			OutError = TEXT("tone.standing.<group> must be a level: 0 limp, 1 relaxed, 2 ready, 3 braced");
			return false;
		}
	}
	if (!CheckRange(Tone.RiseS, 10.0, TEXT("tone"), TEXT("rise_s"), OutError) || !CheckRange(Tone.FallS, 10.0, TEXT("tone"), TEXT("fall_s"), OutError) ||
		!CheckRange(Tone.BraceFromNs, 1000.0, TEXT("tone"), TEXT("brace_from_ns"), OutError) || !CheckRange(Tone.BraceDelayS, 2.0, TEXT("tone"), TEXT("brace_delay_s"), OutError) ||
		!CheckRange(Tone.BraceHoldS, 30.0, TEXT("tone"), TEXT("brace_hold_s"), OutError) || !CheckRange(Tone.UprightOnly, 1.0, TEXT("tone"), TEXT("upright_only"), OutError) ||
		!CheckRange(Tone.RelaxedCalmOnly, 1.0, TEXT("tone"), TEXT("relaxed_calm_only"), OutError))
	{
		return false;
	}
	for (int32 Kind = 0; Kind < SandboxJointKindCount; ++Kind)
	{
		if (!CheckRange(Tone.RelaxedJointStiffness[Kind], 20.0, TEXT("tone.relaxed_joints"), TEXT("stiffness"), OutError) ||
			!CheckRange(Tone.RelaxedJointDamping[Kind], 20.0, TEXT("tone.relaxed_joints"), TEXT("damping"), OutError) ||
			!CheckRange(Tone.RelaxedJointMaxTorque[Kind], 20.0, TEXT("tone.relaxed_joints"), TEXT("max_torque"), OutError))
		{
			return false;
		}
	}
	if (!CheckRange(Perception.Enabled, 1.0, TEXT("perception"), TEXT("enabled"), OutError) || !CheckRange(Perception.ViewHalfAngleDeg, 180.0, TEXT("perception"), TEXT("view_half_angle_deg"), OutError) ||
		!CheckRange(Perception.NoticeS, 10.0, TEXT("perception"), TEXT("notice_s"), OutError) || !CheckRange(Perception.ThreatSpeedMps, 50.0, TEXT("perception"), TEXT("threat_speed_mps"), OutError) ||
		!CheckRange(Perception.ThreatTimeS, 10.0, TEXT("perception"), TEXT("threat_time_s"), OutError) || !CheckRange(Perception.ThreatNearCm, 200.0, TEXT("perception"), TEXT("threat_near_cm"), OutError) ||
		!CheckRange(Perception.HeadRadiusCm, 50.0, TEXT("perception"), TEXT("head_radius_cm"), OutError) || !CheckRange(Perception.TrunkRadiusCm, 100.0, TEXT("perception"), TEXT("trunk_radius_cm"), OutError) ||
		!CheckRange(Perception.ThingRadiusCm, 100.0, TEXT("perception"), TEXT("thing_radius_cm"), OutError) ||
		!CheckRange(Perception.Gaze, 1.0, TEXT("perception"), TEXT("gaze"), OutError) || !CheckRange(Perception.GazeHeadShare, 1.0, TEXT("perception"), TEXT("gaze_head_share"), OutError) ||
		!CheckRange(Perception.GazeSpeedDps, 2000.0, TEXT("perception"), TEXT("gaze_speed_dps"), OutError) || !CheckRange(Perception.GazeMaxYawDeg, 90.0, TEXT("perception"), TEXT("gaze_max_yaw_deg"), OutError) ||
		!CheckRange(Perception.GazeMaxPitchDeg, 90.0, TEXT("perception"), TEXT("gaze_max_pitch_deg"), OutError) || !CheckRange(Perception.GazeDwellS, 10.0, TEXT("perception"), TEXT("gaze_dwell_s"), OutError) ||
		!CheckRange(Perception.GazeMoveMps, 20.0, TEXT("perception"), TEXT("gaze_move_mps"), OutError) ||
		!CheckRange(Perception.GazeRiseS, 2.0, TEXT("perception"), TEXT("gaze_rise_s"), OutError) ||
		!CheckRange(Perception.Anticipate, 1.0, TEXT("perception"), TEXT("anticipate"), OutError) || !CheckRange(Perception.ReactS, 2.0, TEXT("perception"), TEXT("react_s"), OutError) ||
		!CheckRange(Perception.AnticipateHoldS, 10.0, TEXT("perception"), TEXT("anticipate_hold_s"), OutError) || !CheckRange(Perception.AnticipatePoseS, 2.0, TEXT("perception"), TEXT("anticipate_pose_s"), OutError) ||
		!CheckRange(Perception.AnticipateNear, 1.0, TEXT("perception"), TEXT("anticipate_near"), OutError))
	{
		return false;
	}
	if (!CheckRange(Perception.Guard, 1.0, TEXT("perception"), TEXT("guard"), OutError) || !CheckRange(Perception.GuardTimeS, 5.0, TEXT("perception"), TEXT("guard_time_s"), OutError) ||
		!CheckRange(Perception.GuardReachCm, 80.0, TEXT("perception"), TEXT("guard_reach_cm"), OutError) || !CheckRange(Perception.GuardHoldS, 10.0, TEXT("perception"), TEXT("guard_hold_s"), OutError) ||
		!CheckRange(Perception.GuardBlendS, 2.0, TEXT("perception"), TEXT("guard_blend_s"), OutError) ||
		!CheckRange(Perception.GuardBoth, 1.0, TEXT("perception"), TEXT("guard_both"), OutError) ||
		!CheckRange(Perception.GuardNearCm, 60.0, TEXT("perception"), TEXT("guard_near_cm"), OutError) ||
		!CheckRange(Perception.GuardSpreadCm, 40.0, TEXT("perception"), TEXT("guard_spread_cm"), OutError) ||
		!CheckRange(Perception.GuardUpCm, 40.0, TEXT("perception"), TEXT("guard_up_cm"), OutError) ||
		!CheckRange(Perception.GuardPalmShare, 1.0, TEXT("perception"), TEXT("guard_palm_share"), OutError) ||
		!CheckRange(Perception.GuardGraded, 1.0, TEXT("perception"), TEXT("guard_graded"), OutError) ||
		!CheckRange(Perception.GuardThings, 1.0, TEXT("perception"), TEXT("guard_things"), OutError) ||
		!CheckRange(Perception.GuardReadyFarCm, 200.0, TEXT("perception"), TEXT("guard_ready_far_cm"), OutError) ||
		!CheckRange(Perception.GuardReadyNearCm, 200.0, TEXT("perception"), TEXT("guard_ready_near_cm"), OutError) ||
		!CheckRange(Perception.GuardFaceFarCm, 200.0, TEXT("perception"), TEXT("guard_face_far_cm"), OutError) ||
		!CheckRange(Perception.GuardFaceNearCm, 200.0, TEXT("perception"), TEXT("guard_face_near_cm"), OutError) ||
		!CheckRange(Perception.GuardReadyForeCm, 80.0, TEXT("perception"), TEXT("guard_ready_fore_cm"), OutError) ||
		!CheckRange(Perception.GuardReadyUpCm, 60.0, TEXT("perception"), TEXT("guard_ready_up_cm"), OutError) ||
		!CheckRange(Perception.GuardReadySpreadCm, 40.0, TEXT("perception"), TEXT("guard_ready_spread_cm"), OutError) ||
		!CheckRange(Perception.GuardFaceForeCm, 60.0, TEXT("perception"), TEXT("guard_face_fore_cm"), OutError) ||
		!CheckRange(Perception.GuardFaceDownCm, 40.0, TEXT("perception"), TEXT("guard_face_down_cm"), OutError) ||
		!CheckRange(Perception.GuardFaceSpreadCm, 40.0, TEXT("perception"), TEXT("guard_face_spread_cm"), OutError) ||
		!CheckRange(Perception.GuardRiseS, 2.0, TEXT("perception"), TEXT("guard_rise_s"), OutError) ||
		!CheckRange(Perception.GuardFallS, 5.0, TEXT("perception"), TEXT("guard_fall_s"), OutError) ||
		!CheckRange(Perception.GuardFistGrip, 1.0, TEXT("perception"), TEXT("guard_fist_grip"), OutError) ||
		!CheckRange(Perception.GuardGradedPalmShare, 1.0, TEXT("perception"), TEXT("guard_graded_palm_share"), OutError) ||
		!CheckRange(Perception.GuardGradedFistShare, 1.0, TEXT("perception"), TEXT("guard_graded_fist_share"), OutError) ||
		!CheckRange(Perception.GuardGradedStart, 0.5, TEXT("perception"), TEXT("guard_graded_start"), OutError) ||
		!CheckRange(Perception.GuardRestArmShare, 1.0, TEXT("perception"), TEXT("guard_rest_arm_share"), OutError) ||
		!CheckRange(Perception.GuardRestForeCm, 40.0, TEXT("perception"), TEXT("guard_rest_fore_cm"), OutError) ||
		!CheckRange(Perception.GuardRestOutCm, 40.0, TEXT("perception"), TEXT("guard_rest_out_cm"), OutError) ||
		!CheckRange(Perception.GuardRestKept, 1.0, TEXT("perception"), TEXT("guard_rest_kept"), OutError) ||
		!CheckRange(Perception.GuardElbowOut, 3.0, TEXT("perception"), TEXT("guard_elbow_out"), OutError) ||
		!CheckRange(Perception.GuardElbowBack, 3.0, TEXT("perception"), TEXT("guard_elbow_back"), OutError) ||
		!CheckRange(Perception.GuardElbowDown, 3.0, TEXT("perception"), TEXT("guard_elbow_down"), OutError))
	{
		return false;
	}
	if (Perception.Guard > 0.5 && Perception.GuardBlendS <= 0.0)
	{
		OutError = TEXT("perception.guard_blend_s must be above 0 while perception.guard is on");
		return false;
	}
	if (Perception.Anticipate > 0.5 && Perception.AnticipatePoseS <= 0.0)
	{
		// At 0 the whole of the flinch's pose would arrive in one frame.
		OutError = TEXT("perception.anticipate_pose_s must be above 0 while perception.anticipate is on");
		return false;
	}
	// R10: fear and staying down.
	if (!CheckRange(Behaviour.Fear, 1.0, TEXT("behaviour"), TEXT("fear"), OutError) || !CheckRange(Behaviour.FearPerNs, 1.0, TEXT("behaviour"), TEXT("fear_per_ns"), OutError) ||
		!CheckRange(Behaviour.FearPerThreat, 1.0, TEXT("behaviour"), TEXT("fear_per_threat"), OutError) || !CheckRange(Behaviour.FearFadeS, 600.0, TEXT("behaviour"), TEXT("fear_fade_s"), OutError) ||
		!CheckRange(Behaviour.StayDown, 1.0, TEXT("behaviour"), TEXT("stay_down"), OutError) || !CheckRange(Behaviour.FearStayDown, 1.0, TEXT("behaviour"), TEXT("fear_stay_down"), OutError) ||
		!CheckRange(Behaviour.NearCm, 1000.0, TEXT("behaviour"), TEXT("near_cm"), OutError) || !CheckRange(Behaviour.NearMarginCm, 500.0, TEXT("behaviour"), TEXT("near_margin_cm"), OutError) ||
		!CheckRange(Behaviour.LowerRate, 2.0, TEXT("behaviour"), TEXT("lower_rate"), OutError) || !CheckRange(Behaviour.ProtectBlendS, 5.0, TEXT("behaviour"), TEXT("protect_blend_s"), OutError) ||
		!CheckRange(Behaviour.LowerTurnS, 2.0, TEXT("behaviour"), TEXT("lower_turn_s"), OutError) ||
		!CheckRange(Behaviour.LowerMaxMps, 5.0, TEXT("behaviour"), TEXT("lower_max_mps"), OutError) ||
		!CheckRange(Behaviour.LowerReleaseS, 5.0, TEXT("behaviour"), TEXT("lower_release_s"), OutError) ||
		!CheckRange(Behaviour.Commands, 1.0, TEXT("behaviour"), TEXT("commands"), OutError) ||
		!CheckRange(Behaviour.CommandTries, 100.0, TEXT("behaviour"), TEXT("command_tries"), OutError) ||
		!CheckRange(Behaviour.CommandReactS, 5.0, TEXT("behaviour"), TEXT("command_react_s"), OutError) ||
		!CheckRange(Behaviour.CommandCoverReact, 1.0, TEXT("behaviour"), TEXT("command_cover_react"), OutError) ||
		!CheckRange(Behaviour.Protect, 1.0, TEXT("behaviour"), TEXT("protect"), OutError) ||
		!CheckRange(Behaviour.ProtectFromHeadNs, 500.0, TEXT("behaviour"), TEXT("protect_from_head_ns"), OutError) ||
		!CheckRange(Behaviour.ProtectFromNs, 1000.0, TEXT("behaviour"), TEXT("protect_from_ns"), OutError) ||
		!CheckRange(Behaviour.ProtectHoldS, 30.0, TEXT("behaviour"), TEXT("protect_hold_s"), OutError) ||
		!CheckRange(Behaviour.ProtectHeldLeg, 1.0, TEXT("behaviour"), TEXT("protect_held_leg"), OutError) ||
		!CheckRange(Behaviour.ProtectLegWaitS, 1.0, TEXT("behaviour"), TEXT("protect_leg_wait_s"), OutError) ||
		!CheckRange(Behaviour.ProtectSpineNmPerRad, 3000.0, TEXT("behaviour"), TEXT("protect_spine_nm_per_rad"), OutError) ||
		!CheckRange(Behaviour.ProtectNeckNmPerRad, 3000.0, TEXT("behaviour"), TEXT("protect_neck_nm_per_rad"), OutError) ||
		!CheckRange(Behaviour.ProtectArmsNmPerRad, 3000.0, TEXT("behaviour"), TEXT("protect_arms_nm_per_rad"), OutError) ||
		!CheckRange(Behaviour.ProtectLegsNmPerRad, 3000.0, TEXT("behaviour"), TEXT("protect_legs_nm_per_rad"), OutError) ||
		!CheckRange(Behaviour.ProtectDampingS, 2.0, TEXT("behaviour"), TEXT("protect_damping_s"), OutError) ||
		!CheckRange(Behaviour.GiveHand, 1.0, TEXT("behaviour"), TEXT("give_hand"), OutError) ||
		!CheckRange(Behaviour.OfferS, 60.0, TEXT("behaviour"), TEXT("offer_s"), OutError) ||
		!CheckRange(Behaviour.OfferReachCm, 300.0, TEXT("behaviour"), TEXT("offer_reach_cm"), OutError) ||
		!CheckRange(Behaviour.OfferOpenGrip, 1.0, TEXT("behaviour"), TEXT("offer_open_grip"), OutError) ||
		!CheckRange(Behaviour.OfferBlendS, 5.0, TEXT("behaviour"), TEXT("offer_blend_s"), OutError) ||
		!CheckRange(Behaviour.OfferArmsNmPerRad, 3000.0, TEXT("behaviour"), TEXT("offer_arms_nm_per_rad"), OutError) ||
		!CheckRange(Behaviour.OfferDampingS, 2.0, TEXT("behaviour"), TEXT("offer_damping_s"), OutError) ||
		!CheckRange(Behaviour.OfferAlongDeg, 90.0, TEXT("behaviour"), TEXT("offer_along_deg"), OutError) ||
		!CheckRange(Behaviour.OfferTurnBackCm, 200.0, TEXT("behaviour"), TEXT("offer_turn_back_cm"), OutError) ||
		!CheckRange(Behaviour.Struggle, 1.0, TEXT("behaviour"), TEXT("struggle"), OutError) ||
		!CheckRange(Behaviour.Breath, 3.0, TEXT("behaviour"), TEXT("breath"), OutError) ||
		!CheckRange(Behaviour.BreathRestPerMin, 60.0, TEXT("behaviour"), TEXT("breath_rest_per_min"), OutError) ||
		!CheckRange(Behaviour.BreathEffortPerMin, 90.0, TEXT("behaviour"), TEXT("breath_effort_per_min"), OutError) ||
		!CheckRange(Behaviour.BreathSettleS, 600.0, TEXT("behaviour"), TEXT("breath_settle_s"), OutError) ||
		!CheckRange(Behaviour.BreathEffortDepth, 5.0, TEXT("behaviour"), TEXT("breath_effort_depth"), OutError) ||
		!CheckRange(Behaviour.BreathInS, 10.0, TEXT("behaviour"), TEXT("breath_in_s"), OutError) ||
		!CheckRange(Behaviour.BreathAfterS, 60.0, TEXT("behaviour"), TEXT("breath_after_s"), OutError) ||
		!CheckRange(Behaviour.BreathFront, 1.0, TEXT("behaviour"), TEXT("breath_front"), OutError) ||
		!CheckRange(Behaviour.BreathFrontFromDeg, 90.0, TEXT("behaviour"), TEXT("breath_front_from_deg"), OutError) ||
		!CheckRange(Behaviour.BreathFrontFullDeg, 90.0, TEXT("behaviour"), TEXT("breath_front_full_deg"), OutError) ||
		!CheckRange(Behaviour.BreathFrontTurnS, 10.0, TEXT("behaviour"), TEXT("breath_front_turn_s"), OutError) ||
		!CheckRange(Behaviour.BreathSit, 1.0, TEXT("behaviour"), TEXT("breath_sit"), OutError) ||
		!CheckRange(Behaviour.BreathSitFromDeg, 90.0, TEXT("behaviour"), TEXT("breath_sit_from_deg"), OutError) ||
		!CheckRange(Behaviour.BreathSitFullDeg, 90.0, TEXT("behaviour"), TEXT("breath_sit_full_deg"), OutError) ||
		!CheckRange(Behaviour.FaceHold, 1.0, TEXT("behaviour"), TEXT("face_hold"), OutError) ||
		!CheckRange(Behaviour.FaceHoldFromNs, 1000.0, TEXT("behaviour"), TEXT("face_hold_from_ns"), OutError) ||
		!CheckRange(Behaviour.FaceHoldDelayS, 2.0, TEXT("behaviour"), TEXT("face_hold_delay_s"), OutError) ||
		!CheckRange(Behaviour.FaceHoldS, 10.0, TEXT("behaviour"), TEXT("face_hold_s"), OutError) ||
		!CheckRange(Behaviour.FaceHoldReachCm, 50.0, TEXT("behaviour"), TEXT("face_hold_reach_cm"), OutError) ||
		!CheckRange(Behaviour.FaceHoldBlendS, 2.0, TEXT("behaviour"), TEXT("face_hold_blend_s"), OutError) ||
		!CheckRange(Behaviour.FaceHoldStoop, 4.0, TEXT("behaviour"), TEXT("face_hold_stoop"), OutError) ||
		!CheckRange(Behaviour.FaceHoldStoopInS, 5.0, TEXT("behaviour"), TEXT("face_hold_stoop_in_s"), OutError) ||
		!CheckRange(Behaviour.FaceHoldStoopOutS, 5.0, TEXT("behaviour"), TEXT("face_hold_stoop_out_s"), OutError) ||
		!CheckRange(Behaviour.FaceHoldStoopNeck, 1.0, TEXT("behaviour"), TEXT("face_hold_stoop_neck"), OutError) ||
		!CheckRange(Behaviour.LookAtBlow, 1.0, TEXT("behaviour"), TEXT("look_at_blow"), OutError) ||
		!CheckRange(Behaviour.LookFromNs, 1000.0, TEXT("behaviour"), TEXT("look_from_ns"), OutError) ||
		!CheckRange(Behaviour.LookThingNs, 1000.0, TEXT("behaviour"), TEXT("look_thing_ns"), OutError) ||
		!CheckRange(Behaviour.LookThingFromMps, 100.0, TEXT("behaviour"), TEXT("look_thing_from_mps"), OutError) ||
		!CheckRange(Behaviour.LookDownStruck, 1.0, TEXT("behaviour"), TEXT("look_down_struck"), OutError) ||
		!CheckRange(Behaviour.LookLyingStruck, 1.0, TEXT("behaviour"), TEXT("look_lying_struck"), OutError) ||
		!CheckRange(Behaviour.LookDelayS, 2.0, TEXT("behaviour"), TEXT("look_delay_s"), OutError) ||
		!CheckRange(Behaviour.LookHoldS, 20.0, TEXT("behaviour"), TEXT("look_hold_s"), OutError) ||
		!CheckRange(Behaviour.LookReachCm, 500.0, TEXT("behaviour"), TEXT("look_reach_cm"), OutError) ||
		!CheckRange(Behaviour.LookViewerCm, 1000.0, TEXT("behaviour"), TEXT("look_viewer_cm"), OutError) ||
		!CheckRange(Behaviour.LookViewerTogetherCm, 200.0, TEXT("behaviour"), TEXT("look_viewer_together_cm"), OutError) ||
		!CheckRange(Behaviour.WatchLying, 1.0, TEXT("behaviour"), TEXT("watch_lying"), OutError) ||
		!CheckRange(Behaviour.WatchLyingCm, 1000.0, TEXT("behaviour"), TEXT("watch_lying_cm"), OutError) ||
		!CheckRange(Behaviour.WatchLyingAfterS, 30.0, TEXT("behaviour"), TEXT("watch_lying_after_s"), OutError) ||
		!CheckRange(Behaviour.BellyHold, 1.0, TEXT("behaviour"), TEXT("belly_hold"), OutError) ||
		!CheckRange(Behaviour.BellyHoldOutCm, 50.0, TEXT("behaviour"), TEXT("belly_hold_out_cm"), OutError) ||
		!CheckRange(Behaviour.BellyHoldSpreadCm, 50.0, TEXT("behaviour"), TEXT("belly_hold_spread_cm"), OutError) ||
		!CheckRange(Behaviour.BellyHoldBlendS, 2.0, TEXT("behaviour"), TEXT("belly_hold_blend_s"), OutError) ||
		!CheckRange(Behaviour.PalmHold, 1.0, TEXT("behaviour"), TEXT("palm_hold"), OutError) ||
		!CheckRange(Behaviour.PalmHoldBehind, 1.0, TEXT("behaviour"), TEXT("palm_hold_behind"), OutError) ||
		!CheckRange(Behaviour.PalmHoldS, 10.0, TEXT("behaviour"), TEXT("palm_hold_s"), OutError) ||
		!CheckRange(Behaviour.PalmBlendS, 2.0, TEXT("behaviour"), TEXT("palm_blend_s"), OutError) ||
		!CheckRange(Behaviour.PalmReleaseS, 3.0, TEXT("behaviour"), TEXT("palm_release_s"), OutError) ||
		!CheckRange(Behaviour.PalmPressCm, 5.0, TEXT("behaviour"), TEXT("palm_press_cm"), OutError) ||
		!CheckRange(Behaviour.PalmAlongCm, 15.0, TEXT("behaviour"), TEXT("palm_along_cm"), OutError) ||
		!CheckRange(Behaviour.PalmServoPerS, 50.0, TEXT("behaviour"), TEXT("palm_servo_per_s"), OutError) ||
		!CheckRange(Behaviour.PalmServoMaxCm, 30.0, TEXT("behaviour"), TEXT("palm_servo_max_cm"), OutError) ||
		!CheckRange(Behaviour.PalmSideShare, 1.0, TEXT("behaviour"), TEXT("palm_side_share"), OutError) ||
		!CheckRange(Behaviour.PalmElbowOut, 5.0, TEXT("behaviour"), TEXT("palm_elbow_out"), OutError) ||
		!CheckRange(Behaviour.PalmElbowBack, 5.0, TEXT("behaviour"), TEXT("palm_elbow_back"), OutError) ||
		!CheckRange(Behaviour.PalmElbowFore, 5.0, TEXT("behaviour"), TEXT("palm_elbow_fore"), OutError) ||
		!CheckRange(Behaviour.PalmElbowLowOut, 5.0, TEXT("behaviour"), TEXT("palm_elbow_low_out"), OutError) ||
		!CheckRange(Behaviour.PalmElbowLowDown, 5.0, TEXT("behaviour"), TEXT("palm_elbow_low_down"), OutError) ||
		!CheckRange(Behaviour.PalmStackCm, 20.0, TEXT("behaviour"), TEXT("palm_stack_cm"), OutError) ||
		!CheckRange(Behaviour.BellyHoldUpCm, 30.0, TEXT("behaviour"), TEXT("belly_hold_up_cm"), OutError) ||
		!CheckRange(Behaviour.PalmStackSideCm, 20.0, TEXT("behaviour"), TEXT("palm_stack_side_cm"), OutError) ||
		!CheckRange(Behaviour.PalmReachMinShare, 0.9, TEXT("behaviour"), TEXT("palm_reach_min_share"), OutError) ||
		!CheckRange(Behaviour.PalmInChest, 1.0, TEXT("behaviour"), TEXT("palm_in_chest"), OutError) ||
		!CheckRange(Behaviour.PalmArmStrength, 20.0, TEXT("behaviour"), TEXT("palm_arm_strength"), OutError) ||
		!CheckRange(Behaviour.PalmServoAfterS, 5.0, TEXT("behaviour"), TEXT("palm_servo_after_s"), OutError) ||
		!CheckRange(Behaviour.PalmPressMaxN, 500.0, TEXT("behaviour"), TEXT("palm_press_max_n"), OutError) ||
		!CheckRange(Behaviour.PalmEaseCmPerS, 100.0, TEXT("behaviour"), TEXT("palm_ease_cm_per_s"), OutError) ||
		!CheckRange(Behaviour.PalmSeekCmPerS, 100.0, TEXT("behaviour"), TEXT("palm_seek_cm_per_s"), OutError) ||
		!CheckRange(Behaviour.PalmPressMinN, 500.0, TEXT("behaviour"), TEXT("palm_press_min_n"), OutError) ||
		!CheckRange(Behaviour.PalmSeekStillCmPerS, 1000.0, TEXT("behaviour"), TEXT("palm_seek_still_cm_per_s"), OutError) ||
		!CheckRange(Behaviour.PalmArmDampingS, 5.0, TEXT("behaviour"), TEXT("palm_arm_damping_s"), OutError) ||
		!CheckRange(Behaviour.PalmArmStrengthLying, 20.0, TEXT("behaviour"), TEXT("palm_arm_strength_lying"), OutError) ||
		!CheckRange(Behaviour.PalmApproachCm, 40.0, TEXT("behaviour"), TEXT("palm_approach_cm"), OutError) ||
		!CheckRange(Behaviour.PalmApproachNearCm, 40.0, TEXT("behaviour"), TEXT("palm_approach_near_cm"), OutError) ||
		!CheckRange(Behaviour.PalmApproachMaxS, 5.0, TEXT("behaviour"), TEXT("palm_approach_max_s"), OutError) ||
		!CheckRange(Behaviour.PalmApproachInS, 2.0, TEXT("behaviour"), TEXT("palm_approach_in_s"), OutError) ||
		!CheckRange(Behaviour.CoverHeadPalms, 1.0, TEXT("behaviour"), TEXT("cover_head_palms"), OutError) ||
		!CheckRange(Behaviour.FallHurtSide, 1.0, TEXT("behaviour"), TEXT("fall_hurt_side"), OutError) ||
		!CheckRange(Behaviour.CoverHeadSpreadCm, 20.0, TEXT("behaviour"), TEXT("cover_head_spread_cm"), OutError) ||
		!CheckRange(Behaviour.CoverHeadFloorShare, 1.0, TEXT("behaviour"), TEXT("cover_head_floor_share"), OutError) ||
		!CheckRange(Behaviour.CoverLegAcross, 1.0, TEXT("behaviour"), TEXT("cover_leg_across"), OutError) ||
		!CheckRange(Behaviour.PalmTurnOutS, 2.0, TEXT("behaviour"), TEXT("palm_turn_out_s"), OutError) ||
		!CheckRange(Behaviour.PalmLowerLying, 1.0, TEXT("behaviour"), TEXT("palm_lower_lying"), OutError) ||
		!CheckRange(Behaviour.CoverProneLegs, 1.0, TEXT("behaviour"), TEXT("cover_prone_legs"), OutError) ||
		!CheckRange(Behaviour.PalmLowerS, 3.0, TEXT("behaviour"), TEXT("palm_lower_s"), OutError) ||
		!CheckRange(Behaviour.PalmLowerOutCm, 40.0, TEXT("behaviour"), TEXT("palm_lower_out_cm"), OutError) ||
		!CheckRange(Behaviour.PalmLowerSideCm, 40.0, TEXT("behaviour"), TEXT("palm_lower_side_cm"), OutError) ||
		!CheckRange(Behaviour.PalmAimFadeFromDeg, 180.0, TEXT("behaviour"), TEXT("palm_aim_fade_from_deg"), OutError) ||
		!CheckRange(Behaviour.PalmAimFadeToDeg, 180.0, TEXT("behaviour"), TEXT("palm_aim_fade_to_deg"), OutError) ||
		!CheckRange(Behaviour.PalmUnderArmCm, 100.0, TEXT("behaviour"), TEXT("palm_under_arm_cm"), OutError) ||
		!CheckRange(Behaviour.PalmHeadHighCm, 30.0, TEXT("behaviour"), TEXT("palm_head_high_cm"), OutError) ||
		!CheckRange(Behaviour.CoverPalms, 1.0, TEXT("behaviour"), TEXT("cover_palms"), OutError) ||
		!CheckRange(Behaviour.FallHurt, 1.0, TEXT("behaviour"), TEXT("fall_hurt"), OutError) ||
		!CheckRange(Behaviour.FallHurtFromMps, 20.0, TEXT("behaviour"), TEXT("fall_hurt_from_mps"), OutError) ||
		!CheckRange(Behaviour.KnockdownFaceGiveUpS, 30.0, TEXT("behaviour"), TEXT("knockdown_face_give_up_s"), OutError) ||
		!CheckRange(Behaviour.KnockdownFaceGiveUpCm, 100.0, TEXT("behaviour"), TEXT("knockdown_face_give_up_cm"), OutError) ||
		!CheckRange(Behaviour.KnockdownFaceReachS, 30.0, TEXT("behaviour"), TEXT("knockdown_face_reach_s"), OutError) ||
		!CheckRange(Behaviour.PalmCarryN, 2000.0, TEXT("behaviour"), TEXT("palm_carry_n"), OutError) ||
		!CheckRange(Behaviour.PalmCarryHoldS, 5.0, TEXT("behaviour"), TEXT("palm_carry_hold_s"), OutError) ||
		!CheckRange(Behaviour.KnockdownFace, 1.0, TEXT("behaviour"), TEXT("knockdown_face"), OutError) ||
		!CheckRange(Behaviour.KnockdownFaceAfterS, 10.0, TEXT("behaviour"), TEXT("knockdown_face_after_s"), OutError) ||
		!CheckRange(Behaviour.KnockdownFaceS, 30.0, TEXT("behaviour"), TEXT("knockdown_face_s"), OutError) ||
		!CheckRange(Behaviour.KnockdownFaceWaitS, 30.0, TEXT("behaviour"), TEXT("knockdown_face_wait_s"), OutError) ||
		!CheckRange(Behaviour.KnockdownFaceSpreadCm, 20.0, TEXT("behaviour"), TEXT("knockdown_face_spread_cm"), OutError) ||
		!CheckRange(Behaviour.BellyCurl, 1.0, TEXT("behaviour"), TEXT("belly_curl"), OutError) ||
		!CheckRange(Behaviour.BellyCurlFromNs, 10000.0, TEXT("behaviour"), TEXT("belly_curl_from_ns"), OutError) ||
		!CheckRange(Behaviour.BellyCurlWaitS, 30.0, TEXT("behaviour"), TEXT("belly_curl_wait_s"), OutError) ||
		!CheckRange(Behaviour.StruggleChance, 1.0, TEXT("behaviour"), TEXT("struggle_chance"), OutError) ||
		!CheckRange(Behaviour.StruggleEveryS, 30.0, TEXT("behaviour"), TEXT("struggle_every_s"), OutError) ||
		!CheckRange(Behaviour.StruggleAttemptS, 10.0, TEXT("behaviour"), TEXT("struggle_attempt_s"), OutError) ||
		!CheckRange(Behaviour.StruggleVigourMin, 1.0, TEXT("behaviour"), TEXT("struggle_vigour_min"), OutError) ||
		!CheckRange(Behaviour.StrugglePullInCm, 100.0, TEXT("behaviour"), TEXT("struggle_pull_in_cm"), OutError) ||
		!CheckRange(Behaviour.StruggleLegInCm, 150.0, TEXT("behaviour"), TEXT("struggle_leg_in_cm"), OutError) ||
		!CheckRange(Behaviour.StruggleArmsNmPerRad, 5000.0, TEXT("behaviour"), TEXT("struggle_arms_nm_per_rad"), OutError) ||
		!CheckRange(Behaviour.StruggleLegsNmPerRad, 5000.0, TEXT("behaviour"), TEXT("struggle_legs_nm_per_rad"), OutError) ||
		!CheckRange(Behaviour.StruggleBlendS, 2.0, TEXT("behaviour"), TEXT("struggle_blend_s"), OutError) ||
		!CheckRange(Behaviour.StruggleTargetMps, 20.0, TEXT("behaviour"), TEXT("struggle_target_mps"), OutError) ||
		!CheckRange(Behaviour.StruggleTargetArc, 1.0, TEXT("behaviour"), TEXT("struggle_target_arc"), OutError) ||
		!CheckRange(Behaviour.StruggleFromN, 5000.0, TEXT("behaviour"), TEXT("struggle_from_n"), OutError) ||
		!CheckRange(Behaviour.StruggleMaxTorqueNm, 5000.0, TEXT("behaviour"), TEXT("struggle_max_torque_nm"), OutError))
	{
		return false;
	}
	if (!CheckRange(Life.Stir, 1.0, TEXT("life"), TEXT("stir"), OutError) || !CheckRange(Life.StirPerNs, 1.0, TEXT("life"), TEXT("stir_per_ns"), OutError) ||
		!CheckRange(Life.StirStagger, 1.0, TEXT("life"), TEXT("stir_stagger"), OutError) || !CheckRange(Life.StirFall, 1.0, TEXT("life"), TEXT("stir_fall"), OutError) ||
		!CheckRange(Life.StirGetUp, 1.0, TEXT("life"), TEXT("stir_getup"), OutError) || !CheckRange(Life.StirFadeS, 600.0, TEXT("life"), TEXT("stir_fade_s"), OutError) ||
		!CheckRange(Life.StirBreath, 3.0, TEXT("life"), TEXT("stir_breath"), OutError) || !CheckRange(Life.StirStoop, 3.0, TEXT("life"), TEXT("stir_stoop"), OutError) ||
		!CheckRange(Life.StirInS, 10.0, TEXT("life"), TEXT("stir_in_s"), OutError) || !CheckRange(Life.StirGlanceFrom, 1.0, TEXT("life"), TEXT("stir_glance_from"), OutError) ||
		!CheckRange(Life.StirGlanceEveryS, 60.0, TEXT("life"), TEXT("stir_glance_every_s"), OutError) || !CheckRange(Life.StirGlanceS, 10.0, TEXT("life"), TEXT("stir_glance_s"), OutError))
	{
		return false;
	}
	if (!CheckRange(Life.HeadLevel, 1.0, TEXT("life"), TEXT("head_level"), OutError) || !CheckRange(Life.HeadLevelMaxDeg, 90.0, TEXT("life"), TEXT("head_level_max_deg"), OutError) ||
		!CheckRange(Life.HeadLevelFollowS, 5.0, TEXT("life"), TEXT("head_level_follow_s"), OutError) || !CheckRange(Life.HeadLevelInS, 10.0, TEXT("life"), TEXT("head_level_in_s"), OutError))
	{
		return false;
	}
	if (!CheckRange(Life.IdleLook, 1.0, TEXT("life"), TEXT("idle_look"), OutError) || !CheckRange(Life.IdleAfterS, 600.0, TEXT("life"), TEXT("idle_after_s"), OutError) ||
		!CheckRange(Life.IdleLookEveryS, 600.0, TEXT("life"), TEXT("idle_look_every_s"), OutError) || !CheckRange(Life.IdleLookEveryMoreS, 600.0, TEXT("life"), TEXT("idle_look_every_more_s"), OutError) ||
		!CheckRange(Life.IdleLookYawDeg, 90.0, TEXT("life"), TEXT("idle_look_yaw_deg"), OutError) || !CheckRange(Life.IdleLookPitchDeg, 45.0, TEXT("life"), TEXT("idle_look_pitch_deg"), OutError) ||
		!CheckRange(Life.IdleLookS, 60.0, TEXT("life"), TEXT("idle_look_s"), OutError) || !CheckRange(Life.IdleShift, 1.0, TEXT("life"), TEXT("idle_shift"), OutError) ||
		!CheckRange(Life.IdleShiftCm, 10.0, TEXT("life"), TEXT("idle_shift_cm"), OutError) || !CheckRange(Life.IdleShiftEveryS, 600.0, TEXT("life"), TEXT("idle_shift_every_s"), OutError) ||
		!CheckRange(Life.IdleShiftEveryMoreS, 600.0, TEXT("life"), TEXT("idle_shift_every_more_s"), OutError) || !CheckRange(Life.IdleShiftInS, 30.0, TEXT("life"), TEXT("idle_shift_in_s"), OutError))
	{
		return false;
	}
	if ((Life.IdleLook > 0.5 && (Life.IdleLookEveryS < 0.5 || Life.IdleLookS < 0.1)) || (Life.IdleShift > 0.5 && (Life.IdleShiftEveryS < 0.5 || Life.IdleShiftInS < 0.1)))
	{
		OutError = TEXT("life.idle_look and life.idle_shift need a pause of at least 0.5 s (idle_look_every_s, idle_shift_every_s), a look of 0.1 s and a shift eased over 0.1 s");
		return false;
	}
	if (!CheckRange(Life.HoldLook, 1.0, TEXT("life"), TEXT("hold_look"), OutError) || !CheckRange(Life.HoldLookDelayS, 10.0, TEXT("life"), TEXT("hold_look_delay_s"), OutError) ||
		!CheckRange(Life.HoldLookS, 60.0, TEXT("life"), TEXT("hold_look_s"), OutError) || !CheckRange(Life.HoldLookAwayS, 60.0, TEXT("life"), TEXT("hold_look_away_s"), OutError) ||
		!CheckRange(Life.CommandLook, 1.0, TEXT("life"), TEXT("command_look"), OutError) || !CheckRange(Life.CommandLookS, 60.0, TEXT("life"), TEXT("command_look_s"), OutError))
	{
		return false;
	}
	if ((Life.HoldLook > 0.5 || Life.PressLook > 0.5) && Life.HoldLookS + Life.HoldLookAwayS < 0.2)
	{
		OutError = TEXT("life.hold_look and life.press_look need hold_look_s and hold_look_away_s of 0.2 s together or more (the look's turns)");
		return false;
	}
	// A factor is 1 plus or minus its spread: under 1 it stays positive.
	if (!CheckRange(Life.Vary, 1.0, TEXT("life"), TEXT("vary"), OutError) || !CheckRange(Life.VaryFlinch, 0.9, TEXT("life"), TEXT("vary_flinch"), OutError) ||
		!CheckRange(Life.VaryArms, 0.9, TEXT("life"), TEXT("vary_arms"), OutError) || !CheckRange(Life.VaryTimes, 0.9, TEXT("life"), TEXT("vary_times"), OutError) ||
		!CheckRange(Life.VaryInS, 10.0, TEXT("life"), TEXT("vary_in_s"), OutError))
	{
		return false;
	}
	if (!CheckRange(Life.CoverTire, 1.0, TEXT("life"), TEXT("cover_tire"), OutError) || !CheckRange(Life.CoverTireAfterS, 600.0, TEXT("life"), TEXT("cover_tire_after_s"), OutError) ||
		!CheckRange(Life.CoverTireInS, 60.0, TEXT("life"), TEXT("cover_tire_in_s"), OutError) || !CheckRange(Life.CoverTireShare, 1.0, TEXT("life"), TEXT("cover_tire_share"), OutError) ||
		!CheckRange(Life.CoverPeek, 1.0, TEXT("life"), TEXT("cover_peek"), OutError) || !CheckRange(Life.CoverPeekAfterS, 60.0, TEXT("life"), TEXT("cover_peek_after_s"), OutError) ||
		!CheckRange(Life.CoverPeekEveryMinS, 60.0, TEXT("life"), TEXT("cover_peek_every_min_s"), OutError) ||
		!CheckRange(Life.CoverPeekYawDeg, 120.0, TEXT("life"), TEXT("cover_peek_yaw_deg"), OutError) ||
		!CheckRange(Life.CoverPeekPitchDeg, 90.0, TEXT("life"), TEXT("cover_peek_pitch_deg"), OutError) ||
		!CheckRange(Life.CoverPeekEveryMaxS, 60.0, TEXT("life"), TEXT("cover_peek_every_max_s"), OutError) ||
		!CheckRange(Life.CoverPeekS, 10.0, TEXT("life"), TEXT("cover_peek_s"), OutError) || !CheckRange(Life.CoverPeekInS, 5.0, TEXT("life"), TEXT("cover_peek_in_s"), OutError))
	{
		return false;
	}
	if (!CheckRange(Life.LieRest, 1.0, TEXT("life"), TEXT("lie_rest"), OutError) || !CheckRange(Life.LieRestAfterS, 600.0, TEXT("life"), TEXT("lie_rest_after_s"), OutError) ||
		!CheckRange(Life.LieRestBlendS, 60.0, TEXT("life"), TEXT("lie_rest_blend_s"), OutError) || !CheckRange(Life.LieRestHoldS, 600.0, TEXT("life"), TEXT("lie_rest_hold_s"), OutError) ||
		!CheckRange(Life.LieRestLegsNmPerRad, 5000.0, TEXT("life"), TEXT("lie_rest_legs_nm_per_rad"), OutError) ||
		!CheckRange(Life.LieRestArmsNmPerRad, 5000.0, TEXT("life"), TEXT("lie_rest_arms_nm_per_rad"), OutError) ||
		!CheckRange(Life.LieRestDampingS, 10.0, TEXT("life"), TEXT("lie_rest_damping_s"), OutError) ||
		!CheckRange(Life.SupineArms, 1.0, TEXT("life"), TEXT("supine_arms"), OutError) ||
		!CheckRange(Life.SupineArmsNmPerRad, 5000.0, TEXT("life"), TEXT("supine_arms_nm_per_rad"), OutError) ||
		!CheckRange(Life.SupineArmsDampingS, 10.0, TEXT("life"), TEXT("supine_arms_damping_s"), OutError) ||
		!CheckRange(Life.SupineArmsHoldS, 600.0, TEXT("life"), TEXT("supine_arms_hold_s"), OutError) ||
		!CheckRange(Life.SupineArmsYield, 1.0, TEXT("life"), TEXT("supine_arms_yield"), OutError))
	{
		return false;
	}
	if (Life.LieRest > 0.5 && Life.LieRestBlendS < 0.05)
	{
		OutError = TEXT("life.lie_rest needs lie_rest_blend_s of 0.05 s or more (the pose and its muscles come in over it)");
		return false;
	}
	if (!CheckRange(Life.NeckReflex, 1.0, TEXT("life"), TEXT("neck_reflex"), OutError) || !CheckRange(Life.NeckReflexFromDeg, 180.0, TEXT("life"), TEXT("neck_reflex_from_deg"), OutError) ||
		!CheckRange(Life.NeckReflexFullDeg, 180.0, TEXT("life"), TEXT("neck_reflex_full_deg"), OutError) ||
		!CheckRange(Life.NeckReflexStiffness, 50.0, TEXT("life"), TEXT("neck_reflex_stiffness"), OutError) ||
		!CheckRange(Life.NeckReflexDamping, 50.0, TEXT("life"), TEXT("neck_reflex_damping"), OutError) ||
		!CheckRange(Life.NeckReflexAfterHeadHitS, 60.0, TEXT("life"), TEXT("neck_reflex_after_head_hit_s"), OutError))
	{
		return false;
	}
	if (Life.NeckReflex > 0.5 && (Life.NeckReflexFullDeg <= Life.NeckReflexFromDeg || Life.NeckReflexStiffness < 1.0 || Life.NeckReflexDamping < 1.0))
	{
		OutError = TEXT("life.neck_reflex needs neck_reflex_full_deg over neck_reflex_from_deg, and neck_reflex_stiffness and neck_reflex_damping of 1 or more");
		return false;
	}
	if (!CheckRange(Life.RegroupSoon, 1.0, TEXT("life"), TEXT("regroup_soon"), OutError) || !CheckRange(Life.RegroupSoonWaitS, 10.0, TEXT("life"), TEXT("regroup_soon_wait_s"), OutError) ||
		!CheckRange(Life.RegroupSoonWithinS, 60.0, TEXT("life"), TEXT("regroup_soon_within_s"), OutError) ||
		!CheckRange(Life.RegroupSoonMaxCm, 200.0, TEXT("life"), TEXT("regroup_soon_max_cm"), OutError) ||
		!CheckRange(Life.PullFootOutCm, 60.0, TEXT("life"), TEXT("pull_foot_out_cm"), OutError) ||
		!CheckRange(Life.PullFootOutAfterS, 2.0, TEXT("life"), TEXT("pull_foot_out_after_s"), OutError) ||
		!CheckRange(Life.RegroupShiftMinS, 2.0, TEXT("life"), TEXT("regroup_shift_min_s"), OutError) ||
		!CheckRange(Life.NeckReflexForwardMps, 20.0, TEXT("life"), TEXT("neck_reflex_forward_mps"), OutError) ||
		!CheckRange(Life.HurtPalmTiltDeg, 80.0, TEXT("life"), TEXT("hurt_palm_tilt_deg"), OutError) ||
		!CheckRange(Life.HurtLegReachShare, 1.0, TEXT("life"), TEXT("hurt_leg_reach_share"), OutError) ||
		!CheckRange(Life.HurtTrunkElbowOut, 5.0, TEXT("life"), TEXT("hurt_trunk_elbow_out"), OutError) || !CheckRange(Life.HurtTrunkElbowFore, 5.0, TEXT("life"), TEXT("hurt_trunk_elbow_fore"), OutError) ||
		!CheckRange(Life.HurtTrunkElbowDown, 5.0, TEXT("life"), TEXT("hurt_trunk_elbow_down"), OutError) ||
		!CheckRange(Life.HurtLegBend, 2.0, TEXT("life"), TEXT("hurt_leg_bend"), OutError) || !CheckRange(Life.HurtLegTurn, 1.0, TEXT("life"), TEXT("hurt_leg_turn"), OutError) ||
		!CheckRange(Life.HurtLegTiltDeg, 80.0, TEXT("life"), TEXT("hurt_leg_tilt_deg"), OutError) || !CheckRange(Life.HurtLegBendInS, 5.0, TEXT("life"), TEXT("hurt_leg_bend_in_s"), OutError) ||
		!CheckRange(Life.HurtLegBendOutS, 5.0, TEXT("life"), TEXT("hurt_leg_bend_out_s"), OutError) ||
		!CheckRange(Life.LeadFall, 1.0, TEXT("life"), TEXT("lead_fall"), OutError) ||
		!CheckRange(Life.FollowLiftedS, 2.0, TEXT("life"), TEXT("follow_lifted_s"), OutError) ||
		!CheckRange(Life.FollowLiftedTimeS, 2.0, TEXT("life"), TEXT("follow_lifted_time_s"), OutError) ||
		!CheckRange(Life.FollowLiftedLiftCm, 50.0, TEXT("life"), TEXT("follow_lifted_lift_cm"), OutError) ||
		!CheckRange(Life.FollowLiftedBelowN, 1000.0, TEXT("life"), TEXT("follow_lifted_below_n"), OutError) ||
		!CheckRange(Life.FollowLiftedWideCm, 200.0, TEXT("life"), TEXT("follow_lifted_wide_cm"), OutError) ||
		!CheckRange(Life.StraddleSideCm, 200.0, TEXT("life"), TEXT("straddle_side_cm"), OutError) ||
		!CheckRange(Life.StraddleForeCm, 200.0, TEXT("life"), TEXT("straddle_fore_cm"), OutError) ||
		!CheckRange(Life.StraddleBelowNs, 10000.0, TEXT("life"), TEXT("straddle_below_ns"), OutError))
	{
		return false;
	}
	if (Life.RegroupShiftMinS > 0.0 && Life.RegroupShiftMinS >= Balance.RegroupShiftMaxS)
	{
		// (A weight shift is given up at the largest: with the least at or over it no quiet regrouping step would ever be made.)
		OutError = TEXT("life.regroup_shift_min_s must be under balance.regroup_shift_max_s");
		return false;
	}
	if (!CheckRange(Life.ArmSwing, 1.0, TEXT("life"), TEXT("arm_swing"), OutError) || !CheckRange(Life.ArmSwingInS, 10.0, TEXT("life"), TEXT("arm_swing_in_s"), OutError))
	{
		return false;
	}
	if (!CheckRange(Life.RiseHit, 1.0, TEXT("life"), TEXT("rise_hit"), OutError) || !CheckRange(Life.RiseHitFromNs, 1000.0, TEXT("life"), TEXT("rise_hit_from_ns"), OutError) ||
		!CheckRange(Life.RiseHitPauseS, 10.0, TEXT("life"), TEXT("rise_hit_pause_s"), OutError) || !CheckRange(Life.RiseHitBackS, 10.0, TEXT("life"), TEXT("rise_hit_back_s"), OutError))
	{
		return false;
	}
	if (!CheckRange(Life.ProneLegs, 2.0, TEXT("life"), TEXT("prone_legs"), OutError) || !CheckRange(Life.ProneLegsShare, 1.0, TEXT("life"), TEXT("prone_legs_share"), OutError) ||
		!CheckRange(Life.ProneTurn, 1.0, TEXT("life"), TEXT("prone_turn"), OutError) || !CheckRange(Life.ProneTurnAfterS, 600.0, TEXT("life"), TEXT("prone_turn_after_s"), OutError) ||
		!CheckRange(Life.ProneTurnYawDeg, 90.0, TEXT("life"), TEXT("prone_turn_yaw_deg"), OutError) || !CheckRange(Life.ProneTurnDps, 1000.0, TEXT("life"), TEXT("prone_turn_dps"), OutError) ||
		!CheckRange(Life.PressLook, 1.0, TEXT("life"), TEXT("press_look"), OutError) || !CheckRange(Life.PressLookFromN, 10000.0, TEXT("life"), TEXT("press_look_from_n"), OutError))
	{
		return false;
	}
	if (Life.PressLook > 0.5 && Life.PressLookFromN <= 0.0)
	{
		OutError = TEXT("life.press_look needs press_look_from_n over 0");
		return false;
	}
	if (!CheckRange(Life.FallStep, 1.0, TEXT("life"), TEXT("fall_step"), OutError) || !CheckRange(Life.FallStepInS, 10.0, TEXT("life"), TEXT("fall_step_in_s"), OutError) ||
		!CheckRange(Life.FallStepOutS, 10.0, TEXT("life"), TEXT("fall_step_out_s"), OutError))
	{
		return false;
	}
	if (!CheckRange(Life.HoldHand, 1.0, TEXT("life"), TEXT("hold_hand"), OutError) || !CheckRange(Life.HoldHandDelayS, 60.0, TEXT("life"), TEXT("hold_hand_delay_s"), OutError) ||
		!CheckRange(Life.HoldHandS, 60.0, TEXT("life"), TEXT("hold_hand_s"), OutError))
	{
		return false;
	}
	if (!CheckRange(Life.RisePace, 1.0, TEXT("life"), TEXT("rise_pace"), OutError) || !CheckRange(Life.RisePaceRiseMps, 10.0, TEXT("life"), TEXT("rise_pace_rise_mps"), OutError) ||
		!CheckRange(Life.RisePaceFootMps, 10.0, TEXT("life"), TEXT("rise_pace_foot_mps"), OutError) || !CheckRange(Life.RisePaceMin, 1.0, TEXT("life"), TEXT("rise_pace_min"), OutError) ||
		!CheckRange(Life.RiseEndS, 10.0, TEXT("life"), TEXT("rise_end_s"), OutError) || !CheckRange(Life.RiseEndRate, 4.0, TEXT("life"), TEXT("rise_end_rate"), OutError))
	{
		return false;
	}
	// (Under a tenth of its pace the get-up counts its clip as paused, in `paused_s` and its shares.)
	if (Life.RisePace > 0.5 && Life.RisePaceMin < 0.15)
	{
		OutError = TEXT("life.rise_pace needs rise_pace_min of 0.15 or more");
		return false;
	}
	if (!CheckRange(Life.HurtLeg, 1.0, TEXT("life"), TEXT("hurt_leg"), OutError) || !CheckRange(Life.HurtLegFromNs, 1000.0, TEXT("life"), TEXT("hurt_leg_from_ns"), OutError) ||
		!CheckRange(Life.HurtLegS, 60.0, TEXT("life"), TEXT("hurt_leg_s"), OutError) || !CheckRange(Life.HurtLegCm, 10.0, TEXT("life"), TEXT("hurt_leg_cm"), OutError) ||
		!CheckRange(Life.HurtLegPalmDelayS, 10.0, TEXT("life"), TEXT("hurt_leg_palm_delay_s"), OutError) || !CheckRange(Life.HurtLegPalmS, 30.0, TEXT("life"), TEXT("hurt_leg_palm_s"), OutError))
	{
		return false;
	}
	if (!CheckRange(Life.ArmPull, 1.0, TEXT("life"), TEXT("arm_pull"), OutError) || !CheckRange(Life.ArmPullDelayS, 10.0, TEXT("life"), TEXT("arm_pull_delay_s"), OutError) ||
		!CheckRange(Life.ArmPullS, 10.0, TEXT("life"), TEXT("arm_pull_s"), OutError) || !CheckRange(Life.ArmPullRestS, 10.0, TEXT("life"), TEXT("arm_pull_rest_s"), OutError) ||
		!CheckRange(Life.ArmPullInS, 5.0, TEXT("life"), TEXT("arm_pull_in_s"), OutError) || !CheckRange(Life.ArmPullMaxN, 5000.0, TEXT("life"), TEXT("arm_pull_max_n"), OutError))
	{
		return false;
	}
	if (!CheckRange(Life.HurtTrunk, 1.0, TEXT("life"), TEXT("hurt_trunk"), OutError) || !CheckRange(Life.HurtTrunkFromNs, 1000.0, TEXT("life"), TEXT("hurt_trunk_from_ns"), OutError) ||
		!CheckRange(Life.HurtTrunkDelayS, 10.0, TEXT("life"), TEXT("hurt_trunk_delay_s"), OutError) ||
		!CheckRange(Life.HurtTrunkWithinS, 30.0, TEXT("life"), TEXT("hurt_trunk_within_s"), OutError) || !CheckRange(Life.HurtTrunkS, 30.0, TEXT("life"), TEXT("hurt_trunk_s"), OutError))
	{
		return false;
	}
	if (Life.HurtTrunk > 0.5 && Life.HurtTrunkFromNs <= 0.0)
	{
		OutError = TEXT("life.hurt_trunk needs hurt_trunk_from_ns above 0");
		return false;
	}
	if (!CheckRange(Life.HurtTrunkLying, 1.0, TEXT("life"), TEXT("hurt_trunk_lying"), OutError) ||
		!CheckRange(Life.HurtTrunkLyingFromNs, 1000.0, TEXT("life"), TEXT("hurt_trunk_lying_from_ns"), OutError))
	{
		return false;
	}
	if (Life.HurtTrunkLying > 0.5 && Life.HurtTrunkLyingFromNs <= 0.0)
	{
		OutError = TEXT("life.hurt_trunk_lying needs hurt_trunk_lying_from_ns above 0");
		return false;
	}
	if (!CheckRange(Life.StaggerHands, 1.0, TEXT("life"), TEXT("stagger_hands"), OutError))
	{
		return false;
	}
	if (Life.ArmPull > 0.5 && (Life.ArmPullS < 0.05 || Life.ArmPullInS < 0.05))
	{
		OutError = TEXT("life.arm_pull needs arm_pull_s and arm_pull_in_s of 0.05 s or more");
		return false;
	}
	if (!CheckRange(Life.HeadLevelOutS, 10.0, TEXT("life"), TEXT("head_level_out_s"), OutError))
	{
		return false;
	}
	if (Life.HeadLevel > 0.0 && (Life.HeadLevelInS < 0.02 || Life.HeadLevelOutS < 0.02))
	{
		OutError = TEXT("life.head_level needs head_level_in_s and head_level_out_s of at least 0.02 s (a turn that comes or goes faster is a jump of the neck's target)");
		return false;
	}
	if (Life.Stir > 0.5 && (Life.StirFadeS <= 0.0 || Life.StirInS < 0.02))
	{
		// A stir that never fades would stay for the run; a pose that comes in faster than 0.02 s is a jump of the target (C25).
		OutError = TEXT("life.stir needs stir_fade_s above 0 and stir_in_s of at least 0.02 s");
		return false;
	}
	if (Behaviour.StayDown > 0.5 && (Behaviour.Fear <= 0.5 || Behaviour.FearFadeS <= 0.0 || Behaviour.ProtectBlendS < 0.02 || Behaviour.LowerTurnS < 0.02))
	{
		// Without fear nothing is ever afraid; a pose that comes in faster than 0.02 s is a jump of the target (C25), and a clip whose
		// pace turns back in no time reverses the reference's speed at once.
		OutError = TEXT("behaviour.stay_down needs behaviour.fear on, fear_fade_s above 0 and protect_blend_s and lower_turn_s of at least 0.02 s");
		return false;
	}
	if (Behaviour.GiveHand > 0.5 && Behaviour.OfferBlendS < 0.02)
	{
		// An offered arm that comes in no time is a jump of its target and its muscles.
		OutError = TEXT("behaviour.give_hand needs offer_blend_s of at least 0.02 s");
		return false;
	}
	if (Behaviour.Protect > 0.5 && (Behaviour.ProtectBlendS < 0.02 || Behaviour.ProtectFromHeadNs <= 0.0 || Behaviour.ProtectFromNs <= 0.0))
	{
		OutError = TEXT("behaviour.protect needs protect_blend_s of at least 0.02 s and protect_from_head_ns and protect_from_ns above 0");
		return false;
	}
	if (Behaviour.Struggle > 0.5 && (Behaviour.StruggleEveryS <= 0.0 || Behaviour.StruggleAttemptS <= 0.0 || Behaviour.StruggleBlendS < 0.02))
	{
		// At 0 a drag's run ended in the tick it began and was drawn again every tick (the independent reading of the window's diff).
		OutError = TEXT("behaviour.struggle needs struggle_every_s and struggle_attempt_s above 0 and struggle_blend_s of at least 0.02 s");
		return false;
	}
	if (!CheckRange(FallAim.Aim, 1.0, TEXT("fall"), TEXT("aim"), OutError) || !CheckRange(FallAim.ReachAheadCm, 200.0, TEXT("fall"), TEXT("reach_ahead_cm"), OutError) ||
		!CheckRange(FallAim.HandHeightCm, 50.0, TEXT("fall"), TEXT("hand_height_cm"), OutError) || !CheckRange(FallAim.ReachBlendS, 2.0, TEXT("fall"), TEXT("reach_blend_s"), OutError) ||
		!CheckRange(FallAim.WayFollowS, 2.0, TEXT("fall"), TEXT("way_follow_s"), OutError) || !CheckRange(FallAim.ReachStiffness, 20.0, TEXT("fall"), TEXT("arm_reach_stiffness"), OutError) ||
		!CheckRange(FallAim.ReachDamping, 20.0, TEXT("fall"), TEXT("arm_reach_damping"), OutError) || !CheckRange(FallAim.YieldStiffness, 20.0, TEXT("fall"), TEXT("arm_yield_stiffness"), OutError) ||
		!CheckRange(FallAim.YieldDamping, 20.0, TEXT("fall"), TEXT("arm_yield_damping"), OutError) ||
		!CheckRange(FallAim.ReachBack, 1.0, TEXT("fall"), TEXT("reach_back"), OutError) ||
		!CheckRange(FallAim.Blend, 1.0, TEXT("fall"), TEXT("blend"), OutError) || !CheckRange(FallAim.BlendShare, 1.0, TEXT("fall"), TEXT("blend_share"), OutError) ||
		!CheckRange(FallAim.BlendFollowS, 2.0, TEXT("fall"), TEXT("blend_follow_s"), OutError) || !CheckRange(FallAim.BlendClipS, 10.0, TEXT("fall"), TEXT("blend_clip_s"), OutError) ||
		!CheckRange(FallAim.ArmCurve, 1.0, TEXT("fall"), TEXT("arm_curve"), OutError) || !CheckRange(FallAim.ArmBraceFromS, 2.0, TEXT("fall"), TEXT("arm_brace_from_s"), OutError) ||
		!CheckRange(FallAim.ArmFarStiffness, 20.0, TEXT("fall"), TEXT("arm_far_stiffness"), OutError) || !CheckRange(FallAim.ArmFarDamping, 20.0, TEXT("fall"), TEXT("arm_far_damping"), OutError) ||
		!CheckRange(FallAim.ArmBraceStiffness, 20.0, TEXT("fall"), TEXT("arm_brace_stiffness"), OutError) || !CheckRange(FallAim.ArmBraceDamping, 20.0, TEXT("fall"), TEXT("arm_brace_damping"), OutError) ||
		!CheckRange(FallAim.ArmTouchStiffness, 20.0, TEXT("fall"), TEXT("arm_touch_stiffness"), OutError) || !CheckRange(FallAim.ArmTouchDamping, 20.0, TEXT("fall"), TEXT("arm_touch_damping"), OutError) ||
		!CheckRange(FallAim.Catch, 1.0, TEXT("fall"), TEXT("catch"), OutError) || !CheckRange(FallAim.CatchTiltDeg, 120.0, TEXT("fall"), TEXT("catch_tilt_deg"), OutError) ||
		!CheckRange(FallAim.CatchAhead, 5.0, TEXT("fall"), TEXT("catch_ahead"), OutError) || !CheckRange(FallAim.CatchReach, 1.0, TEXT("fall"), TEXT("catch_reach"), OutError) ||
		!CheckRange(FallAim.CatchFollowS, 2.0, TEXT("fall"), TEXT("catch_follow_s"), OutError) || !CheckRange(FallAim.CatchHoldS, 2.0, TEXT("fall"), TEXT("catch_hold_s"), OutError) ||
		!CheckRange(FallAim.CatchBlendS, 2.0, TEXT("fall"), TEXT("catch_blend_s"), OutError) || !CheckRange(FallAim.CatchBack, 1.0, TEXT("fall"), TEXT("catch_back"), OutError) ||
		!CheckRange(FallAim.CatchMaxTorqueScale, 5.0, TEXT("fall"), TEXT("catch_max_torque_scale"), OutError) ||
		!CheckRange(FallAim.CatchTurnDeg, 180.0, TEXT("fall"), TEXT("catch_turn_deg"), OutError) ||
		!CheckRange(FallAim.CatchJointBlend, 1.0, TEXT("fall"), TEXT("catch_joint_blend"), OutError) ||
		!CheckRange(FallAim.CatchLetGoAtTrunk, 1.0, TEXT("fall"), TEXT("catch_let_go_at_trunk"), OutError) ||
		!CheckRange(FallAim.CatchHoldFixed, 1.0, TEXT("fall"), TEXT("catch_hold_fixed"), OutError) ||
		!CheckRange(FallAim.CatchInChest, 1.0, TEXT("fall"), TEXT("catch_in_chest"), OutError) ||
		!CheckRange(FallAim.DraggedLies, 1.0, TEXT("fall"), TEXT("dragged_lies"), OutError) ||
		!CheckRange(FallAim.CatchTiltForwardDeg, 90.0, TEXT("fall"), TEXT("catch_tilt_forward_deg"), OutError) ||
		!CheckRange(FallAim.Head, 1.0, TEXT("fall"), TEXT("head"), OutError) || !CheckRange(FallAim.HeadStiffness, 20.0, TEXT("fall"), TEXT("head_stiffness"), OutError) ||
		!CheckRange(FallAim.HeadDamping, 20.0, TEXT("fall"), TEXT("head_damping"), OutError) || !CheckRange(FallAim.HeadFollowS, 2.0, TEXT("fall"), TEXT("head_follow_s"), OutError) ||
		!CheckRange(FallAim.HeadBackDeg, 90.0, TEXT("fall"), TEXT("head_back_deg"), OutError) || !CheckRange(FallAim.HeadForwardDeg, 90.0, TEXT("fall"), TEXT("head_forward_deg"), OutError) ||
		!CheckRange(FallAim.HeadSideDeg, 90.0, TEXT("fall"), TEXT("head_side_deg"), OutError) ||
		!CheckRange(FallAim.Curl, 1.0, TEXT("fall"), TEXT("curl"), OutError) || !CheckRange(FallAim.CurlBelowS, 2.0, TEXT("fall"), TEXT("curl_below_s"), OutError) ||
		!CheckRange(FallAim.Sit, 1.0, TEXT("fall"), TEXT("sit"), OutError) || !CheckRange(FallAim.SitFrom, 1.0, TEXT("fall"), TEXT("sit_from"), OutError) ||
		!CheckRange(FallAim.SitBlendS, 2.0, TEXT("fall"), TEXT("sit_blend_s"), OutError) ||
		!CheckRange(FallAim.Turn, 1.0, TEXT("fall"), TEXT("turn"), OutError) || !CheckRange(FallAim.TurnMinS, 2.0, TEXT("fall"), TEXT("turn_min_s"), OutError) ||
		!CheckRange(FallAim.TurnBlendS, 2.0, TEXT("fall"), TEXT("turn_blend_s"), OutError) ||
		!CheckRange(FallAim.TurnSideMin, 1.0, TEXT("fall"), TEXT("turn_side_min"), OutError) ||
		!CheckRange(FallAim.TurnSideFall, 1.0, TEXT("fall"), TEXT("turn_side_fall"), OutError) ||
		!CheckRange(FallAim.CatchAcross, 1.0, TEXT("fall"), TEXT("catch_across"), OutError) ||
		!CheckRange(FallAim.CurlFromNs, 1000.0, TEXT("fall"), TEXT("curl_from_ns"), OutError) ||
		!CheckRange(FallAim.SitLegStiffness, 20.0, TEXT("fall"), TEXT("sit_leg_stiffness"), OutError) ||
		!CheckRange(FallAim.Palms, 1.0, TEXT("fall"), TEXT("palms"), OutError) || !CheckRange(FallAim.PalmShare, 1.0, TEXT("fall"), TEXT("palm_share"), OutError) ||
		!CheckRange(FallAim.SignOutsideCm, 300.0, TEXT("fall"), TEXT("sign_outside_cm"), OutError) || !CheckRange(FallAim.SignHoldS, 1.0, TEXT("fall"), TEXT("sign_hold_s"), OutError) ||
		!CheckRange(FallAim.SignStepSupportS, 1.0, TEXT("fall"), TEXT("sign_step_support_s"), OutError) ||
		!CheckRange(FallAim.Ready, 1.0, TEXT("fall"), TEXT("ready"), OutError) ||
		!CheckRange(FallAim.ReadyCatchSign, 1.0, TEXT("fall"), TEXT("ready_catch_sign"), OutError) ||
		!CheckRange(FallAim.PlainFalls, 1.0, TEXT("fall"), TEXT("plain_falls"), OutError) ||
		!CheckRange(FallAim.PlainBackShare, 1.0, TEXT("fall"), TEXT("plain_back_share"), OutError) ||
		!CheckRange(FallAim.KnockoutBack, 1.0, TEXT("fall"), TEXT("knockout_back"), OutError) ||
		!CheckRange(FallAim.KnockoutFrontShare, 1.0, TEXT("fall"), TEXT("knockout_front_share"), OutError) ||
		!CheckRange(FallAim.KnockoutNeckS, 2.0, TEXT("fall"), TEXT("knockout_neck_s"), OutError) ||
		!CheckRange(FallAim.KnockoutNeckShare, 1.0, TEXT("fall"), TEXT("knockout_neck_share"), OutError) ||
		!CheckRange(FallAim.PlainBlowNs, 2000.0, TEXT("fall"), TEXT("plain_blow_ns"), OutError) ||
		!CheckRange(FallAim.PlainForwardShare, 1.0, TEXT("fall"), TEXT("plain_forward_share"), OutError) ||
		!CheckRange(FallAim.CatchReachForward, 1.0, TEXT("fall"), TEXT("catch_reach_forward"), OutError) ||
		!CheckRange(FallAim.FarArmForward, 5.0, TEXT("fall"), TEXT("far_arm_forward"), OutError) ||
		!CheckRange(FallAim.CatchSurface, 1.0, TEXT("fall"), TEXT("catch_surface"), OutError) ||
		!CheckRange(FallAim.CatchThing, 1.0, TEXT("fall"), TEXT("catch_thing"), OutError) ||
		!CheckRange(FallAim.CatchThingSpreadCm, 60.0, TEXT("fall"), TEXT("catch_thing_spread_cm"), OutError) ||
		!CheckRange(FallAim.CatchSurfaceOverFloorCm, 200.0, TEXT("fall"), TEXT("catch_surface_over_floor_cm"), OutError) ||
		!CheckRange(FallAim.CatchSurfaceHandCm, 30.0, TEXT("fall"), TEXT("catch_surface_hand_cm"), OutError) ||
		!CheckRange(FallAim.TurnHead, 1.0, TEXT("fall"), TEXT("turn_head"), OutError) ||
		!CheckRange(FallAim.Crouch, 1.0, TEXT("fall"), TEXT("crouch"), OutError) || !CheckRange(FallAim.CrouchBlendS, 2.0, TEXT("fall"), TEXT("crouch_blend_s"), OutError))
	{
		return false;
	}
	// R3's lower bounds: a hand reaching less than half its arm comes near its shoulder (the elbow's target turns over), and a blend of
	// no time is a step.
	if (FallAim.CatchReach < 0.5)
	{
		OutError = FString::Printf(TEXT("fall.catch_reach is %g; it is 0.5 to 1 (a hand nearer its shoulder turns the elbow over)"), FallAim.CatchReach);
		return false;
	}
	for (const TPair<const TCHAR*, double>& Blend : { TPair<const TCHAR*, double>(TEXT("catch_blend_s"), FallAim.CatchBlendS),
		TPair<const TCHAR*, double>(TEXT("sit_blend_s"), FallAim.SitBlendS), TPair<const TCHAR*, double>(TEXT("turn_blend_s"), FallAim.TurnBlendS),
		TPair<const TCHAR*, double>(TEXT("crouch_blend_s"), FallAim.CrouchBlendS),
		TPair<const TCHAR*, double>(TEXT("catch_follow_s"), FallAim.CatchFollowS), TPair<const TCHAR*, double>(TEXT("head_follow_s"), FallAim.HeadFollowS) })
	{
		if (Blend.Value < 0.02)
		{
			OutError = FString::Printf(TEXT("fall.%s is %g; it is 0.02 s or more (a blend or a follow of no time is a step)"), Blend.Key, Blend.Value);
			return false;
		}
	}
	// A way straight back has no side: with no lower bound it turned the body to its right.
	if (FallAim.TurnSideMin < 0.01)
	{
		OutError = FString::Printf(TEXT("fall.turn_side_min is %g; it is 0.01 to 1 (a way with no side has nothing to turn to)"), FallAim.TurnSideMin);
		return false;
	}
	// The palm's turn is palm_share of a quarter turn about the forearm, and the wrist's range is 60 degrees.
	if (FallAim.PalmShare > 0.67)
	{
		OutError = FString::Printf(TEXT("fall.palm_share is %g; it is 0 to 0.67 (a quarter turn's share beyond the wrist's 60 degrees)"), FallAim.PalmShare);
		return false;
	}
	if (!CheckRange(Weight.FollowS, 5.0, TEXT("muscles"), TEXT("weight_follow_s"), OutError) ||
		!CheckRange(Weight.LegsBy, 1.0, TEXT("muscles"), TEXT("weight_legs_by"), OutError) ||
		!CheckRange(Weight.AnkleAsTorque, 1.0, TEXT("balance"), TEXT("ankle_as_torque"), OutError) ||
		!CheckRange(Weight.InternalShare, 1.0, TEXT("assist"), TEXT("internal_share"), OutError) ||
		!CheckRange(Weight.InternalHips, 2.0, TEXT("assist"), TEXT("internal_hips"), OutError) ||
		!CheckRange(Weight.StaggerHoldAfterHitS, 30.0, TEXT("assist"), TEXT("stagger_hold_after_hit_s"), OutError) ||
		!CheckRange(Weight.StaggerHoldFadeS, 5.0, TEXT("assist"), TEXT("stagger_hold_fade_s"), OutError))
	{
		return false;
	}

	const TPair<const TCHAR*, const FSandboxAssistTuning*> Assists[] = {
		{ TEXT("assist.pelvis"), &Pelvis }, { TEXT("assist.chest"), &Chest }, { TEXT("assist.head"), &Head }, { TEXT("assist.feet"), &Feet } };
	for (const TPair<const TCHAR*, const FSandboxAssistTuning*>& Entry : Assists)
	{
		if (!CheckRange(Entry.Value->HorizontalNPerM, MaxLinearStiffness, Entry.Key, TEXT("horizontal_n_per_m"), OutError) ||
			!CheckRange(Entry.Value->VerticalNPerM, MaxLinearStiffness, Entry.Key, TEXT("vertical_n_per_m"), OutError) ||
			!CheckRange(Entry.Value->AngularNmPerRad, MaxAngularStiffness, Entry.Key, TEXT("angular_nm_per_rad"), OutError) ||
			!CheckRange(Entry.Value->DampingS, MaxDampingS, Entry.Key, TEXT("damping_s"), OutError) ||
			!CheckRange(Entry.Value->MaxTorqueNm, MaxTorque, Entry.Key, TEXT("max_torque_nm"), OutError) ||
			!CheckRange(Entry.Value->MaxForceN, 100000.0, Entry.Key, TEXT("max_force_n"), OutError))
		{
			return false;
		}
	}
	if (!CheckRange(GetUp.RestS, 600.0, TEXT("getup"), TEXT("rest_s"), OutError) ||
		!CheckRange(GetUp.EaseS, 10.0, TEXT("getup"), TEXT("ease_s"), OutError) ||
		!CheckRange(GetUp.Rate, 4.0, TEXT("getup"), TEXT("rate"), OutError) ||
		!CheckRange(GetUp.EndS, 60.0, TEXT("getup"), TEXT("end_s"), OutError) ||
		!CheckRange(GetUp.HoldForceN, 100000.0, TEXT("getup"), TEXT("hold_force_n"), OutError) ||
		!CheckRange(GetUp.StallS, 60.0, TEXT("getup"), TEXT("stall_s"), OutError) ||
		!CheckRange(GetUp.WaitS, 60.0, TEXT("getup"), TEXT("wait_s"), OutError) ||
		!CheckRange(GetUp.LostCm, 1000.0, TEXT("getup"), TEXT("lost_cm"), OutError) ||
		!CheckRange(GetUp.UprightDeg, 180.0, TEXT("getup"), TEXT("upright_deg"), OutError) ||
		!CheckRange(GetUp.RestPerNsS, 0.1, TEXT("getup"), TEXT("rest_per_ns_s"), OutError) ||
		!CheckRange(GetUp.RestMaxS, 60.0, TEXT("getup"), TEXT("rest_max_s"), OutError) ||
		!CheckRange(GetUp.CarryNPerMPerKg, 10000.0, TEXT("getup"), TEXT("carry_n_per_m_per_kg"), OutError) ||
		!CheckRange(GetUp.CarryNmPerRadPerKg, 1000.0, TEXT("getup"), TEXT("carry_nm_per_rad_per_kg"), OutError) ||
		!CheckRange(GetUp.CarryDampingS, 5.0, TEXT("getup"), TEXT("carry_damping_s"), OutError) ||
		!CheckRange(GetUp.CarryStepMps, 100.0, TEXT("getup"), TEXT("carry_step_mps"), OutError) ||
		!CheckRange(GetUp.CarryMaxWeights, 100.0, TEXT("getup"), TEXT("carry_max_weights"), OutError) ||
		!CheckRange(GetUp.CarryMaxUpWeights, 100.0, TEXT("getup"), TEXT("carry_max_up_weights"), OutError) ||
		!CheckRange(GetUp.CarryMaxNmPerKg, 1000.0, TEXT("getup"), TEXT("carry_max_nm_per_kg"), OutError) ||
		!CheckRange(GetUp.CarryReleaseS, 5.0, TEXT("getup"), TEXT("carry_release_s"), OutError) ||
		!CheckRange(GetUp.CarryYieldNs, 10000.0, TEXT("getup"), TEXT("carry_yield_ns"), OutError) ||
		!CheckRange(GetUp.HoldChain, 3.0, TEXT("getup"), TEXT("hold_chain"), OutError) ||
		!CheckRange(GetUp.HoldRestFullN, 100000.0, TEXT("getup"), TEXT("hold_rest_full_n"), OutError) ||
		!CheckRange(GetUp.HoldChainFullN, 10000.0, TEXT("getup"), TEXT("hold_chain_full_n"), OutError) ||
		!CheckRange(GetUp.HoldChainShare, 1.0, TEXT("getup"), TEXT("hold_chain_share"), OutError) ||
		!CheckRange(GetUp.HoldSlowFromN, 100000.0, TEXT("getup"), TEXT("hold_slow_from_n"), OutError) ||
		!CheckRange(GetUp.HoldPressPace, 1.0, TEXT("getup"), TEXT("hold_press_pace"), OutError) ||
		!CheckRange(GetUp.HitBackS, 10.0, TEXT("getup"), TEXT("hit_back_s"), OutError) ||
		!CheckRange(GetUp.HitFreesPart, 1.0, TEXT("getup"), TEXT("hit_frees_part"), OutError) ||
		!CheckRange(GetUp.HitFreesLinks, 10.0, TEXT("getup"), TEXT("hit_frees_links"), OutError) ||
		!CheckRange(GetUp.HitFreesFullNs, 1000.0, TEXT("getup"), TEXT("hit_frees_full_ns"), OutError) ||
		!CheckRange(GetUp.StrictRelease, 2.0, TEXT("getup"), TEXT("strict_release"), OutError) ||
		!CheckRange(GetUp.StartBlendS, 10.0, TEXT("getup"), TEXT("start_blend_s"), OutError) ||
		!CheckRange(GetUp.StartOrder, 1.0, TEXT("getup"), TEXT("start_order"), OutError) ||
		!CheckRange(GetUp.StartOrderRoll, 2.0, TEXT("getup"), TEXT("start_order_roll"), OutError) ||
		!CheckRange(GetUp.LagPace, 1.0, TEXT("getup"), TEXT("lag_pace"), OutError) ||
		!CheckRange(GetUp.GiveUpLieCm, 100.0, TEXT("getup"), TEXT("give_up_lie_cm"), OutError) ||
		!CheckRange(GetUp.LagPaceFromDeg, 180.0, TEXT("getup"), TEXT("lag_pace_from_deg"), OutError) ||
		!CheckRange(GetUp.LagPaceToDeg, 180.0, TEXT("getup"), TEXT("lag_pace_to_deg"), OutError) ||
		!CheckRange(GetUp.LagPaceMin, 1.0, TEXT("getup"), TEXT("lag_pace_min"), OutError) ||
		!CheckRange(GetUp.LagPaceS, 10.0, TEXT("getup"), TEXT("lag_pace_s"), OutError) ||
		!CheckRange(GetUp.StartOrderS, 10.0, TEXT("getup"), TEXT("start_order_s"), OutError) ||
		!CheckRange(GetUp.StartArmsAt, 1.0, TEXT("getup"), TEXT("start_arms_at"), OutError) ||
		!CheckRange(GetUp.StartLegsAt, 1.0, TEXT("getup"), TEXT("start_legs_at"), OutError) ||
		!CheckRange(GetUp.StartPartShare, 1.0, TEXT("getup"), TEXT("start_part_share"), OutError) ||
		!CheckRange(GetUp.StartKneesFirst, 1.0, TEXT("getup"), TEXT("start_knees_first"), OutError) ||
		!CheckRange(GetUp.StartKneesAt, 1.0, TEXT("getup"), TEXT("start_knees_at"), OutError) ||
		!CheckRange(GetUp.EaseDampingFloor, 1.0, TEXT("getup"), TEXT("ease_damping_floor"), OutError) ||
		!CheckRange(GetUp.MatchWindowS, 10.0, TEXT("getup"), TEXT("match_window_s"), OutError) ||
		!CheckRange(GetUp.MatchPelvis, 100.0, TEXT("getup"), TEXT("match_pelvis"), OutError) ||
		!CheckRange(GetUp.MatchTrunk, 100.0, TEXT("getup"), TEXT("match_trunk"), OutError) ||
		!CheckRange(GetUp.MatchHands, 100.0, TEXT("getup"), TEXT("match_hands"), OutError) ||
		!CheckRange(GetUp.MatchElbows, 100.0, TEXT("getup"), TEXT("match_elbows"), OutError) ||
		!CheckRange(GetUp.MatchFeet, 100.0, TEXT("getup"), TEXT("match_feet"), OutError) ||
		!CheckRange(GetUp.MatchKnees, 100.0, TEXT("getup"), TEXT("match_knees"), OutError) ||
		!CheckRange(GetUp.MatchUpCmPerDeg, 100.0, TEXT("getup"), TEXT("match_up_cm_per_deg"), OutError) ||
		!CheckRange(GetUp.MatchGivenUpCm, 1000.0, TEXT("getup"), TEXT("match_given_up_cm"), OutError) ||
		!CheckRange(GetUp.MatchLateCmPerS, 1000.0, TEXT("getup"), TEXT("match_late_cm_per_s"), OutError) ||
		!CheckRange(GetUp.Roll, 1.0, TEXT("getup"), TEXT("roll"), OutError) ||
		!CheckRange(GetUp.RollSideDeg, 90.0, TEXT("getup"), TEXT("roll_side_deg"), OutError) ||
		!CheckRange(GetUp.RollDoneDeg, 90.0, TEXT("getup"), TEXT("roll_done_deg"), OutError) ||
		!CheckRange(GetUp.RollS, 10.0, TEXT("getup"), TEXT("roll_s"), OutError) ||
		!CheckRange(GetUp.RollWay, 2.0, TEXT("getup"), TEXT("roll_way"), OutError) ||
		!CheckRange(GetUp.RollBlendS, 10.0, TEXT("getup"), TEXT("roll_blend_s"), OutError) ||
		!CheckRange(GetUp.RollPush, 3.0, TEXT("getup"), TEXT("roll_push"), OutError) ||
		!CheckRange(GetUp.RollStaged, 1.0, TEXT("getup"), TEXT("roll_staged"), OutError) ||
		!CheckRange(GetUp.RollLimbsS, 10.0, TEXT("getup"), TEXT("roll_limbs_s"), OutError) ||
		!CheckRange(GetUp.RollTrunkS, 10.0, TEXT("getup"), TEXT("roll_trunk_s"), OutError) ||
		!CheckRange(GetUp.TurnFront, 1.0, TEXT("getup"), TEXT("turn_front"), OutError) ||
		!CheckRange(GetUp.TurnAway, 1.0, TEXT("getup"), TEXT("turn_away"), OutError) ||
		!CheckRange(GetUp.TurnPalm, 1.0, TEXT("getup"), TEXT("turn_palm"), OutError) ||
		!CheckRange(GetUp.TurnPalmFromDeg, 90.0, TEXT("getup"), TEXT("turn_palm_from_deg"), OutError) ||
		!CheckRange(GetUp.TurnPalmOutCm, 50.0, TEXT("getup"), TEXT("turn_palm_out_cm"), OutError) ||
		!CheckRange(GetUp.TurnPalmBackCm, 50.0, TEXT("getup"), TEXT("turn_palm_back_cm"), OutError) ||
		!CheckRange(GetUp.TurnPalmBlendS, 10.0, TEXT("getup"), TEXT("turn_palm_blend_s"), OutError) ||
		!CheckRange(GetUp.TurnPalmReleaseS, 10.0, TEXT("getup"), TEXT("turn_palm_release_s"), OutError) ||
		!CheckRange(GetUp.TurnPalmPropS, 10.0, TEXT("getup"), TEXT("turn_palm_prop_s"), OutError) ||
		!CheckRange(GetUp.TurnPalmHoldS, 10.0, TEXT("getup"), TEXT("turn_palm_hold_s"), OutError) ||
		!CheckRange(GetUp.TurnGatherS, 10.0, TEXT("getup"), TEXT("turn_gather_s"), OutError) ||
		!CheckRange(GetUp.TurnPushS, 10.0, TEXT("getup"), TEXT("turn_push_s"), OutError) ||
		!CheckRange(GetUp.TurnOverS, 10.0, TEXT("getup"), TEXT("turn_over_s"), OutError) ||
		!CheckRange(GetUp.TurnSettleS, 10.0, TEXT("getup"), TEXT("turn_settle_s"), OutError) ||
		!CheckRange(GetUp.TurnFreeS, 5.0, TEXT("getup"), TEXT("turn_free_s"), OutError) ||
		!CheckRange(GetUp.TurnPropFromS, 5.0, TEXT("getup"), TEXT("turn_prop_from_s"), OutError) ||
		!CheckRange(GetUp.RollStillS, 5.0, TEXT("getup"), TEXT("roll_still_s"), OutError) ||
		!CheckRange(GetUp.RollStillDps, 720.0, TEXT("getup"), TEXT("roll_still_dps"), OutError) ||
		!CheckRange(GetUp.RollStillPropped, 1.0, TEXT("getup"), TEXT("roll_still_propped"), OutError) ||
		!CheckRange(GetUp.TurnWaitS, 10.0, TEXT("getup"), TEXT("turn_wait_s"), OutError) ||
		!CheckRange(GetUp.TurnSideDeg, 90.0, TEXT("getup"), TEXT("turn_side_deg"), OutError) ||
		!CheckRange(GetUp.FitSurface, 1.0, TEXT("getup"), TEXT("fit_surface"), OutError) ||
		!CheckRange(GetUp.OverSurface, 1.0, TEXT("getup"), TEXT("over_surface"), OutError) ||
		!CheckRange(GetUp.OverSurfaceCm, 200.0, TEXT("getup"), TEXT("over_surface_cm"), OutError) ||
		!CheckRange(GetUp.OverFeetCm, 100.0, TEXT("getup"), TEXT("over_feet_cm"), OutError) ||
		!CheckRange(GetUp.OverFromS, 10.0, TEXT("getup"), TEXT("over_from_s"), OutError) ||
		!CheckRange(GetUp.OverToS, 10.0, TEXT("getup"), TEXT("over_to_s"), OutError) ||
		!CheckRange(GetUp.StoodOneFootS, 10.0, TEXT("getup"), TEXT("stood_one_foot_s"), OutError) ||
		!CheckRange(GetUp.HeldUpCarry, 1.0, TEXT("getup"), TEXT("held_up_carry"), OutError) ||
		!CheckRange(GetUp.LiftCapShare, 3.0, TEXT("getup"), TEXT("lift_cap_share"), OutError) ||
		!CheckRange(GetUp.LiftDropS, 5.0, TEXT("getup"), TEXT("lift_drop_s"), OutError) ||
		!CheckRange(GetUp.LiftBackS, 5.0, TEXT("getup"), TEXT("lift_back_s"), OutError) ||
		!CheckRange(GetUp.LiftReleaseShare, 1.0, TEXT("getup"), TEXT("lift_release_share"), OutError) ||
		!CheckRange(GetUp.StoodOneFootShare, 2.0, TEXT("getup"), TEXT("stood_one_foot_share"), OutError) ||
		!CheckRange(GetUp.KeepRisenStanceCm, 200.0, TEXT("getup"), TEXT("keep_risen_stance_cm"), OutError) ||
		!CheckRange(GetUp.OverShinsCm, 100.0, TEXT("getup"), TEXT("over_shins_cm"), OutError) ||
		!CheckRange(GetUp.OverLostCm, 300.0, TEXT("getup"), TEXT("over_lost_cm"), OutError) ||
		!CheckRange(GetUp.TablePalms, 1.0, TEXT("getup"), TEXT("table_palms"), OutError) ||
		!CheckRange(GetUp.TablePalmOutCm, 40.0, TEXT("getup"), TEXT("table_palm_out_cm"), OutError) ||
		!CheckRange(GetUp.TablePalmBackCm, 40.0, TEXT("getup"), TEXT("table_palm_back_cm"), OutError) ||
		!CheckRange(GetUp.TablePalmApproachCm, 30.0, TEXT("getup"), TEXT("table_palm_approach_cm"), OutError) ||
		!CheckRange(GetUp.TablePalmPressCm, 10.0, TEXT("getup"), TEXT("table_palm_press_cm"), OutError) ||
		!CheckRange(GetUp.TablePalmBlendS, 3.0, TEXT("getup"), TEXT("table_palm_blend_s"), OutError) ||
		!CheckRange(GetUp.TablePalmInS, 3.0, TEXT("getup"), TEXT("table_palm_in_s"), OutError) ||
		!CheckRange(GetUp.TablePalmS, 5.0, TEXT("getup"), TEXT("table_palm_s"), OutError) ||
		!CheckRange(GetUp.TablePalmStrength, 10.0, TEXT("getup"), TEXT("table_palm_strength"), OutError) ||
		!CheckRange(GetUp.TablePalmMinCm, 200.0, TEXT("getup"), TEXT("table_palm_min_cm"), OutError) ||
		!CheckRange(GetUp.TablePalmReachMinShare, 1.0, TEXT("getup"), TEXT("table_palm_reach_min_share"), OutError) ||
		!CheckRange(GetUp.TablePalmTravelStrength, 10.0, TEXT("getup"), TEXT("table_palm_travel_strength"), OutError) ||
		!CheckRange(GetUp.TablePalmOnS, 3.0, TEXT("getup"), TEXT("table_palm_on_s"), OutError) ||
		!CheckRange(GetUp.TablePalmOnCm, 20.0, TEXT("getup"), TEXT("table_palm_on_cm"), OutError) ||
		!CheckRange(GetUp.TablePalmLiftS, 3.0, TEXT("getup"), TEXT("table_palm_lift_s"), OutError) ||
		!CheckRange(GetUp.TablePalmLiftBackCm, 30.0, TEXT("getup"), TEXT("table_palm_lift_back_cm"), OutError) ||
		!CheckRange(GetUp.TablePalmLiftOutCm, 60.0, TEXT("getup"), TEXT("table_palm_lift_out_cm"), OutError) ||
		!CheckRange(GetUp.TablePalmAimFadeFromDeg, 180.0, TEXT("getup"), TEXT("table_palm_aim_fade_from_deg"), OutError) ||
		!CheckRange(GetUp.TablePalmAimFadeToDeg, 180.0, TEXT("getup"), TEXT("table_palm_aim_fade_to_deg"), OutError) ||
		!CheckRange(GetUp.TableRate, 3.0, TEXT("getup"), TEXT("table_rate"), OutError) ||
		!CheckRange(GetUp.TablePalmEdgeCm, 30.0, TEXT("getup"), TEXT("table_palm_edge_cm"), OutError) ||
		!CheckRange(GetUp.TablePalmElbowOut, 3.0, TEXT("getup"), TEXT("table_palm_elbow_out"), OutError) ||
		!CheckRange(GetUp.TablePalmElbowBack, 3.0, TEXT("getup"), TEXT("table_palm_elbow_back"), OutError) ||
		!CheckRange(GetUp.TablePalmElbowDown, 3.0, TEXT("getup"), TEXT("table_palm_elbow_down"), OutError) ||
		!CheckRange(GetUp.TablePalmAheadCm, 60.0, TEXT("getup"), TEXT("table_palm_ahead_cm"), OutError) ||
		!CheckRange(GetUp.TablePalmElbowFore, 3.0, TEXT("getup"), TEXT("table_palm_elbow_fore"), OutError) ||
		!CheckRange(GetUp.TablePushS, 6.0, TEXT("getup"), TEXT("table_push_s"), OutError) ||
		!CheckRange(GetUp.TablePushLegsAt, 0.9, TEXT("getup"), TEXT("table_push_legs_at"), OutError) ||
		!CheckRange(GetUp.TablePushSpineAt, 0.9, TEXT("getup"), TEXT("table_push_spine_at"), OutError) ||
		!CheckRange(GetUp.TablePushChestAt, 0.9, TEXT("getup"), TEXT("table_push_chest_at"), OutError) ||
		!CheckRange(GetUp.TablePushHeadAt, 0.9, TEXT("getup"), TEXT("table_push_head_at"), OutError) ||
		!CheckRange(GetUp.TablePushPartShare, 1.0, TEXT("getup"), TEXT("table_push_part_share"), OutError) ||
		!CheckRange(GetUp.TableStep, 1.0, TEXT("getup"), TEXT("table_step"), OutError) ||
		!CheckRange(GetUp.TableStepAt, 1.0, TEXT("getup"), TEXT("table_step_at"), OutError) ||
		!CheckRange(GetUp.TableStepCm, 80.0, TEXT("getup"), TEXT("table_step_cm"), OutError) ||
		!CheckRange(GetUp.TableStepLiftCm, 40.0, TEXT("getup"), TEXT("table_step_lift_cm"), OutError) ||
		!CheckRange(GetUp.TableStepS, 3.0, TEXT("getup"), TEXT("table_step_s"), OutError) ||
		!CheckRange(GetUp.TableStepBlendS, 2.0, TEXT("getup"), TEXT("table_step_blend_s"), OutError) ||
		!CheckRange(GetUp.TableReleaseShare, 1.2, TEXT("getup"), TEXT("table_release_share"), OutError) ||
		!CheckRange(GetUp.TableReleaseS, 2.0, TEXT("getup"), TEXT("table_release_s"), OutError) ||
		!CheckRange(GetUp.TableLegs, 1.0, TEXT("getup"), TEXT("table_legs"), OutError) ||
		!CheckRange(GetUp.TableFromS, 10.0, TEXT("getup"), TEXT("table_from_s"), OutError) ||
		!CheckRange(GetUp.TableToS, 10.0, TEXT("getup"), TEXT("table_to_s"), OutError) ||
		!CheckRange(GetUp.FitFloor, 1.0, TEXT("getup"), TEXT("fit_floor"), OutError) ||
		!CheckRange(GetUp.FitEaseS, 10.0, TEXT("getup"), TEXT("fit_ease_s"), OutError) ||
		!CheckRange(GetUp.FitFreeZ, 1.0, TEXT("getup"), TEXT("fit_free_z"), OutError) ||
		!CheckRange(GetUp.Drag, 1.0, TEXT("getup"), TEXT("drag"), OutError) ||
		!CheckRange(GetUp.DragForceN, 100000.0, TEXT("getup"), TEXT("drag_force_n"), OutError) ||
		!CheckRange(GetUp.DragS, 10.0, TEXT("getup"), TEXT("drag_s"), OutError) ||
		!CheckRange(GetUp.DragMps, 100.0, TEXT("getup"), TEXT("drag_mps"), OutError) ||
		!CheckRange(GetUp.DragFreeS, 60.0, TEXT("getup"), TEXT("drag_free_s"), OutError) ||
		!CheckRange(GetUp.ArmAnswer, 3.0, TEXT("getup"), TEXT("arm_answer"), OutError) ||
		!CheckRange(GetUp.ArmYieldScale, 1.0, TEXT("getup"), TEXT("arm_yield_scale"), OutError) ||
		!CheckRange(GetUp.ArmReachCm, 100.0, TEXT("getup"), TEXT("arm_reach_cm"), OutError) ||
		!CheckRange(GetUp.ArmPullScale, 5.0, TEXT("getup"), TEXT("arm_pull_scale"), OutError) ||
		!CheckRange(GetUp.ArmPullInCm, 100.0, TEXT("getup"), TEXT("arm_pull_in_cm"), OutError) ||
		!CheckRange(GetUp.ArmFollowS, 10.0, TEXT("getup"), TEXT("arm_follow_s"), OutError) ||
		!CheckRange(Motion.ContactCm, 100.0, TEXT("motion"), TEXT("contact_cm"), OutError) ||
		!CheckRange(Motion.ContactMps, 100.0, TEXT("motion"), TEXT("contact_mps"), OutError))
	{
		return false;
	}
	if (GetUp.MatchPelvis + GetUp.MatchTrunk + GetUp.MatchHands + GetUp.MatchElbows + GetUp.MatchFeet + GetUp.MatchKnees <= 0.0)
	{
		OutError = TEXT("the get-up's matcher needs at least one of the places it compares weighed above 0 (getup.match_pelvis to match_knees)");
		return false;
	}
	if (GetUp.Drag > 0.5 && GetUp.DragForceN <= 0.0)
	{
		OutError = TEXT("getup.drag needs drag_force_n above 0");
		return false;
	}
	if (GetUp.Roll > 0.5 && (GetUp.RollS <= 0.0 || GetUp.RollDoneDeg >= GetUp.RollSideDeg))
	{
		OutError = TEXT("getup.roll needs roll_s above 0 and roll_done_deg below roll_side_deg");
		return false;
	}
	if (GetUp.TurnFront > 0.5 && (GetUp.Roll <= 0.5 || GetUp.TurnGatherS <= 0.0 || GetUp.TurnPushS <= 0.0 || GetUp.TurnOverS <= 0.0))
	{
		OutError = TEXT("getup.turn_front needs getup.roll and turn_gather_s, turn_push_s and turn_over_s above 0");
		return false;
	}
	if (GetUp.HoldChainFullN <= 0.0 || (GetUp.HoldForceN > 0.0 && GetUp.HoldSlowFromN >= GetUp.HoldForceN))
	{
		OutError = TEXT("a hold of a led get-up needs getup.hold_chain_full_n above 0 and hold_slow_from_n below hold_force_n");
		return false;
	}
	if (GetUp.CarryYieldNs <= 0.0)
	{
		OutError = TEXT("getup.carry_yield_ns must be above 0: it is the impulse that takes all of the authority");
		return false;
	}

	// Iteration counts are whole numbers that fit the engine's per-body setting (one byte).
	const TPair<const TCHAR*, double> Iterations[] = {
		{ TEXT("position_iterations"), Solver.PositionIterations }, { TEXT("velocity_iterations"), Solver.VelocityIterations },
		{ TEXT("projection_iterations"), Solver.ProjectionIterations } };
	for (const TPair<const TCHAR*, double>& Entry : Iterations)
	{
		if (!CheckRange(Entry.Value, 255.0, TEXT("solver"), Entry.Key, OutError))
		{
			return false;
		}
		if (Entry.Value != FMath::RoundToDouble(Entry.Value))
		{
			OutError = FString::Printf(TEXT("solver.%s = %g must be a whole number"), Entry.Key, Entry.Value);
			return false;
		}
	}
	if (Solver.PositionIterations < 1.0)
	{
		OutError = TEXT("solver.position_iterations must be at least 1");
		return false;
	}

	// The surface. A combine mode is one of the engine's four, by its number.
	if (!CheckRange(Surface.Friction, 4.0, TEXT("surface"), TEXT("friction"), OutError) ||
		!CheckRange(Surface.FeetFriction, 4.0, TEXT("surface"), TEXT("feet_friction"), OutError) ||
		!CheckRange(Surface.Restitution, 1.0, TEXT("surface"), TEXT("restitution"), OutError) ||
		!CheckRange(Surface.FrictionCombine, 3.0, TEXT("surface"), TEXT("friction_combine"), OutError) ||
		!CheckRange(Surface.RestitutionCombine, 3.0, TEXT("surface"), TEXT("restitution_combine"), OutError))
	{
		return false;
	}
	if (Surface.FrictionCombine != FMath::RoundToDouble(Surface.FrictionCombine) ||
		Surface.RestitutionCombine != FMath::RoundToDouble(Surface.RestitutionCombine))
	{
		OutError = TEXT("surface.friction_combine and surface.restitution_combine must be whole numbers: 0 average, 1 the smaller, 2 the product, 3 the larger");
		return false;
	}

	// The face at rest: controls of its rig, 0 to 1; and the shares of its rig's wrinkle maps, 0 to 1.
	if (!CheckRange(Face.EyeLookUp, 1.0, TEXT("face"), TEXT("eye_look_up"), OutError) ||
		!CheckRange(Face.EyeWiden, 1.0, TEXT("face"), TEXT("eye_widen"), OutError) ||
		!CheckRange(Face.WrinkleMaps, 1.0, TEXT("face"), TEXT("wrinkle_maps"), OutError) ||
		!CheckRange(Face.WrinkleLids, 1.0, TEXT("face"), TEXT("wrinkle_lids"), OutError) ||
		!CheckRange(Face.WrinkleBrows, 1.0, TEXT("face"), TEXT("wrinkle_brows"), OutError) ||
		!CheckRange(Face.WrinkleCheeks, 1.0, TEXT("face"), TEXT("wrinkle_cheeks"), OutError) ||
		!CheckRange(Face.WrinkleMouth, 1.0, TEXT("face"), TEXT("wrinkle_mouth"), OutError) ||
		!CheckRange(Face.WrinkleNeck, 1.0, TEXT("face"), TEXT("wrinkle_neck"), OutError) ||
		!CheckRange(Face.LidClose, 1.0, TEXT("face"), TEXT("lid_close"), OutError) ||
		!CheckRange(Face.BlendS, 5.0, TEXT("face"), TEXT("blend_s"), OutError) ||
		!CheckRange(Face.Blink, 1.0, TEXT("face"), TEXT("blink"), OutError) ||
		!CheckRange(Face.BlinkMinS, 120.0, TEXT("face"), TEXT("blink_min_s"), OutError) ||
		!CheckRange(Face.BlinkMaxS, 120.0, TEXT("face"), TEXT("blink_max_s"), OutError) ||
		!CheckRange(Face.BlinkCloseS, 2.0, TEXT("face"), TEXT("blink_close_s"), OutError) ||
		!CheckRange(Face.BlinkHoldS, 2.0, TEXT("face"), TEXT("blink_hold_s"), OutError) ||
		!CheckRange(Face.BlinkOpenS, 2.0, TEXT("face"), TEXT("blink_open_s"), OutError) ||
		!CheckRange(Face.Gaze, 1.0, TEXT("face"), TEXT("gaze"), OutError) ||
		!CheckRange(Face.GazeSpeedDps, 2000.0, TEXT("face"), TEXT("gaze_speed_dps"), OutError) ||
		// The rig turns an eye 37.5 degrees toward the nose, 30 up and 40 down: the bounds stay inside what both eyes can do.
		!CheckRange(Face.GazeMaxYawDeg, 35.0, TEXT("face"), TEXT("gaze_max_yaw_deg"), OutError) ||
		!CheckRange(Face.GazeMaxPitchDeg, 28.0, TEXT("face"), TEXT("gaze_max_pitch_deg"), OutError) ||
		!CheckRange(Face.GazeViewerCm, 2000.0, TEXT("face"), TEXT("gaze_viewer_cm"), OutError) ||
		!CheckRange(Face.PupilAim, 1.0, TEXT("face"), TEXT("pupil_aim"), OutError) ||
		!CheckRange(Face.LidFollow, 1.0, TEXT("face"), TEXT("lid_follow"), OutError) ||
		!CheckRange(Face.LidFollowDeg, 30.0, TEXT("face"), TEXT("lid_follow_deg"), OutError) ||
		!CheckRange(Face.LidFollowUpper, 1.0, TEXT("face"), TEXT("lid_follow_upper"), OutError) ||
		!CheckRange(Face.LidFollowWidenL, 1.0, TEXT("face"), TEXT("lid_follow_widen_l"), OutError) ||
		!CheckRange(Face.LidFollowWidenR, 1.0, TEXT("face"), TEXT("lid_follow_widen_r"), OutError) ||
		!CheckRange(Face.LidFollowLowerL, 1.0, TEXT("face"), TEXT("lid_follow_lower_l"), OutError) ||
		!CheckRange(Face.LidFollowLowerR, 1.0, TEXT("face"), TEXT("lid_follow_lower_r"), OutError) ||
		!CheckRange(Face.Darts, 1.0, TEXT("face"), TEXT("darts"), OutError) ||
		!CheckRange(Face.DartMinS, 60.0, TEXT("face"), TEXT("dart_min_s"), OutError) ||
		!CheckRange(Face.DartMaxS, 60.0, TEXT("face"), TEXT("dart_max_s"), OutError) ||
		!CheckRange(Face.DartDeg, 10.0, TEXT("face"), TEXT("dart_deg"), OutError) ||
		!CheckRange(Face.React, 1.0, TEXT("face"), TEXT("react"), OutError) ||
		!CheckRange(Face.PainFromNs, 1000.0, TEXT("face"), TEXT("pain_from_ns"), OutError) ||
		!CheckRange(Face.PainFullNs, 1000.0, TEXT("face"), TEXT("pain_full_ns"), OutError) ||
		!CheckRange(Face.PainLeast, 1.0, TEXT("face"), TEXT("pain_least"), OutError) ||
		!CheckRange(Face.PainHoldS, 30.0, TEXT("face"), TEXT("pain_hold_s"), OutError) ||
		!CheckRange(Face.PainFadeS, 30.0, TEXT("face"), TEXT("pain_fade_s"), OutError) ||
		!CheckRange(Face.BlowShutS, 5.0, TEXT("face"), TEXT("blow_shut_s"), OutError) ||
		!CheckRange(Face.WinceS, 5.0, TEXT("face"), TEXT("wince_s"), OutError) ||
		!CheckRange(Face.Effort, 1.0, TEXT("face"), TEXT("effort"), OutError) ||
		!CheckRange(Face.Flush, 1.0, TEXT("face"), TEXT("flush"), OutError) ||
		!CheckRange(Face.FlushRed, 2.0, TEXT("face"), TEXT("flush_red"), OutError) ||
		!CheckRange(Face.FlushGreen, 2.0, TEXT("face"), TEXT("flush_green"), OutError) ||
		!CheckRange(Face.FlushBlue, 2.0, TEXT("face"), TEXT("flush_blue"), OutError) ||
		!CheckRange(Face.FlushRiseS, 60.0, TEXT("face"), TEXT("flush_rise_s"), OutError) ||
		!CheckRange(Face.FlushFallS, 300.0, TEXT("face"), TEXT("flush_fall_s"), OutError))
	{
		return false;
	}
	// A pause of nothing between blinks of nothing would never end the frame that asks for the lids.
	if (Face.BlinkMaxS < Face.BlinkMinS || Face.BlinkMinS + Face.BlinkCloseS + Face.BlinkHoldS + Face.BlinkOpenS < 0.05)
	{
		OutError = TEXT("face.blink_max_s must not be under face.blink_min_s, and a pause with a blink must take 0.05 s or more");
		return false;
	}
	if (Face.DartMaxS < Face.DartMinS || Face.DartMinS < 0.05)
	{
		OutError = TEXT("face.dart_max_s must not be under face.dart_min_s, and face.dart_min_s must be 0.05 s or more");
		return false;
	}
	if (Face.PainFullNs < Face.PainFromNs)
	{
		OutError = TEXT("face.pain_full_ns must not be under face.pain_from_ns");
		return false;
	}

	// Thresholds. A fall threshold of zero would have the body fall where it stands.
	if (!CheckRange(Thresholds.FlinchImpulseNs, 1000.0, TEXT("thresholds"), TEXT("flinch_impulse_ns"), OutError) ||
		!CheckRange(Thresholds.FlinchWindowS, 5.0, TEXT("thresholds"), TEXT("flinch_window_s"), OutError) ||
		!CheckRange(Thresholds.FallPelvisDropCm, 500.0, TEXT("thresholds"), TEXT("fall_pelvis_drop_cm"), OutError) ||
		!CheckRange(Thresholds.FallTiltDeg, 180.0, TEXT("thresholds"), TEXT("fall_tilt_deg"), OutError) ||
		!CheckRange(Thresholds.FallTiltByPose, 2.0, TEXT("thresholds"), TEXT("fall_tilt_by_pose"), OutError) ||
		!CheckRange(Thresholds.RestSpeedMps, 10.0, TEXT("thresholds"), TEXT("rest_speed_mps"), OutError) ||
		!CheckRange(Thresholds.RestAngularSpeedRadS, 100.0, TEXT("thresholds"), TEXT("rest_angular_speed_rads"), OutError) ||
		!CheckRange(Thresholds.RestTimeS, 60.0, TEXT("thresholds"), TEXT("rest_time_s"), OutError) ||
		!CheckRange(Thresholds.HeldTimeS, 60.0, TEXT("thresholds"), TEXT("held_time_s"), OutError) ||
		!CheckRange(Thresholds.HeldDescentCm, 100.0, TEXT("thresholds"), TEXT("held_descent_cm"), OutError) ||
		!CheckRange(Thresholds.ImpactLetGoS, 10.0, TEXT("thresholds"), TEXT("impact_let_go_s"), OutError) ||
		!CheckRange(Balance.FootContactMinN, 5000.0, TEXT("balance"), TEXT("foot_contact_min_n"), OutError) ||
		!CheckRange(Balance.SoleToleranceCm, 20.0, TEXT("balance"), TEXT("sole_tolerance_cm"), OutError) ||
		!CheckRange(Balance.RecoverableCm, 100.0, TEXT("balance"), TEXT("recoverable_cm"), OutError) ||
		!CheckRange(Balance.StepReachCm, 300.0, TEXT("balance"), TEXT("step_reach_cm"), OutError) ||
		!CheckRange(Balance.StepTimeS, 2.0, TEXT("balance"), TEXT("step_time_s"), OutError) ||
		!CheckRange(Balance.DecisionS, 2.0, TEXT("balance"), TEXT("decision_s"), OutError) ||
		!CheckRange(Balance.AnchorFollowS, 10.0, TEXT("balance"), TEXT("anchor_follow_s"), OutError) ||
		!CheckRange(Balance.ReplantAirS, 2.0, TEXT("balance"), TEXT("replant_air_s"), OutError) ||
		!CheckRange(Balance.LiftGraceS, 2.0, TEXT("balance"), TEXT("lift_grace_s"), OutError) ||
		!CheckRange(Balance.AnkleGain, 20.0, TEXT("balance"), TEXT("ankle_gain"), OutError) ||
		!CheckRange(Balance.AnkleIntegralS, 60.0, TEXT("balance"), TEXT("ankle_integral_s"), OutError) ||
		!CheckRange(Balance.AnkleIntegralMaxCm, 30.0, TEXT("balance"), TEXT("ankle_integral_max_cm"), OutError) ||
		!CheckRange(Balance.AnkleMaxDeg, 30.0, TEXT("balance"), TEXT("ankle_max_deg"), OutError) ||
		!CheckRange(Balance.HipDegPerCm, 10.0, TEXT("balance"), TEXT("hip_deg_per_cm"), OutError) ||
		!CheckRange(Balance.HipMaxDeg, 60.0, TEXT("balance"), TEXT("hip_max_deg"), OutError) ||
		!CheckRange(Balance.UprightShare, 2.0, TEXT("balance"), TEXT("upright_share"), OutError) ||
		!CheckRange(Balance.UprightMaxDeg, 60.0, TEXT("balance"), TEXT("upright_max_deg"), OutError) ||
		!CheckRange(Balance.UprightDampingS, 1.0, TEXT("balance"), TEXT("upright_damping_s"), OutError) ||
		!CheckRange(Balance.FollowWaitTiltDegPerS, 1000.0, TEXT("balance"), TEXT("follow_wait_tilt_deg_per_s"), OutError) ||
		!CheckRange(Balance.LeanHipsLevel, 1.0, TEXT("balance"), TEXT("lean_hips_level"), OutError) ||
		!CheckRange(Balance.CaptureSpinPerS, 20.0, TEXT("balance"), TEXT("capture_spin_per_s"), OutError) ||
		!CheckRange(Balance.CaptureSpinFlip, 1.0, TEXT("balance"), TEXT("capture_spin_flip"), OutError) ||
		!CheckRange(Balance.QuickFollowAfterNeeded, 1.0, TEXT("balance"), TEXT("quick_follow_after_needed"), OutError) ||
		!CheckRange(Balance.SwingCounterDegPerCm, 2.0, TEXT("balance"), TEXT("swing_counter_deg_per_cm"), OutError) ||
		!CheckRange(Balance.SwingCounterMaxDeg, 60.0, TEXT("balance"), TEXT("swing_counter_max_deg"), OutError) ||
		!CheckRange(Balance.LiftByCom, 1.0, TEXT("balance"), TEXT("lift_by_com"), OutError) ||
		!CheckRange(Balance.LiftComInsideCm, 10.0, TEXT("balance"), TEXT("lift_com_inside_cm"), OutError) ||
		!CheckRange(Balance.ShiftComGain, 3.0, TEXT("balance"), TEXT("shift_com_gain"), OutError) ||
		!CheckRange(Balance.ShiftComMaxCm, 30.0, TEXT("balance"), TEXT("shift_com_max_cm"), OutError) ||
		!CheckRange(Balance.AskedStepCarry, 1.0, TEXT("balance"), TEXT("asked_step_carry"), OutError) ||
		!CheckRange(Balance.AskedStepStanceFollow, 1.0, TEXT("balance"), TEXT("asked_step_stance_follow"), OutError) ||
		!CheckRange(Balance.ClipLeadScale, 1.0, TEXT("balance"), TEXT("clip_lead_scale"), OutError) ||
		!CheckRange(Balance.ClipLeadVertical, 1.0, TEXT("balance"), TEXT("clip_lead_vertical"), OutError) ||
		!CheckRange(Balance.ClipLeadAnchorS, 2.0, TEXT("balance"), TEXT("clip_lead_anchor_s"), OutError) ||
		!CheckRange(Balance.ClipLeadPlantMps, 5.0, TEXT("balance"), TEXT("clip_lead_plant_mps"), OutError) ||
		!CheckRange(Balance.ClipLeadFeetHeld, 1.0, TEXT("balance"), TEXT("clip_lead_feet_held"), OutError) ||
		!CheckRange(Balance.ClipLeadLayByStance, 1.0, TEXT("balance"), TEXT("clip_lead_lay_by_stance"), OutError) ||
		!CheckRange(Balance.ClipLeadUnloadShare, 1.0, TEXT("balance"), TEXT("clip_lead_unload_share"), OutError) ||
		!CheckRange(Balance.ClipLeadShiftCmPerS, 200.0, TEXT("balance"), TEXT("clip_lead_shift_cm_per_s"), OutError) ||
		!CheckRange(Balance.ClipLeadShiftMaxCm, 30.0, TEXT("balance"), TEXT("clip_lead_shift_max_cm"), OutError) ||
		!CheckRange(Balance.ClipLeadWaitMaxS, 3.0, TEXT("balance"), TEXT("clip_lead_wait_max_s"), OutError) ||
		!CheckRange(Balance.ClipLeadUnloadFirst, 1.0, TEXT("balance"), TEXT("clip_lead_unload_first"), OutError) ||
		!CheckRange(Balance.ClipLeadFootIk, 1.0, TEXT("balance"), TEXT("clip_lead_foot_ik"), OutError) ||
		!CheckRange(Balance.ClipLeadSwingLiftCm, 20.0, TEXT("balance"), TEXT("clip_lead_swing_lift_cm"), OutError) ||
		!CheckRange(Balance.ClipLeadFootIkBlendS, 1.0, TEXT("balance"), TEXT("clip_lead_foot_ik_blend_s"), OutError) ||
		!CheckRange(Balance.ClipLeadFeetOwn, 1.0, TEXT("balance"), TEXT("clip_lead_feet_own"), OutError) ||
		!CheckRange(Balance.ClipLeadStartBlendS, 2.0, TEXT("balance"), TEXT("clip_lead_start_blend_s"), OutError) ||
		!CheckRange(Balance.ClipLeadCrossS, 2.0, TEXT("balance"), TEXT("clip_lead_cross_s"), OutError) ||
		!CheckRange(Balance.ClipLeadEndBend, 1.0, TEXT("balance"), TEXT("clip_lead_end_bend"), OutError) ||
		!CheckRange(Balance.ClipLeadTouchMps, 5.0, TEXT("balance"), TEXT("clip_lead_touch_mps"), OutError) ||
		!CheckRange(Balance.ClipLeadTrunkUpright, 1.0, TEXT("balance"), TEXT("clip_lead_trunk_upright"), OutError) ||
		!CheckRange(Balance.ClipLeadAssistOff, 1.0, TEXT("balance"), TEXT("clip_lead_assist_off"), OutError) ||
		!CheckRange(Balance.ClipLeadYield, 1.0, TEXT("balance"), TEXT("clip_lead_yield"), OutError) ||
		!CheckRange(Balance.ClipLeadDropNs, 500.0, TEXT("balance"), TEXT("clip_lead_drop_ns"), OutError) ||
		!CheckRange(Balance.LeadTripNs, 500.0, TEXT("balance"), TEXT("lead_trip_ns"), OutError) ||
		!CheckRange(Balance.ClipLeadLayFacing, 1.0, TEXT("balance"), TEXT("clip_lead_lay_facing"), OutError) ||
		!CheckRange(Balance.ClipLeadLayPelvis, 1.0, TEXT("balance"), TEXT("clip_lead_lay_pelvis"), OutError) ||
		!CheckRange(Balance.ClipLeadLegsOwn, 1.0, TEXT("balance"), TEXT("clip_lead_legs_own"), OutError) ||
		!CheckRange(Balance.ClipStumble, 1.0, TEXT("balance"), TEXT("clip_stumble"), OutError) ||
		!CheckRange(Balance.ClipLeadDropReadyS, 5.0, TEXT("balance"), TEXT("clip_lead_drop_ready_s"), OutError) ||
		!CheckRange(Balance.ClipLeadDropCalmS, 5.0, TEXT("balance"), TEXT("clip_lead_drop_calm_s"), OutError) ||
		!CheckRange(Balance.ClipLeadDropNeededS, 10.0, TEXT("balance"), TEXT("clip_lead_drop_needed_s"), OutError) ||
		!CheckRange(Balance.ClipLeadFinish, 1.0, TEXT("balance"), TEXT("clip_lead_finish"), OutError) ||
		!CheckRange(Balance.ClipLeadFinishFullNs, 1000.0, TEXT("balance"), TEXT("clip_lead_finish_full_ns"), OutError) ||
		!CheckRange(Balance.ClipLeadFinishMaxS, 3.0, TEXT("balance"), TEXT("clip_lead_finish_max_s"), OutError) ||
		!CheckRange(Balance.ClipLeadFinishToStop, 1.0, TEXT("balance"), TEXT("clip_lead_finish_to_stop"), OutError) ||
		!CheckRange(Balance.ClipLeadDropRegroupWaitS, 5.0, TEXT("balance"), TEXT("clip_lead_drop_regroup_wait_s"), OutError) ||
		!CheckRange(Balance.ClipLeadDropRegroupMaxCm, 100.0, TEXT("balance"), TEXT("clip_lead_drop_regroup_max_cm"), OutError) ||
		!CheckRange(Balance.ClipStumbleAfterS, 2.0, TEXT("balance"), TEXT("clip_stumble_after_s"), OutError) ||
		!CheckRange(Balance.ClipStumbleMinMps, 20.0, TEXT("balance"), TEXT("clip_stumble_min_mps"), OutError) ||
		!CheckRange(Balance.ClipStumbleConeDeg, 180.0, TEXT("balance"), TEXT("clip_stumble_cone_deg"), OutError) ||
		!CheckRange(Balance.ClipStumbleLed, 1.0, TEXT("balance"), TEXT("clip_stumble_led"), OutError) ||
		!CheckRange(Balance.ClipStumbleLedYieldNs, 1000.0, TEXT("balance"), TEXT("clip_stumble_led_yield_ns"), OutError) ||
		!CheckRange(Balance.ClipStumbleLedBackS, 10.0, TEXT("balance"), TEXT("clip_stumble_led_back_s"), OutError) ||
		!CheckRange(Balance.ClipStumbleLedFreeS, 5.0, TEXT("balance"), TEXT("clip_stumble_led_free_s"), OutError) ||
		!CheckRange(Balance.ClipStumbleLedMaxNs, 10000.0, TEXT("balance"), TEXT("clip_stumble_led_max_ns"), OutError) ||
		!CheckRange(Balance.ClipStumbleLedFallDeg, 180.0, TEXT("balance"), TEXT("clip_stumble_led_fall_deg"), OutError) ||
		!CheckRange(Balance.PullWalk, 1.0, TEXT("balance"), TEXT("pull_walk"), OutError) ||
		!CheckRange(Balance.PullWalkFromN, 2000.0, TEXT("balance"), TEXT("pull_walk_from_n"), OutError) ||
		!CheckRange(Balance.PullWalkWaitS, 5.0, TEXT("balance"), TEXT("pull_walk_wait_s"), OutError) ||
		!CheckRange(Balance.PullWalkMinMps, 10.0, TEXT("balance"), TEXT("pull_walk_min_mps"), OutError) ||
		!CheckRange(Balance.PullWalkLevelDeg, 90.0, TEXT("balance"), TEXT("pull_walk_level_deg"), OutError) ||
		!CheckRange(Balance.PullWalkHitEnds, 1.0, TEXT("balance"), TEXT("pull_walk_hit_ends"), OutError) ||
		!CheckRange(Balance.PullWalkEarlyReleaseS, 5.0, TEXT("balance"), TEXT("pull_walk_early_release_s"), OutError) ||
		!CheckRange(Balance.PullWalkHeldYield, 1.0, TEXT("balance"), TEXT("pull_walk_held_yield"), OutError) ||
		!CheckRange(Balance.PullWalkStopMps, 10.0, TEXT("balance"), TEXT("pull_walk_stop_mps"), OutError) ||
		!CheckRange(Balance.PullWalkStopN, 2000.0, TEXT("balance"), TEXT("pull_walk_stop_n"), OutError) ||
		!CheckRange(Balance.PullWalkStopS, 5.0, TEXT("balance"), TEXT("pull_walk_stop_s"), OutError) ||
		!CheckRange(Balance.PullWalkRateMin, 4.0, TEXT("balance"), TEXT("pull_walk_rate_min"), OutError) ||
		!CheckRange(Balance.PullWalkRateMax, 4.0, TEXT("balance"), TEXT("pull_walk_rate_max"), OutError) ||
		!CheckRange(Balance.PullWalkTautN, 2000.0, TEXT("balance"), TEXT("pull_walk_taut_n"), OutError) ||
		!CheckRange(Balance.PullWalkFullN, 2000.0, TEXT("balance"), TEXT("pull_walk_full_n"), OutError) ||
		!CheckRange(Balance.PullWalkCatchUp, 2.0, TEXT("balance"), TEXT("pull_walk_catch_up"), OutError) ||
		!CheckRange(Balance.PullWalkConeDeg, 180.0, TEXT("balance"), TEXT("pull_walk_cone_deg"), OutError) ||
		!CheckRange(Balance.PullWalkTurn, 1.0, TEXT("balance"), TEXT("pull_walk_turn"), OutError) ||
		!CheckRange(Balance.PullWalkTurnFirstShare, 1.0, TEXT("balance"), TEXT("pull_walk_turn_first_share"), OutError) ||
		!CheckRange(Balance.PullWalkTurnS, 5.0, TEXT("balance"), TEXT("pull_walk_turn_s"), OutError) ||
		!CheckRange(Balance.PullWalkTurnPassedCm, 200.0, TEXT("balance"), TEXT("pull_walk_turn_passed_cm"), OutError) ||
		!CheckRange(Balance.PullWalkTurnStopPastCm, 200.0, TEXT("balance"), TEXT("pull_walk_turn_stop_past_cm"), OutError) ||
		!CheckRange(Balance.PullWalkTurnStop, 1.0, TEXT("balance"), TEXT("pull_walk_turn_stop"), OutError) ||
		!CheckRange(Balance.PullWalkTurnFadeS, 5.0, TEXT("balance"), TEXT("pull_walk_turn_fade_s"), OutError) ||
		!CheckRange(Balance.OwnLeadCarryNPerMPerKg, 100000.0, TEXT("balance"), TEXT("own_lead_carry_n_per_m_per_kg"), OutError) ||
		!CheckRange(Balance.OwnLeadCarryNmPerRadPerKg, 10000.0, TEXT("balance"), TEXT("own_lead_carry_nm_per_rad_per_kg"), OutError) ||
		!CheckRange(Balance.OwnLeadCarryDampingS, 2.0, TEXT("balance"), TEXT("own_lead_carry_damping_s"), OutError) ||
		!CheckRange(Balance.OwnLeadCarryMaxWeights, 100.0, TEXT("balance"), TEXT("own_lead_carry_max_weights"), OutError) ||
		!CheckRange(Balance.OwnLeadCarryMaxUpWeights, 100.0, TEXT("balance"), TEXT("own_lead_carry_max_up_weights"), OutError) ||
		!CheckRange(Balance.OwnLeadCarryMaxNmPerKg, 10000.0, TEXT("balance"), TEXT("own_lead_carry_max_nm_per_kg"), OutError) ||
		!CheckRange(Balance.OwnLeadScale, 1.0, TEXT("balance"), TEXT("own_lead_scale"), OutError) ||
		!CheckRange(Balance.OwnLeadLayByStance, 1.0, TEXT("balance"), TEXT("own_lead_lay_by_stance"), OutError) ||
		!CheckRange(Balance.OwnLeadFeetOwn, 1.0, TEXT("balance"), TEXT("own_lead_feet_own"), OutError) ||
		!CheckRange(Balance.OwnLeadStartBlendS, 5.0, TEXT("balance"), TEXT("own_lead_start_blend_s"), OutError) ||
		!CheckRange(Balance.OwnLeadUnloadShare, 1.0, TEXT("balance"), TEXT("own_lead_unload_share"), OutError) ||
		!CheckRange(Balance.OwnLeadUnloadFirst, 1.0, TEXT("balance"), TEXT("own_lead_unload_first"), OutError) ||
		!CheckRange(Balance.OwnLeadLayPelvis, 1.0, TEXT("balance"), TEXT("own_lead_lay_pelvis"), OutError) ||
		!CheckRange(Balance.OwnLeadLegsOwn, 1.0, TEXT("balance"), TEXT("own_lead_legs_own"), OutError) ||
		!CheckRange(Balance.OwnLeadTrunkUpright, 1.0, TEXT("balance"), TEXT("own_lead_trunk_upright"), OutError) ||
		!CheckRange(Balance.OwnLeadLegsVelocityShare, 1.0, TEXT("balance"), TEXT("own_lead_legs_velocity_share"), OutError) ||
		!CheckRange(Balance.ClipStumbleLeftFromS, 30.0, TEXT("balance"), TEXT("clip_stumble_left_from_s"), OutError) ||
		!CheckRange(Balance.ClipStumbleLeftLeaveS, 30.0, TEXT("balance"), TEXT("clip_stumble_left_leave_s"), OutError) ||
		!CheckRange(Balance.ClipStumbleLeftStopFromS, 30.0, TEXT("balance"), TEXT("clip_stumble_left_stop_from_s"), OutError) ||
		!CheckRange(Balance.ClipStumbleRightFromS, 30.0, TEXT("balance"), TEXT("clip_stumble_right_from_s"), OutError) ||
		!CheckRange(Balance.ClipStumbleRightLeaveS, 30.0, TEXT("balance"), TEXT("clip_stumble_right_leave_s"), OutError) ||
		!CheckRange(Balance.ClipStumbleRightStopFromS, 30.0, TEXT("balance"), TEXT("clip_stumble_right_stop_from_s"), OutError) ||
		!CheckRange(Balance.ResponseS, 2.0, TEXT("balance"), TEXT("response_s"), OutError) ||
		!CheckRange(Balance.LeanMaxCm, 50.0, TEXT("balance"), TEXT("lean_max_cm"), OutError) ||
		!CheckRange(Balance.RecoverS, 10.0, TEXT("balance"), TEXT("recover_s"), OutError) ||
		!CheckRange(Balance.RecoverSpeedMps, 5.0, TEXT("balance"), TEXT("recover_speed_mps"), OutError) ||
		!CheckRange(Balance.RestStepS, 10.0, TEXT("balance"), TEXT("rest_step_s"), OutError) ||
		!CheckRange(Balance.StepMarginCm, 50.0, TEXT("balance"), TEXT("step_margin_cm"), OutError) ||
		!CheckRange(Balance.StepMarginGoalCm, 50.0, TEXT("balance"), TEXT("step_margin_goal_cm"), OutError) ||
		!CheckRange(Balance.StepLiftCm, 50.0, TEXT("balance"), TEXT("step_lift_cm"), OutError) ||
		!CheckRange(Balance.StepPressCm, 20.0, TEXT("balance"), TEXT("step_press_cm"), OutError) ||
		!CheckRange(Balance.StepSettleS, 2.0, TEXT("balance"), TEXT("step_settle_s"), OutError) ||
		!CheckRange(Balance.StepOverShare, 1.0, TEXT("balance"), TEXT("step_over_share"), OutError) ||
		!CheckRange(Balance.StepDescentShare, 1.0, TEXT("balance"), TEXT("step_descent_share"), OutError) ||
		!CheckRange(Balance.SwingStiffnessScale, 10.0, TEXT("balance"), TEXT("swing_stiffness_scale"), OutError) ||
		!CheckRange(Balance.SwingDampingScale, 10.0, TEXT("balance"), TEXT("swing_damping_scale"), OutError) ||
		!CheckRange(Balance.SwingPoseVelocityShare, 1.0, TEXT("balance"), TEXT("swing_pose_velocity_share"), OutError) ||
		!CheckRange(Balance.StepWidthMinCm, 100.0, TEXT("balance"), TEXT("step_width_min_cm"), OutError) ||
		!CheckRange(Balance.CrossOffsetCm, 100.0, TEXT("balance"), TEXT("cross_offset_cm"), OutError) ||
		!CheckRange(Balance.StepEaseS, 2.0, TEXT("balance"), TEXT("step_ease_s"), OutError) ||
		!CheckRange(Balance.StepEaseTiltDegPerS, 10000.0, TEXT("balance"), TEXT("step_ease_tilt_deg_per_s"), OutError) ||
		!CheckRange(Balance.ReaimMaxCmPerS, 100000.0, TEXT("balance"), TEXT("reaim_max_cm_per_s"), OutError) ||
		!CheckRange(Balance.LiftSmooth, 1.0, TEXT("balance"), TEXT("lift_smooth"), OutError) ||
		!CheckRange(Balance.SettleSmooth, 1.0, TEXT("balance"), TEXT("settle_smooth"), OutError) ||
		!CheckRange(Balance.ReleaseSmooth, 1.0, TEXT("balance"), TEXT("release_smooth"), OutError) ||
		!CheckRange(Balance.LandEaseS, 2.0, TEXT("balance"), TEXT("land_ease_s"), OutError) ||
		!CheckRange(Balance.FallEaseS, 2.0, TEXT("balance"), TEXT("fall_ease_s"), OutError) ||
		!CheckRange(Balance.StanceFollow, 1.0, TEXT("balance"), TEXT("stance_follow"), OutError) ||
		!CheckRange(Balance.LegExtensionMax, 1.0, TEXT("balance"), TEXT("leg_extension_max"), OutError) ||
		!CheckRange(Balance.StepShiftShare, 1.0, TEXT("balance"), TEXT("step_shift_share"), OutError) ||
		!CheckRange(Balance.StepShiftReadyCm, 50.0, TEXT("balance"), TEXT("step_shift_ready_cm"), OutError) ||
		!CheckRange(Balance.StepShiftS, 2.0, TEXT("balance"), TEXT("step_shift_s"), OutError) ||
		!CheckRange(Balance.StepShiftMaxS, 5.0, TEXT("balance"), TEXT("step_shift_max_s"), OutError) ||
		!CheckRange(Balance.StepAskedTimeS, 2.0, TEXT("balance"), TEXT("step_asked_time_s"), OutError) ||
		!CheckRange(Balance.AnchorRoomShare, 1.0, TEXT("balance"), TEXT("anchor_room_share"), OutError) ||
		!CheckRange(Balance.GlideLoadedSoles, 1.0, TEXT("balance"), TEXT("glide_loaded_soles"), OutError) ||
		!CheckRange(Balance.LowerS, 2.0, TEXT("balance"), TEXT("lower_s"), OutError) ||
		!CheckRange(Balance.LowerMaxCm, 60.0, TEXT("balance"), TEXT("lower_max_cm"), OutError) ||
		!CheckRange(Balance.CrossPastCm, 300.0, TEXT("balance"), TEXT("cross_past_cm"), OutError) ||
		!CheckRange(Balance.StaggerDampingS, 2.0, TEXT("balance"), TEXT("stagger_damping_s"), OutError) ||
		!CheckRange(Balance.RegroupWaitS, 10.0, TEXT("balance"), TEXT("regroup_wait_s"), OutError) ||
		!CheckRange(Balance.RegroupToleranceCm, 100.0, TEXT("balance"), TEXT("regroup_tolerance_cm"), OutError) ||
		!CheckRange(Balance.ChosenStep, 1.0, TEXT("balance"), TEXT("chosen_step"), OutError) ||
		!CheckRange(Balance.ChosenStepFromNs, 1000.0, TEXT("balance"), TEXT("chosen_step_from_ns"), OutError) ||
		!CheckRange(Balance.ChosenStepHeadFromNs, 1000.0, TEXT("balance"), TEXT("chosen_step_head_from_ns"), OutError) ||
		!CheckRange(Balance.ChosenStepAbove, 1.0, TEXT("balance"), TEXT("chosen_step_above"), OutError) ||
		!CheckRange(Balance.ChosenStepCmPerNs, 10.0, TEXT("balance"), TEXT("chosen_step_cm_per_ns"), OutError) ||
		!CheckRange(Balance.ChosenStepMinCm, 100.0, TEXT("balance"), TEXT("chosen_step_min_cm"), OutError) ||
		!CheckRange(Balance.ChosenStepShiftMaxS, 2.0, TEXT("balance"), TEXT("chosen_step_shift_max_s"), OutError) ||
		!CheckRange(Balance.ChosenStepWaitS, 2.0, TEXT("balance"), TEXT("chosen_step_wait_s"), OutError) ||
		!CheckRange(Balance.ChosenStepCarry, 2.0, TEXT("balance"), TEXT("chosen_step_carry"), OutError) ||
		!CheckRange(Balance.ChosenStepBrake, 1.0, TEXT("balance"), TEXT("chosen_step_brake"), OutError) ||
		!CheckRange(Balance.ChosenStepHold, 1.0, TEXT("balance"), TEXT("chosen_step_hold"), OutError) ||
		!CheckRange(Balance.FollowQuickCatch, 1.0, TEXT("balance"), TEXT("follow_quick_catch"), OutError) ||
		!CheckRange(Balance.FollowQuickCarriedMps, 5.0, TEXT("balance"), TEXT("follow_quick_carried_mps"), OutError) ||
		!CheckRange(Balance.FollowQuickWidthCm, 50.0, TEXT("balance"), TEXT("follow_quick_width_cm"), OutError) ||
		!CheckRange(Balance.FollowQuickForeAftCm, 100.0, TEXT("balance"), TEXT("follow_quick_fore_aft_cm"), OutError) ||
		!CheckRange(Balance.FollowShiftMinS, 2.0, TEXT("balance"), TEXT("follow_shift_min_s"), OutError) ||
		!CheckRange(Balance.ChosenStepAgain, 1.0, TEXT("balance"), TEXT("chosen_step_again"), OutError) ||
		!CheckRange(Balance.LedFromN, 5000.0, TEXT("balance"), TEXT("led_from_n"), OutError) ||
		!CheckRange(Balance.LedWaitS, 3.0, TEXT("balance"), TEXT("led_wait_s"), OutError) ||
		!CheckRange(Balance.LedStepCm, 100.0, TEXT("balance"), TEXT("led_step_cm"), OutError) ||
		!CheckRange(Balance.LedLeanShare, 1.0, TEXT("balance"), TEXT("led_lean_share"), OutError) ||
		!CheckRange(Balance.LegAnatomicHinge, 1.0, TEXT("balance"), TEXT("leg_anatomic_hinge"), OutError) ||
		!CheckRange(Balance.ArmTwistHold, 3.0, TEXT("balance"), TEXT("arm_twist_hold"), OutError) ||
		!CheckRange(Balance.SettleFollowS, 5.0, TEXT("balance"), TEXT("settle_follow_s"), OutError) ||
		!CheckRange(Balance.ChosenStepHoldBackS, 3.0, TEXT("balance"), TEXT("chosen_step_hold_back_s"), OutError) ||
		!CheckRange(Balance.ChosenStepPush, 1.0, TEXT("balance"), TEXT("chosen_step_push"), OutError) ||
		!CheckRange(Balance.FollowQuickS, 2.0, TEXT("balance"), TEXT("follow_quick_s"), OutError) ||
		!CheckRange(Balance.FollowQuickMarginCm, 100.0, TEXT("balance"), TEXT("follow_quick_margin_cm"), OutError) ||
		!CheckRange(Balance.FollowTimeS, 2.0, TEXT("balance"), TEXT("follow_time_s"), OutError) ||
		!CheckRange(Balance.StraightStepFoot, 2.0, TEXT("balance"), TEXT("straight_step_foot"), OutError) ||
		!CheckRange(Balance.FollowStep, 1.0, TEXT("balance"), TEXT("follow_step"), OutError) ||
		!CheckRange(Balance.FollowWaitS, 10.0, TEXT("balance"), TEXT("follow_wait_s"), OutError) ||
		!CheckRange(Balance.FollowShiftGainPerS, 20.0, TEXT("balance"), TEXT("follow_shift_gain_per_s"), OutError) ||
		!CheckRange(Balance.RegroupAlways, 1.0, TEXT("balance"), TEXT("regroup_always"), OutError) ||
		!CheckRange(Balance.RegroupHeldN, 10000.0, TEXT("balance"), TEXT("regroup_held_n"), OutError) ||
		!CheckRange(Balance.LegStep, 1.0, TEXT("balance"), TEXT("leg_step"), OutError) ||
		!CheckRange(Balance.LegStepFromNs, 1000.0, TEXT("balance"), TEXT("leg_step_from_ns"), OutError) ||
		!CheckRange(Balance.RegroupMaxSteps, 10.0, TEXT("balance"), TEXT("regroup_max_steps"), OutError) ||
		!CheckRange(Balance.RegroupInsideShare, 0.5, TEXT("balance"), TEXT("regroup_inside_share"), OutError) ||
		!CheckRange(Balance.RegroupLeadGain, 10.0, TEXT("balance"), TEXT("regroup_lead_gain"), OutError) ||
		!CheckRange(Balance.RegroupShiftGainPerS, 20.0, TEXT("balance"), TEXT("regroup_shift_gain_per_s"), OutError) ||
		!CheckRange(Balance.RegroupLeadMaxCm, 100.0, TEXT("balance"), TEXT("regroup_lead_max_cm"), OutError) ||
		!CheckRange(Balance.RegroupMarginCm, 50.0, TEXT("balance"), TEXT("regroup_margin_cm"), OutError) ||
		!CheckRange(Balance.RegroupShiftMaxS, 10.0, TEXT("balance"), TEXT("regroup_shift_max_s"), OutError) ||
		!CheckRange(Balance.ArmDeadCm, 100.0, TEXT("balance"), TEXT("arm_dead_cm"), OutError) ||
		!CheckRange(Balance.ArmFullCm, 300.0, TEXT("balance"), TEXT("arm_full_cm"), OutError) ||
		!CheckRange(Balance.ArmResponseS, 2.0, TEXT("balance"), TEXT("arm_response_s"), OutError) ||
		!CheckRange(Reactions.PressureS, 5.0, TEXT("reactions"), TEXT("pressure_s"), OutError) ||
		!CheckRange(Reactions.HeldPushS, 5.0, TEXT("reactions"), TEXT("held_push_s"), OutError) ||
		!CheckRange(Reactions.ThingSupport, 1.0, TEXT("reactions"), TEXT("thing_support"), OutError) ||
		!CheckRange(Reactions.HoldFelt, 1.0, TEXT("reactions"), TEXT("hold_felt"), OutError) ||
		!CheckRange(Reactions.ThingSupportMaxUpMps, 100.0, TEXT("reactions"), TEXT("thing_support_max_up_mps"), OutError) ||
		!CheckRange(Reactions.HitBySpeed, 1.0, TEXT("reactions"), TEXT("hit_by_speed"), OutError) ||
		!CheckRange(Reactions.HitNoneMps, 20.0, TEXT("reactions"), TEXT("hit_none_mps"), OutError) ||
		!CheckRange(Reactions.HitFullMps, 20.0, TEXT("reactions"), TEXT("hit_full_mps"), OutError) ||
		!CheckRange(Reactions.HitSeenMarginCm, 500.0, TEXT("reactions"), TEXT("hit_seen_margin_cm"), OutError) ||
		!CheckRange(Reactions.FlinchWeakening, 1.0, TEXT("reactions"), TEXT("flinch_weakening"), OutError) ||
		!CheckRange(Reactions.FlinchRecoveryS, 10.0, TEXT("reactions"), TEXT("flinch_recovery_s"), OutError))
	{
		return false;
	}
	for (const FSandboxFingerPose* Hand : { &Poses.Fingers.Rest, &Poses.Fingers.Fist, &Poses.Fingers.Splayed, &Poses.Fingers.Flat })
	{
		for (const double Angle : { Hand->CurlDeg[0], Hand->CurlDeg[1], Hand->CurlDeg[2], Hand->CurlDeg[3], Hand->CurlDeg[4], Hand->SpreadDeg })
		{
			if (!FMath::IsFinite(Angle) || FMath::Abs(Angle) > 360.0)
			{
				OutError = FString::Printf(TEXT("poses.fingers: %g degrees is outside -360..360"), Angle);
				return false;
			}
		}
	}
	if (!CheckRange(Poses.BlendS, 10.0, TEXT("poses"), TEXT("blend_s"), OutError) ||
		!CheckRange(Poses.Fingers.Weight, 1.0, TEXT("poses.fingers"), TEXT("weight"), OutError) ||
		!CheckRange(Poses.Fingers.BlendS, 10.0, TEXT("poses.fingers"), TEXT("blend_s"), OutError) ||
		!CheckRange(Poses.FallBlendS, 10.0, TEXT("poses"), TEXT("fall_blend_s"), OutError) ||
		!CheckRange(Poses.IdleWeight, 5.0, TEXT("poses.idle"), TEXT("weight"), OutError) ||
		!CheckRange(Poses.IdleSwayWeight, 5.0, TEXT("poses.idle"), TEXT("sway_weight"), OutError) ||
		!CheckRange(Poses.IdleRateWander, 0.9, TEXT("poses.idle"), TEXT("rate_wander"), OutError) ||
		!CheckRange(Poses.IdleWanderAS, 600.0, TEXT("poses.idle"), TEXT("wander_a_s"), OutError) ||
		!CheckRange(Poses.IdleWanderBS, 600.0, TEXT("poses.idle"), TEXT("wander_b_s"), OutError))
	{
		return false;
	}
	const TPair<const TCHAR*, const FSandboxPose*> PoseList[] = { { TEXT("stance"), &Poses.Stance }, { TEXT("flinch"), &Poses.Flinch }, { TEXT("double_over"), &Poses.DoubleOver },
		{ TEXT("fall_back"), &Poses.FallBack }, { TEXT("fall_knockout"), &Poses.FallKnockout }, { TEXT("fall_forward"), &Poses.FallForward }, { TEXT("fall_side"), &Poses.FallSide },
		{ TEXT("balance_back"), &Poses.BalanceBack }, { TEXT("balance_forward"), &Poses.BalanceForward }, { TEXT("balance_side"), &Poses.BalanceSide },
		{ TEXT("roll_to_back"), &Poses.RollToBack }, { TEXT("roll_to_front"), &Poses.RollToFront },
		{ TEXT("roll_front_support"), &Poses.RollFrontSupport }, { TEXT("roll_back_support"), &Poses.RollBackSupport },
		{ TEXT("turn_gather"), &Poses.TurnGather }, { TEXT("turn_push"), &Poses.TurnPush }, { TEXT("turn_over"), &Poses.TurnOver },
		{ TEXT("turn_settle"), &Poses.TurnSettle },
		{ TEXT("fall_curl"), &Poses.FallCurl }, { TEXT("fall_sit"), &Poses.FallSit }, { TEXT("fall_turn"), &Poses.FallTurn }, { TEXT("fall_crouch"), &Poses.FallCrouch },
		{ TEXT("protect_head"), &Poses.ProtectHead }, { TEXT("protect_trunk"), &Poses.ProtectTrunk }, { TEXT("protect_groin"), &Poses.ProtectGroin },
		{ TEXT("protect_leg"), &Poses.ProtectLeg }, { TEXT("breath"), &Poses.Breath }, { TEXT("breath_front"), &Poses.BreathFront }, { TEXT("breath_sit"), &Poses.BreathSit },
		{ TEXT("breath_stand"), &Poses.BreathStand }, { TEXT("stoop"), &Poses.Stoop }, { TEXT("hurt_thigh"), &Poses.HurtThigh }, { TEXT("lie_back"), &Poses.LieBack },
		{ TEXT("arm_pull"), &Poses.ArmPull }, { TEXT("fall_step_back"), &Poses.FallStepBack }, { TEXT("fall_step_forward"), &Poses.FallStepForward }, { TEXT("fall_step_side"), &Poses.FallStepSide } };
	for (const TPair<const TCHAR*, const FSandboxPose*>& Entry : PoseList)
	{
		for (int32 Index = 0; Index < SandboxPoseJointCount; ++Index)
		{
			const FSandboxPoseAngles& Angles = Entry.Value->Joints[Index];
			for (const double Angle : { Angles.Swing1Deg, Angles.Swing2Deg, Angles.TwistDeg })
			{
				if (!FMath::IsFinite(Angle) || FMath::Abs(Angle) > 180.0)
				{
					OutError = FString::Printf(TEXT("poses.%s.%s: %g degrees is outside -180..180"), Entry.Key, SandboxPoseJoints[Index], Angle);
					return false;
				}
			}
		}
	}
	if (!CheckRange(Reactions.FlinchPoseFullNs, 1000.0, TEXT("reactions"), TEXT("flinch_pose_full_ns"), OutError) ||
		!CheckRange(Reactions.FlinchGiveDeg, 90.0, TEXT("reactions"), TEXT("flinch_give_deg"), OutError) ||
		!CheckRange(Reactions.ReflexDelayS, 30.0, TEXT("reactions"), TEXT("reflex_delay_s"), OutError) ||
		!CheckRange(Reactions.KneeGive, 1.0, TEXT("reactions"), TEXT("knee_give"), OutError) ||
		!CheckRange(Reactions.LyingFlinch, 1.0, TEXT("reactions"), TEXT("lying_flinch"), OutError) ||
		!CheckRange(Reactions.RisingFlinch, 1.0, TEXT("reactions"), TEXT("rising_flinch"), OutError) ||
		!CheckRange(Reactions.KneeGiveFromNs, 1000.0, TEXT("reactions"), TEXT("knee_give_from_ns"), OutError) ||
		!CheckRange(Reactions.KneeGiveFullNs, 1000.0, TEXT("reactions"), TEXT("knee_give_full_ns"), OutError) ||
		!CheckRange(Reactions.KneeGiveReachCm, 100.0, TEXT("reactions"), TEXT("knee_give_reach_cm"), OutError) ||
		!CheckRange(Reactions.KneeGiveS, 10.0, TEXT("reactions"), TEXT("knee_give_s"), OutError) ||
		!CheckRange(Reactions.KneeGiveWeakening, 1.0, TEXT("reactions"), TEXT("knee_give_weakening"), OutError) ||
		!CheckRange(Reactions.KneeGiveHip, 1.0, TEXT("reactions"), TEXT("knee_give_hip"), OutError) ||
		!CheckRange(Reactions.KneeGiveBendDeg, 90.0, TEXT("reactions"), TEXT("knee_give_bend_deg"), OutError) ||
		!CheckRange(Reactions.KneeFellFromNs, 1000.0, TEXT("reactions"), TEXT("knee_fell_from_ns"), OutError) ||
		!CheckRange(Reactions.SweepFellFromNs, 1000.0, TEXT("reactions"), TEXT("sweep_fell_from_ns"), OutError) ||
		!CheckRange(Reactions.SweepLoadShare, 1.0, TEXT("reactions"), TEXT("sweep_load_share"), OutError) ||
		!CheckRange(Reactions.SweepFellFromMps, 50.0, TEXT("reactions"), TEXT("sweep_fell_from_mps"), OutError) ||
		!CheckRange(Reactions.KnockdownHeadFromMps, 50.0, TEXT("reactions"), TEXT("knockdown_head_from_mps"), OutError) ||
		!CheckRange(Reactions.SharpFromMps, 50.0, TEXT("reactions"), TEXT("sharp_from_mps"), OutError) ||
		!CheckRange(Reactions.SharpFullMps, 50.0, TEXT("reactions"), TEXT("sharp_full_mps"), OutError) ||
		!CheckRange(Reactions.SharpNs, 200.0, TEXT("reactions"), TEXT("sharp_ns"), OutError) ||
		!CheckRange(Reactions.SharpHeadThingNs, 200.0, TEXT("reactions"), TEXT("sharp_head_thing_ns"), OutError) ||
		!CheckRange(Reactions.SharpHeadFromMps, 50.0, TEXT("reactions"), TEXT("sharp_head_from_mps"), OutError) ||
		!CheckRange(Reactions.SharpHeadFullMps, 50.0, TEXT("reactions"), TEXT("sharp_head_full_mps"), OutError) ||
		!CheckRange(Reactions.SharpLegThingNs, 200.0, TEXT("reactions"), TEXT("sharp_leg_thing_ns"), OutError) ||
		!CheckRange(Reactions.SharpLegFromMps, 50.0, TEXT("reactions"), TEXT("sharp_leg_from_mps"), OutError) ||
		!CheckRange(Reactions.SharpLegFullMps, 50.0, TEXT("reactions"), TEXT("sharp_leg_full_mps"), OutError) ||
		!CheckRange(Reactions.SharpTrunkThingNs, 200.0, TEXT("reactions"), TEXT("sharp_trunk_thing_ns"), OutError) ||
		!CheckRange(Reactions.SharpArmThingNs, 200.0, TEXT("reactions"), TEXT("sharp_arm_thing_ns"), OutError) ||
		!CheckRange(Reactions.SharpTrunkLightNs, 200.0, TEXT("reactions"), TEXT("sharp_trunk_light_ns"), OutError) ||
		!CheckRange(Reactions.SharpArmFromMps, 50.0, TEXT("reactions"), TEXT("sharp_arm_from_mps"), OutError) ||
		!CheckRange(Reactions.SharpArmFullMps, 50.0, TEXT("reactions"), TEXT("sharp_arm_full_mps"), OutError) ||
		!CheckRange(Reactions.FellBySpeedMinKg, 100.0, TEXT("reactions"), TEXT("fell_by_speed_min_kg"), OutError) ||
		!CheckRange(Reactions.FellBySpeedDrivenShare, 10.0, TEXT("reactions"), TEXT("fell_by_speed_driven_share"), OutError) ||
		!CheckRange(Reactions.KnockdownHeadSpeedHandsOnly, 1.0, TEXT("reactions"), TEXT("knockdown_head_speed_hands_only"), OutError) ||
		!CheckRange(Reactions.HeadSteadyDamping, 20.0, TEXT("reactions"), TEXT("head_steady_damping"), OutError) ||
		!CheckRange(Reactions.HeadSteadyAfterHitS, 10.0, TEXT("reactions"), TEXT("head_steady_after_hit_s"), OutError) ||
		!CheckRange(Reactions.SecondBlowWithinS, 10.0, TEXT("reactions"), TEXT("second_blow_within_s"), OutError))
	{
		return false;
	}
	if (Behaviour.PalmArmStrength < 1.0)
	{
		OutError = TEXT("behaviour.palm_arm_strength must be 1 or more: it is how many times stronger the arm that lays its palm is");
		return false;
	}
	{
		// The elbows' ways of the back of the head and of a covered head: finite, within 10, and not all three 0 (a way of no length
		// leaves the elbow and the bend's pole undefined).
		const double Ways[2][3] = { { Behaviour.PalmBehindElbowOut, Behaviour.PalmBehindElbowUp, Behaviour.PalmBehindElbowFore },
			{ Behaviour.PalmHeadElbowOut, Behaviour.PalmHeadElbowUp, Behaviour.PalmHeadElbowFore } };
		for (int32 Way = 0; Way < 2; ++Way)
		{
			const bool bFinite = FMath::IsFinite(Ways[Way][0]) && FMath::IsFinite(Ways[Way][1]) && FMath::IsFinite(Ways[Way][2]) &&
				FMath::Abs(Ways[Way][0]) <= 10.0 && FMath::Abs(Ways[Way][1]) <= 10.0 && FMath::Abs(Ways[Way][2]) <= 10.0;
			if (!bFinite || FVector(Ways[Way][0], Ways[Way][1], Ways[Way][2]).IsNearlyZero())
			{
				OutError = Way == 0 ? TEXT("behaviour.palm_behind_elbow_out, _up and _fore must be finite, within -10..10 and not all 0")
					: TEXT("behaviour.palm_head_elbow_out, _up and _fore must be finite, within -10..10 and not all 0");
				return false;
			}
		}
	}
	if (Behaviour.PalmSeekCmPerS > 0.0 && Behaviour.PalmPressMinN >= Behaviour.PalmPressMaxN)
	{
		OutError = TEXT("behaviour.palm_press_min_n must be below palm_press_max_n while palm_seek_cm_per_s is above 0");
		return false;
	}
	if (Reactions.KneeGive > 0.5 && (Reactions.KneeGiveFullNs <= 0.0 || Reactions.KneeGiveS <= 0.0))
	{
		OutError = TEXT("reactions: with knee_give on, knee_give_full_ns and knee_give_s must be above 0");
		return false;
	}
	if (Reactions.FlinchPoseFullNs <= 0.0)
	{
		OutError = TEXT("reactions.flinch_pose_full_ns must be above 0");
		return false;
	}
	if (Reactions.DoubleOverNs < 0.0 || Reactions.DoubleOverS < 0.0 || Reactions.DoubleOverInS <= 0.0 || Reactions.DoubleOverOutS <= 0.0)
	{
		OutError = TEXT("reactions: double_over_ns and double_over_s must not be negative, double_over_in_s and double_over_out_s must be above 0");
		return false;
	}
	if (Reactions.KnockdownHeadNs < 0.0)
	{
		OutError = TEXT("reactions.knockdown_head_ns must not be negative");
		return false;
	}
	if (Reactions.DoubleOverFrom >= Reactions.DoubleOverTo)
	{
		OutError = TEXT("reactions.double_over_from must be below reactions.double_over_to");
		return false;
	}
	if (Thresholds.FallPelvisDropCm <= 0.0 || Thresholds.FallTiltDeg <= 0.0)
	{
		OutError = TEXT("thresholds: fall_pelvis_drop_cm and fall_tilt_deg must be above 0");
		return false;
	}
	if (Balance.StepReachCm <= Balance.RecoverableCm)
	{
		OutError = TEXT("balance.step_reach_cm must be larger than balance.recoverable_cm");
		return false;
	}

	const FName RigBones[] = { Rig.Pelvis, Rig.Chest, Rig.Head, Rig.FootLeft, Rig.FootRight };
	for (const FName Bone : RigBones)
	{
		if (Bone.IsNone())
		{
			OutError = TEXT("rig: every assist bone must be named");
			return false;
		}
	}
	return true;
}

ESandboxMuscleGroup FSandboxBodyTuning::GroupOfBone(FName ChildBone)
{
	const FString Name = ChildBone.ToString().ToLower();
	const auto StartsWithAny = [&Name](std::initializer_list<const TCHAR*> Prefixes)
	{
		for (const TCHAR* Prefix : Prefixes)
		{
			if (Name.StartsWith(Prefix))
			{
				return true;
			}
		}
		return false;
	};

	if (StartsWithAny({ TEXT("neck"), TEXT("head") }))
	{
		return ESandboxMuscleGroup::Neck;
	}
	// The collarbones belong to the trunk: the shoulder girdle is held by the muscles of the back, whatever the arm
	// does. (With the arms' soft muscles each collarbone sagged 10 degrees under its arm and laid the arm against the body.)
	if (StartsWithAny({ TEXT("upperarm"), TEXT("lowerarm"), TEXT("hand") }))
	{
		return ESandboxMuscleGroup::Arms;
	}
	if (StartsWithAny({ TEXT("ball") }))
	{
		return ESandboxMuscleGroup::Toes;
	}
	if (StartsWithAny({ TEXT("thigh"), TEXT("calf"), TEXT("foot") }))
	{
		return ESandboxMuscleGroup::Legs;
	}
	return ESandboxMuscleGroup::Spine;
}

const TCHAR* FSandboxBodyTuning::StateName(ESandboxBodyState State)
{
	switch (State)
	{
	case ESandboxBodyState::Flinch: return TEXT("flinch");
	case ESandboxBodyState::Stagger: return TEXT("stagger");
	case ESandboxBodyState::Falling: return TEXT("falling");
	case ESandboxBodyState::Lying: return TEXT("lying");
	case ESandboxBodyState::GetUp: return TEXT("get_up");
	default: return TEXT("standing");
	}
}

const TCHAR* FSandboxBodyTuning::GroupName(ESandboxMuscleGroup Group)
{
	switch (Group)
	{
	case ESandboxMuscleGroup::Neck: return TEXT("neck");
	case ESandboxMuscleGroup::Arms: return TEXT("arms");
	case ESandboxMuscleGroup::Legs: return TEXT("legs");
	case ESandboxMuscleGroup::Toes: return TEXT("toes");
	default: return TEXT("spine");
	}
}
