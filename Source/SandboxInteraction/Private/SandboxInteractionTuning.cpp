#include "SandboxInteractionTuning.h"

#include "SandboxParamStore.h"

namespace
{
	const FName HandKind(TEXT("hand"));
	const FName FootKind(TEXT("foot"));
	const FName BodyKind(TEXT("body"));

	/** How a value's range is read: Min <= Value <= Max (From), Min < Value <= Max (Above), or a switch, 0 or 1. */
	enum class ERange : uint8 { From, Above, Switch };

	/**
	 * AQ-24 (decision 549): every tunable number of the player's side, once, in the order the store lists them: its name in the files,
	 * its field, and its range. The bounds catch a slipped decimal point, not physics; why a bound is where it is stays in the field's
	 * comment (SandboxInteractionTuning.h). A new value is a line here, a field there and a value in the files.
	 */
#define SANDBOX_INTERACTION_VALUES(X) \
	X(TEXT("effectors.hand.mass_kg"), Hand.MassKg, 0.0, 50.0, Above) \
	X(TEXT("effectors.hand.radius_cm"), Hand.RadiusCm, 0.5, 30.0, From) \
	X(TEXT("effectors.hand.stiffness_n_per_m"), Hand.StiffnessNPerM, 0.0, 200000.0, Above) \
	X(TEXT("effectors.hand.damping_s"), Hand.DampingS, 0.0, 2.0, From) \
	X(TEXT("effectors.hand.max_force_n"), Hand.MaxForceN, 0.0, 10000.0, Above) \
	X(TEXT("effectors.hand.angular_stiffness_nm_per_rad"), Hand.AngularStiffnessNmPerRad, 0.0, 20000.0, From) \
	X(TEXT("effectors.hand.angular_damping_s"), Hand.AngularDampingS, 0.0, 2.0, From) \
	X(TEXT("effectors.hand.max_torque_nm"), Hand.MaxTorqueNm, 0.0, 5000.0, Above) \
	X(TEXT("effectors.hand.snap_distance_cm"), Hand.SnapDistanceCm, 0.0, 5000.0, Above) \
	X(TEXT("effectors.hand.offset_thumb_cm"), Hand.OffsetThumbCm, -30.0, 30.0, From) \
	X(TEXT("effectors.hand.offset_palm_cm"), Hand.OffsetPalmCm, -30.0, 30.0, From) \
	X(TEXT("effectors.hand.offset_knuckles_cm"), Hand.OffsetKnucklesCm, -30.0, 30.0, From) \
	X(TEXT("effectors.hand.grip_pitch_deg"), Hand.GripPitchDeg, -180.0, 180.0, From) \
	X(TEXT("effectors.hand.grip_yaw_deg"), Hand.GripYawDeg, -180.0, 180.0, From) \
	X(TEXT("effectors.hand.grip_roll_deg"), Hand.GripRollDeg, -180.0, 180.0, From) \
	X(TEXT("effectors.hand.fist_grip"), Hand.FistGrip, 0.1, 0.9, From) \
	X(TEXT("effectors.hand.fist_grip_slack"), Hand.FistGripSlack, 0.0, 0.1, From) \
	X(TEXT("effectors.hand.palm_length_cm"), Hand.PalmLengthCm, 1.0, 40.0, From) \
	X(TEXT("effectors.hand.palm_width_cm"), Hand.PalmWidthCm, 1.0, 30.0, From) \
	X(TEXT("effectors.hand.palm_thickness_cm"), Hand.PalmThicknessCm, 0.5, 20.0, From) \
	X(TEXT("effectors.hand.palm_forward_cm"), Hand.PalmForwardCm, -20.0, 20.0, From) \
	X(TEXT("effectors.hand.palm_collides"), Hand.PalmCollides, 0.0, 1.0, Switch) \
	X(TEXT("effectors.hand.one_body"), Hand.OneBody, 0.0, 1.0, Switch) \
	X(TEXT("effectors.hand.palm_mass_kg"), Hand.PalmMassKg, 0.0, 50.0, Above) \
	X(TEXT("effectors.hand.grab"), Hand.Grab, 0.0, 1.0, Switch) \
	X(TEXT("effectors.hand.grab_reach_cm"), Hand.GrabReachCm, 0.0, 50.0, From) \
	X(TEXT("effectors.hand.grab_slip_cm"), Hand.GrabSlipCm, 0.0, 500.0, From) \
	X(TEXT("effectors.hand.grab_slip_s"), Hand.GrabSlipS, 0.0, 10.0, From) \
	X(TEXT("effectors.hand.grab_max_force_n"), Hand.GrabMaxForceN, 0.0, 100000.0, From) \
	X(TEXT("effectors.hand.grab_overload_s"), Hand.GrabOverloadS, 0.0, 10.0, From) \
	X(TEXT("effectors.hand.grab_clear_cm"), Hand.GrabClearCm, 0.0, 1.5, From) \
	X(TEXT("effectors.hand.grab_hold_nm_per_rad"), Hand.GrabHoldNmPerRad, 0.0, 20000.0, From) \
	X(TEXT("effectors.hand.grab_hold_damping_s"), Hand.GrabHoldDampingS, 0.0, 2.0, From) \
	X(TEXT("effectors.hand.grab_hold_max_torque_nm"), Hand.GrabHoldMaxTorqueNm, 0.0, 5000.0, Above) \
	X(TEXT("effectors.hand.grab_handle_cm"), Hand.GrabHandleCm, 0.0, 100.0, From) \
	X(TEXT("effectors.hand.grab_draw_s"), Hand.GrabDrawS, 0.0, 5.0, From) \
	X(TEXT("effectors.hand.grab_handle_grip"), Hand.GrabHandleGrip, 0.0, 1.0, From) \
	X(TEXT("effectors.hand.grab_grip_back_cm"), Hand.GrabGripBackCm, -10.0, 10.0, From) \
	X(TEXT("effectors.hand.grab_grip_palm_cm"), Hand.GrabGripPalmCm, -10.0, 10.0, From) \
	X(TEXT("effectors.hand.grab_grip_tilt_deg"), Hand.GrabGripTiltDeg, -60.0, 60.0, From) \
	X(TEXT("effectors.hand.grab_grip_fit"), Hand.GrabGripFit, 0.0, 3.0, From) \
	X(TEXT("effectors.hand.grab_line_sense"), Hand.GrabLineSense, 0.0, 1.0, From) \
	X(TEXT("effectors.hand.grab_grip_skin_cm"), Hand.GrabGripSkinCm, 0.0, 6.0, From) \
	X(TEXT("effectors.hand.grab_grip_base_deg"), Hand.GrabGripBaseDeg, 0.0, 100.0, From) \
	X(TEXT("effectors.hand.grab_grip_palm_clear_cm"), Hand.GrabGripPalmClearCm, -0.5, 2.0, From) \
	X(TEXT("effectors.hand.grab_grip_press_cm"), Hand.GrabGripPressCm, 0.0, 0.8, From) \
	X(TEXT("effectors.hand.grab_grip_thumb_out_deg"), Hand.GrabGripThumbOutDeg, -90.0, 90.0, From) \
	X(TEXT("effectors.hand.mesh_wrap_skin_cm"), Hand.MeshWrapSkinCm, 0.0, 2.0, From) \
	X(TEXT("effectors.hand.grab_grip_middle_deg"), Hand.GrabGripMiddleDeg, 0.0, 120.0, From) \
	X(TEXT("effectors.hand.strike_force_n"), Hand.StrikeForceN, 0.0, 10000.0, From) \
	X(TEXT("effectors.hand.strike_stiffness_n_per_m"), Hand.StrikeStiffnessNPerM, 0.0, 100000.0, From) \
	X(TEXT("effectors.hand.strike_through_cm"), Hand.StrikeThroughCm, 0.0, 100.0, From) \
	X(TEXT("effectors.hand.strike_return_cm"), Hand.StrikeReturnCm, 0.0, 100.0, From) \
	X(TEXT("effectors.hand.strike_held"), Hand.StrikeHeld, 0.0, 1.0, From) \
	X(TEXT("effectors.hand.strike_hold_scale"), Hand.StrikeHoldScale, 1.0, 50.0, From) \
	X(TEXT("effectors.hand.strike_held_full_speed_mps"), Hand.StrikeHeldFullSpeedMps, 0.0, 100.0, From) \
	X(TEXT("effectors.hand.spin_target"), Hand.SpinTarget, 0.0, 1.0, From) \
	X(TEXT("effectors.hand.held_turn_rad_s"), Hand.HeldTurnRadS, 0.0, 200.0, From) \
	X(TEXT("effectors.hand.held_turn_max_torque_nm"), Hand.HeldTurnMaxTorqueNm, 0.0, 1000.0, From) \
	X(TEXT("effectors.hand.held_turn_max_kg"), Hand.HeldTurnMaxKg, 0.0, 100.0, From) \
	X(TEXT("effectors.hand.strike_s"), Hand.StrikeS, 0.0, 2.0, From) \
	X(TEXT("effectors.hand.strike_speed_mps"), Hand.StrikeSpeedMps, 0.0, 30.0, From) \
	X(TEXT("effectors.hand.strike_full_speed_mps"), Hand.StrikeFullSpeedMps, 0.0, 30.0, From) \
	X(TEXT("effectors.hand.mesh"), Hand.Mesh, 0.0, 2.0, From) \
	X(TEXT("effectors.hand.mesh_wrist_back_cm"), Hand.MeshWristBackCm, -20.0, 20.0, From) \
	X(TEXT("effectors.hand.mesh_palm_cm"), Hand.MeshPalmCm, -10.0, 10.0, From) \
	X(TEXT("effectors.hand.mesh_open_base_deg"), Hand.MeshOpenBaseDeg, -45.0, 110.0, From) \
	X(TEXT("effectors.hand.mesh_open_middle_deg"), Hand.MeshOpenMiddleDeg, -45.0, 110.0, From) \
	X(TEXT("effectors.hand.mesh_open_tip_deg"), Hand.MeshOpenTipDeg, -45.0, 110.0, From) \
	X(TEXT("effectors.hand.mesh_fist_base_deg"), Hand.MeshFistBaseDeg, -45.0, 110.0, From) \
	X(TEXT("effectors.hand.mesh_fist_middle_deg"), Hand.MeshFistMiddleDeg, -45.0, 110.0, From) \
	X(TEXT("effectors.hand.mesh_fist_tip_deg"), Hand.MeshFistTipDeg, -45.0, 110.0, From) \
	X(TEXT("effectors.hand.mesh_thumb_open_deg"), Hand.MeshThumbOpenDeg, -45.0, 110.0, From) \
	X(TEXT("effectors.hand.mesh_thumb_fist_deg"), Hand.MeshThumbFistDeg, -45.0, 110.0, From) \
	X(TEXT("effectors.hand.mesh_thumb_across_deg"), Hand.MeshThumbAcrossDeg, -45.0, 110.0, From) \
	X(TEXT("effectors.hand.mesh_close_s"), Hand.MeshCloseS, 0.0, 2.0, From) \
	X(TEXT("effectors.hand.mesh_wrap"), Hand.MeshWrap, 0.0, 1.0, From) \
	X(TEXT("effectors.hand.mesh_wrap_finger_cm"), Hand.MeshWrapFingerCm, 0.1, 3.0, From) \
	X(TEXT("effectors.hand.mesh_wrap_joints"), Hand.MeshWrapJoints, 0.0, 1.0, From) \
	X(TEXT("effectors.hand.mesh_together"), Hand.MeshTogether, 0.0, 1.5, From) \
	X(TEXT("effectors.hand.mesh_fit"), Hand.MeshFit, 0.0, 1.0, From) \
	X(TEXT("effectors.hand.mesh_fit_skin_cm"), Hand.MeshFitSkinCm, 0.0, 3.0, From) \
	X(TEXT("effectors.foot.mass_kg"), Foot.MassKg, 0.0, 50.0, Above) \
	X(TEXT("effectors.foot.radius_cm"), Foot.RadiusCm, 0.5, 30.0, From) \
	X(TEXT("effectors.foot.stiffness_n_per_m"), Foot.StiffnessNPerM, 0.0, 200000.0, Above) \
	X(TEXT("effectors.foot.damping_s"), Foot.DampingS, 0.0, 2.0, From) \
	X(TEXT("effectors.foot.max_force_n"), Foot.MaxForceN, 0.0, 10000.0, Above) \
	X(TEXT("effectors.foot.angular_stiffness_nm_per_rad"), Foot.AngularStiffnessNmPerRad, 0.0, 5000.0, From) \
	X(TEXT("effectors.foot.angular_damping_s"), Foot.AngularDampingS, 0.0, 2.0, From) \
	X(TEXT("effectors.foot.max_torque_nm"), Foot.MaxTorqueNm, 0.0, 5000.0, Above) \
	X(TEXT("effectors.foot.snap_distance_cm"), Foot.SnapDistanceCm, 0.0, 5000.0, Above) \
	X(TEXT("effectors.body.mass_kg"), Body.MassKg, 0.0, 300.0, Above) \
	X(TEXT("effectors.body.radius_cm"), Body.RadiusCm, 5.0, 60.0, From) \
	X(TEXT("effectors.body.stiffness_n_per_m"), Body.StiffnessNPerM, 0.0, 200000.0, Above) \
	X(TEXT("effectors.body.damping_s"), Body.DampingS, 0.0, 2.0, From) \
	X(TEXT("effectors.body.max_force_n"), Body.MaxForceN, 0.0, 10000.0, Above) \
	X(TEXT("effectors.body.angular_stiffness_nm_per_rad"), Body.AngularStiffnessNmPerRad, 0.0, 50000.0, From) \
	X(TEXT("effectors.body.angular_damping_s"), Body.AngularDampingS, 0.0, 2.0, From) \
	X(TEXT("effectors.body.max_torque_nm"), Body.MaxTorqueNm, 0.0, 50000.0, Above) \
	X(TEXT("effectors.body.snap_distance_cm"), Body.SnapDistanceCm, 0.0, 5000.0, Above) \
	X(TEXT("effectors.body.half_height_cm"), Body.HalfHeightCm, 0.0, 120.0, From) \
	X(TEXT("tools.hands.rest_forward_cm"), Tools.HandRestForwardCm, 0.0, 200.0, From) \
	X(TEXT("tools.hands.rest_side_cm"), Tools.HandRestSideCm, 0.0, 200.0, From) \
	X(TEXT("tools.hands.rest_down_cm"), Tools.HandRestDownCm, 0.0, 200.0, From) \
	X(TEXT("tools.hands.reach_cm"), Tools.HandReachCm, 0.0, 300.0, Above) \
	X(TEXT("tools.hands.reach_speed_mps"), Tools.HandReachSpeedMps, 0.0, 30.0, Above) \
	X(TEXT("tools.hands.through_cm"), Tools.HandThroughCm, 0.0, 100.0, From) \
	X(TEXT("tools.hands.open_reach_speed_mps"), Tools.HandOpenReachSpeedMps, 0.0, 30.0, Above) \
	X(TEXT("tools.slap.side_cm"), Tools.SlapSideCm, 0.0, 150.0, From) \
	X(TEXT("tools.slap.through_cm"), Tools.SlapThroughCm, 0.0, 100.0, From) \
	X(TEXT("tools.slap.speed_mps"), Tools.SlapSpeedMps, 0.0, 30.0, Above) \
	X(TEXT("tools.slap.windup_speed_mps"), Tools.SlapWindupSpeedMps, 0.0, 30.0, Above) \
	X(TEXT("tools.slap.depth_cm"), Tools.SlapDepthCm, 0.0, 50.0, From) \
	X(TEXT("tools.kick.rest_forward_cm"), Tools.KickRestForwardCm, -200.0, 200.0, From) \
	X(TEXT("tools.kick.rest_right_cm"), Tools.KickRestRightCm, -200.0, 200.0, From) \
	X(TEXT("tools.kick.rest_down_cm"), Tools.KickRestDownCm, 0.0, 300.0, From) \
	X(TEXT("tools.kick.speed_mps"), Tools.KickSpeedMps, 0.0, 30.0, Above) \
	X(TEXT("tools.kick.through_cm"), Tools.KickThroughCm, 0.0, 200.0, From) \
	X(TEXT("tools.kick.chamber_cm"), Tools.KickChamberCm, 0.0, 200.0, From) \
	X(TEXT("tools.kick.reach_cm"), Tools.KickReachCm, 0.0, 500.0, Above) \
	X(TEXT("tools.kick.rest_force_n"), Tools.KickRestForceN, 0.0, 10000.0, Above) \
	X(TEXT("tools.kick.settle_s"), Tools.KickSettleS, 0.0, 5.0, From) \
	X(TEXT("tools.impulse.impulse_ns"), Tools.ImpulseNs, 0.0, 1000.0, Above) \
	X(TEXT("tools.impulse.wheel_factor"), Tools.ImpulseWheelFactor, 1.0, 10.0, Above) \
	X(TEXT("tools.drag.stiffness_n_per_m"), Tools.Drag.StiffnessNPerM, 0.0, 200000.0, Above) \
	X(TEXT("tools.drag.damping_s"), Tools.Drag.DampingS, 0.0, 2.0, From) \
	X(TEXT("tools.drag.max_force_n"), Tools.Drag.MaxForceN, 0.0, 10000.0, Above) \
	X(TEXT("tools.wheel_distance_factor"), Tools.WheelDistanceFactor, 1.0, 10.0, Above) \
	X(TEXT("tools.camera.speed_mps"), Tools.CameraSpeedMps, 0.0, 100.0, Above) \
	X(TEXT("tools.camera.fast_factor"), Tools.CameraFastFactor, 1.0, 100.0, From) \
	X(TEXT("tools.camera.look_deg_per_count"), Tools.CameraLookDegPerCount, 0.0, 10.0, Above) \
	X(TEXT("tools.time.slow_motion_divisor"), Tools.SlowMotionDivisor, 2.0, 64.0, From) \
	X(TEXT("tools.headset.stand_distance_cm"), Tools.HeadsetStandDistanceCm, 0.0, 500.0, From) \
	X(TEXT("tools.headset.hands_height_cm"), Tools.HeadsetHandsHeightCm, 0.0, 250.0, From) \
	X(TEXT("tools.headset.max_hand_speed_mps"), Tools.HeadsetMaxHandSpeedMps, 1.0, 200.0, From) \
	X(TEXT("tools.headset.catch_up_speed_mps"), Tools.HeadsetCatchUpSpeedMps, 0.0, 50.0, Above) \
	X(TEXT("tools.headset.estimated_follow_s"), Tools.HeadsetEstimatedFollowS, 0.0, 10.0, From) \
	X(TEXT("tools.headset.runtime_velocity_share"), Tools.HeadsetRuntimeVelocityShare, 0.0, 1.0, From) \
	X(TEXT("tools.headset.new_take_hold_s"), Tools.HeadsetNewTakeHoldS, 0.0, 10.0, From) \
	X(TEXT("tools.headset.new_take_raise_cm"), Tools.HeadsetNewTakeRaiseCm, -100.0, 100.0, From) \
	X(TEXT("tools.headset.haptic_full_n"), Tools.HeadsetHapticFullN, 0.0, 10000.0, Above) \
	X(TEXT("tools.headset.take_buzz_s"), Tools.HeadsetTakeBuzzS, 0.0, 5.0, From) \
	X(TEXT("tools.headset.take_buzz_strength"), Tools.HeadsetTakeBuzzStrength, 0.0, 1.0, From) \
	X(TEXT("tools.headset.take_fade_s"), Tools.HeadsetTakeFadeS, 0.0, 3.0, From) \
	X(TEXT("tools.headset.command_buzz_s"), Tools.HeadsetCommandBuzzS, 0.0, 5.0, From) \
	X(TEXT("tools.headset.command_buzz_strength"), Tools.HeadsetCommandBuzzStrength, 0.0, 1.0, From) \
	X(TEXT("tools.headset.refused_buzz_gap_s"), Tools.HeadsetRefusedBuzzGapS, 0.0, 2.0, From) \
	X(TEXT("tools.props.surface"), Tools.PropsSurface, 0.0, 1.0, Switch) \
	X(TEXT("tools.headset.kick"), Tools.HeadsetKick, 0.0, 1.0, From) \
	X(TEXT("tools.headset.kick_rest_forward_cm"), Tools.HeadsetKickRestForwardCm, -50.0, 50.0, From) \
	X(TEXT("tools.headset.solver_in_step"), Tools.HeadsetSolverInStep, 0.0, 1.0, From) \
	X(TEXT("tools.headset.real_time_step"), Tools.HeadsetRealTimeStep, 0.0, 1.0, Switch) \
	X(TEXT("tools.headset.xr_actions"), Tools.HeadsetXrActions, 0.0, 1.0, Switch) \
	X(TEXT("tools.headset.move_speed_mps"), Tools.HeadsetMoveSpeedMps, 0.0, 10.0, From) \
	X(TEXT("tools.headset.move_dead_zone"), Tools.HeadsetMoveDeadZone, 0.0, 0.9, From) \
	X(TEXT("tools.headset.move_ease_s"), Tools.HeadsetMoveEaseS, 0.0, 5.0, From) \
	X(TEXT("tools.headset.snap_turn_deg"), Tools.HeadsetSnapTurnDeg, 0.0, 180.0, From) \
	X(TEXT("tools.headset.snap_press"), Tools.HeadsetSnapPress, 0.0, 1.0, Above) \
	X(TEXT("tools.headset.snap_release"), Tools.HeadsetSnapRelease, 0.0, 1.0, From) \
	X(TEXT("tools.headset.vignette"), Tools.HeadsetVignette, 0.0, 1.0, From) \
	X(TEXT("tools.headset.head_fade_cm"), Tools.HeadsetHeadFadeCm, 0.0, 50.0, From) \
	X(TEXT("tools.headset.body_lean_cm"), Tools.HeadsetBodyLeanCm, 0.0, 100.0, From) \
	X(TEXT("tools.headset.body_follow_speed_mps"), Tools.HeadsetBodyFollowSpeedMps, 0.0, 20.0, Above) \
	X(TEXT("tools.headset.body_floor_gap_cm"), Tools.HeadsetBodyFloorGapCm, 0.0, 50.0, From) \
	X(TEXT("tools.headset.body_blocked_n"), Tools.HeadsetBodyBlockedN, 0.0, 10000.0, From) \
	X(TEXT("tools.headset.body_stopped_n"), Tools.HeadsetBodyStoppedN, 0.0, 10000.0, From)

