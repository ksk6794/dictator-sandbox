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

	/** A value of the table within 0..Max. */
	bool CheckRange(double Value, double Max, const TCHAR* Name, FString& OutError)
	{
		if (FMath::IsFinite(Value) && Value >= 0.0 && Value <= Max)
		{
			return true;
		}
		OutError = FString::Printf(TEXT("%s = %g is outside 0..%g"), Name, Value, Max);
		return false;
	}

	/** The names of the tone levels and of the muscle groups the tone is given for, in the order of their tables. */
	static const TCHAR* const ToneLevelNames[SandboxToneCount] = { TEXT("limp"), TEXT("relaxed"), TEXT("ready"), TEXT("braced") };
	static const TCHAR* const ToneGroupNames[5] = { TEXT("spine"), TEXT("neck"), TEXT("arms"), TEXT("legs"), TEXT("toes") };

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
		const auto JointScales = [&]()
		{
			for (int32 Kind = 0; Kind < SandboxJointKindCount; ++Kind)
			{
				Visitor(FString::Printf(TEXT("muscles.joints.%s.stiffness_scale"), SandboxJointKinds[Kind]), Tuning.Joints[Kind].StiffnessScale);
				Visitor(FString::Printf(TEXT("muscles.joints.%s.damping_scale"), SandboxJointKinds[Kind]), Tuning.Joints[Kind].DampingScale);
				Visitor(FString::Printf(TEXT("muscles.joints.%s.max_torque_scale"), SandboxJointKinds[Kind]), Tuning.Joints[Kind].MaxTorqueScale);
			}
		};
		const auto ToneLevels = [&]()
		{
			for (int32 Level = 0; Level < SandboxToneCount; ++Level)
			{
				for (int32 Group = 0; Group < 5; ++Group)
				{
					Visitor(FString::Printf(TEXT("tone.%s.%s.stiffness"), ToneLevelNames[Level], ToneGroupNames[Group]), Tuning.Tone.Stiffness[Level][Group]);
					Visitor(FString::Printf(TEXT("tone.%s.%s.damping"), ToneLevelNames[Level], ToneGroupNames[Group]), Tuning.Tone.Damping[Level][Group]);
				}
			}
		};
		const auto ToneStanding = [&]()
		{
			for (int32 Group = 0; Group < 5; ++Group)
			{
				Visitor(FString::Printf(TEXT("tone.standing.%s"), ToneGroupNames[Group]), Tuning.Tone.Standing[Group]);
			}
		};
		const auto ToneRelaxedJoints = [&]()
		{
			for (int32 Kind = 0; Kind < SandboxJointKindCount; ++Kind)
			{
				Visitor(FString::Printf(TEXT("tone.relaxed_joints.%s.stiffness"), SandboxJointKinds[Kind]), Tuning.Tone.RelaxedJointStiffness[Kind]);
				Visitor(FString::Printf(TEXT("tone.relaxed_joints.%s.damping"), SandboxJointKinds[Kind]), Tuning.Tone.RelaxedJointDamping[Kind]);
				Visitor(FString::Printf(TEXT("tone.relaxed_joints.%s.max_torque"), SandboxJointKinds[Kind]), Tuning.Tone.RelaxedJointMaxTorque[Kind]);
			}
		};
		const auto Pose = [&Visitor](const TCHAR* Name, auto& Values)
		{
			for (int32 Index = 0; Index < SandboxPoseJointCount; ++Index)
			{
				Visitor(FString::Printf(TEXT("poses.%s.%s.swing1_deg"), Name, SandboxPoseJoints[Index]), Values.Joints[Index].Swing1Deg);
				Visitor(FString::Printf(TEXT("poses.%s.%s.swing2_deg"), Name, SandboxPoseJoints[Index]), Values.Joints[Index].Swing2Deg);
				Visitor(FString::Printf(TEXT("poses.%s.%s.twist_deg"), Name, SandboxPoseJoints[Index]), Values.Joints[Index].TwistDeg);
			}
		};
		const auto Fingers = [&Visitor](const TCHAR* Name, auto& Values)
		{
			static const TCHAR* const FingerNames[5] = { TEXT("thumb"), TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky") };
			for (int32 Finger = 0; Finger < 5; ++Finger)
			{
				Visitor(FString::Printf(TEXT("poses.fingers.%s.%s_deg"), Name, FingerNames[Finger]), Values.CurlDeg[Finger]);
			}
			Visitor(FString::Printf(TEXT("poses.fingers.%s.spread_deg"), Name), Values.SpreadDeg);
		};
#define SANDBOX_VALUE(Name, Field, Max) Visitor(FString(TEXT(Name)), Tuning.Field);
#define SANDBOX_UNCHECKED(Name, Field) Visitor(FString(TEXT(Name)), Tuning.Field);
#define SANDBOX_GROUP(Call) Call;
#include "SandboxBodyValues.inl"
#undef SANDBOX_VALUE
#undef SANDBOX_UNCHECKED
#undef SANDBOX_GROUP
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

namespace
{
	/** A joint angle of a pose of poses.json ("poses.<pose>.<joint>.<swing1|swing2|twist>_deg"; not the fingers'), which may be left out. */
	bool IsPoseAngle(const FString& Key)
	{
		TArray<FString> Parts;
		Key.ParseIntoArray(Parts, TEXT("."));
		if (Parts.Num() != 4 || Parts[0] != TEXT("poses") || Parts[1] == TEXT("fingers"))
		{
			return false;
		}
		if (Parts[3] != TEXT("swing1_deg") && Parts[3] != TEXT("swing2_deg") && Parts[3] != TEXT("twist_deg"))
		{
			return false;
		}
		for (int32 Index = 0; Index < SandboxPoseJointCount; ++Index)
		{
			if (Parts[2] == SandboxPoseJoints[Index])
			{
				return true;
			}
		}
		return false;
	}
}

void FSandboxBodyTuning::DeclareParams(FSandboxParamStore& Params)
{
	FSandboxBodyTuning Names;
	// A pose names only the joints it turns, and of each only the angles that are not 0 (AQ-26): an absent angle is 0.
	VisitValues(Names, [&Params](const FString& Key, double&)
	{
		if (IsPoseAngle(Key))
		{
			Params.DeclareNumber(Key, 0.0);
		}
		else
		{
			Params.DeclareNumber(Key);
		}
	});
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
	// Every value of the table within its range; then the groups and what one value asks of another.
#define SANDBOX_VALUE(Name, Field, Max) if (!CheckRange(Field, Max, TEXT(Name), OutError)) { return false; }
#define SANDBOX_UNCHECKED(Name, Field)
#define SANDBOX_GROUP(Call)
#include "SandboxBodyValues.inl"
#undef SANDBOX_VALUE
#undef SANDBOX_UNCHECKED
#undef SANDBOX_GROUP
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
	for (int32 Kind = 0; Kind < SandboxJointKindCount; ++Kind)
	{
		if (!CheckRange(Tone.RelaxedJointStiffness[Kind], 20.0, TEXT("tone.relaxed_joints"), TEXT("stiffness"), OutError) ||
			!CheckRange(Tone.RelaxedJointDamping[Kind], 20.0, TEXT("tone.relaxed_joints"), TEXT("damping"), OutError) ||
			!CheckRange(Tone.RelaxedJointMaxTorque[Kind], 20.0, TEXT("tone.relaxed_joints"), TEXT("max_torque"), OutError))
		{
			return false;
		}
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
	if ((Life.IdleLook > 0.5 && (Life.IdleLookEveryS < 0.5 || Life.IdleLookS < 0.1)) || (Life.IdleShift > 0.5 && (Life.IdleShiftEveryS < 0.5 || Life.IdleShiftInS < 0.1)))
	{
		OutError = TEXT("life.idle_look and life.idle_shift need a pause of at least 0.5 s (idle_look_every_s, idle_shift_every_s), a look of 0.1 s and a shift eased over 0.1 s");
		return false;
	}
	if ((Life.HoldLook > 0.5 || Life.PressLook > 0.5) && Life.HoldLookS + Life.HoldLookAwayS < 0.2)
	{
		OutError = TEXT("life.hold_look and life.press_look need hold_look_s and hold_look_away_s of 0.2 s together or more (the look's turns)");
		return false;
	}
	if (Life.LieRest > 0.5 && Life.LieRestBlendS < 0.05)
	{
		OutError = TEXT("life.lie_rest needs lie_rest_blend_s of 0.05 s or more (the pose and its muscles come in over it)");
		return false;
	}
	if (Life.NeckReflex > 0.5 && (Life.NeckReflexFullDeg <= Life.NeckReflexFromDeg || Life.NeckReflexStiffness < 1.0 || Life.NeckReflexDamping < 1.0))
	{
		OutError = TEXT("life.neck_reflex needs neck_reflex_full_deg over neck_reflex_from_deg, and neck_reflex_stiffness and neck_reflex_damping of 1 or more");
		return false;
	}
	if (Life.RegroupShiftMinS > 0.0 && Life.RegroupShiftMinS >= Balance.RegroupShiftMaxS)
	{
		// (A weight shift is given up at the largest: with the least at or over it no quiet regrouping step would ever be made.)
		OutError = TEXT("life.regroup_shift_min_s must be under balance.regroup_shift_max_s");
		return false;
	}
	if (Life.PressLook > 0.5 && Life.PressLookFromN <= 0.0)
	{
		OutError = TEXT("life.press_look needs press_look_from_n over 0");
		return false;
	}
	// (Under a tenth of its pace the get-up counts its clip as paused, in `paused_s` and its shares.)
	if (Life.RisePace > 0.5 && Life.RisePaceMin < 0.15)
	{
		OutError = TEXT("life.rise_pace needs rise_pace_min of 0.15 or more");
		return false;
	}
	if (Life.HurtTrunk > 0.5 && Life.HurtTrunkFromNs <= 0.0)
	{
		OutError = TEXT("life.hurt_trunk needs hurt_trunk_from_ns above 0");
		return false;
	}
	if (Life.HurtTrunkLying > 0.5 && Life.HurtTrunkLyingFromNs <= 0.0)
	{
		OutError = TEXT("life.hurt_trunk_lying needs hurt_trunk_lying_from_ns above 0");
		return false;
	}
	if (Life.ArmPull > 0.5 && (Life.ArmPullS < 0.05 || Life.ArmPullInS < 0.05))
	{
		OutError = TEXT("life.arm_pull needs arm_pull_s and arm_pull_in_s of 0.05 s or more");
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

	// A combine mode of the surface is one of the engine's four, by its number.
	if (Surface.FrictionCombine != FMath::RoundToDouble(Surface.FrictionCombine) ||
		Surface.RestitutionCombine != FMath::RoundToDouble(Surface.RestitutionCombine))
	{
		OutError = TEXT("surface.friction_combine and surface.restitution_combine must be whole numbers: 0 average, 1 the smaller, 2 the product, 3 the larger");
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