	/** Calls Visitor(name, value) for every tunable number. TuningType is the tuning, const or not. */
	template <typename TuningType, typename VisitorType>
	void VisitValues(TuningType& Tuning, VisitorType&& Visitor)
	{
#define SANDBOX_VISIT_VALUE(Name, Field, Min, Max, Range) Visitor(FString(Name), Tuning.Field);
		SANDBOX_INTERACTION_VALUES(SANDBOX_VISIT_VALUE)
#undef SANDBOX_VISIT_VALUE
	}

	/** A value within its range (a switch: 0 or 1). */
	bool CheckRange(const TCHAR* Name, double Value, double Min, double Max, ERange Range, FString& OutError)
	{
		if (Range == ERange::Switch)
		{
			if (Value == 0.0 || Value == 1.0)
			{
				return true;
			}
			OutError = FString::Printf(TEXT("%s = %g must be 0 or 1"), Name, Value);
			return false;
		}
		const bool bAboveMin = Range == ERange::Above;
		if (FMath::IsFinite(Value) && Value <= Max && (bAboveMin ? Value > Min : Value >= Min))
		{
			return true;
		}
		OutError = FString::Printf(TEXT("%s = %g is outside %s%g..%g"), Name, Value, bAboveMin ? TEXT("above ") : TEXT(""), Min, Max);
		return false;
	}
}

void FSandboxInteractionTuning::ListValues(TArray<TPair<FString, double>>& OutValues) const
{
	OutValues.Reset();
	VisitValues(*this, [&OutValues](const FString& Key, const double& Value) { OutValues.Emplace(Key, Value); });
}

bool FSandboxInteractionTuning::HasSameValues(const FSandboxInteractionTuning& Other) const
{
	TArray<TPair<FString, double>> Mine, Theirs;
	ListValues(Mine);
	Other.ListValues(Theirs);
	return Mine == Theirs;
}

const FSandboxEffectorTuning* FSandboxInteractionTuning::Effector(FName Kind) const
{
	return Kind == HandKind ? &Hand : Kind == FootKind ? &Foot : Kind == BodyKind ? &Body : nullptr;
}

void FSandboxInteractionTuning::DeclareParams(FSandboxParamStore& Params)
{
	FSandboxInteractionTuning Names;
	VisitValues(Names, [&Params](const FString& Key, double&) { Params.DeclareNumber(Key); });
	Params.AddValidator([](const FSandboxParamStore& Store, FString& OutError)
	{
		FSandboxInteractionTuning Tuning;
		return FromParams(Store, Tuning, OutError);
	});
}

bool FSandboxInteractionTuning::FromParams(const FSandboxParamStore& Params, FSandboxInteractionTuning& OutTuning, FString& OutError)
{
	OutTuning = FSandboxInteractionTuning();
	FString Missing;
	VisitValues(OutTuning, [&](const FString& Key, double& Target)
	{
		// The player's side has no states: the base values are all there is.
		if (!Params.FindNumber(Key, FString(), Target) && Missing.IsEmpty())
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

bool FSandboxInteractionTuning::Validate(FString& OutError) const
{
	// Every value within its range (an effector without mass, spring or force cap is not a hand: a cap of zero would mean "no cap" to
	// the solver, which is the kinematic hand this design rules out), then what one value asks of another.
#define SANDBOX_CHECK_VALUE(Name, Field, Min, Max, Range) if (!CheckRange(Name, Field, Min, Max, ERange::Range, OutError)) { return false; }
	SANDBOX_INTERACTION_VALUES(SANDBOX_CHECK_VALUE)
#undef SANDBOX_CHECK_VALUE
	if (Tools.HeadsetSnapRelease >= Tools.HeadsetSnapPress)
	{
		OutError = FString::Printf(TEXT("tools.headset.snap_release = %g must be below tools.headset.snap_press = %g: a stick held at a tilt between them would turn and turn"), Tools.HeadsetSnapRelease, Tools.HeadsetSnapPress);
		return false;
	}
	if (Tools.HeadsetBodyStoppedN <= Tools.HeadsetBodyBlockedN)
	{
		OutError = FString::Printf(TEXT("tools.headset.body_stopped_n = %g must be above tools.headset.body_blocked_n = %g"), Tools.HeadsetBodyStoppedN, Tools.HeadsetBodyBlockedN);
		return false;
	}
	if (Tools.SlowMotionDivisor != FMath::RoundToDouble(Tools.SlowMotionDivisor))
	{
		OutError = FString::Printf(TEXT("tools.time.slow_motion_divisor = %g must be a whole number"), Tools.SlowMotionDivisor);
		return false;
	}
	return true;
}
