#pragma once

// What the runner's files share (ScenarioRunnerSubsystem.cpp and its parts, ScenarioRunner*.cpp): the runner's fixed figures,
// the small helpers of its results, and the state its checks and the parts of its result share.
#include "ScenarioRunnerSubsystem.h"

#include "Misc/Crc.h"
#include "SandboxJson.h"
#include "SandboxPoseRig.h"
#include "SandboxShapes.h"
#include "SandboxBodyProbe.h"

class UPhysicsSettings;
class USandboxBodyController;

namespace ScenarioRunnerLocal
{
	// A body counts as at rest below both thresholds.
	constexpr double RestLinearSpeedCmS = 5.0;
	constexpr double RestAngularSpeedRadS = 0.2;
	// Anything further than this from the origin has escaped the scene.
	constexpr double BoundsRadiusCm = 5000.0;
	constexpr double DtToleranceS = 1.0e-6;
	// Frames at the start of a run during which authored joint offsets are still being closed.
	constexpr int32 JointSettleFrames = 5;
	// Frames rendered after the camera is re-aimed and before the screenshot is requested.
	constexpr int32 CameraSettleFrames = 30;
	// Frames between loading what the view wants of the textures and the picture that is to have them.
	constexpr int32 ShotStreamFrames = 3;
	// Rendered frames skipped before frame timings are collected (shader and streaming warm-up).
	constexpr int32 TimingWarmupFrames = 90;
	// Console variables written to metrics.json: the ones that decide what a frame costs.
	const TCHAR* const RendererCVars[] = {
		TEXT("r.ForwardShading"), TEXT("vr.InstancedStereo"), TEXT("xr.SecondaryScreenPercentage.HMDRenderTarget"), TEXT("r.ScreenPercentage"),
		TEXT("r.AntiAliasingMethod"), TEXT("r.DynamicGlobalIlluminationMethod"), TEXT("r.ReflectionMethod"),
		TEXT("r.Shadow.Virtual.Enable"), TEXT("r.MotionBlurQuality"), TEXT("r.AmbientOcclusionLevels"),
		TEXT("r.SkeletalMeshLODBias"), TEXT("r.RayTracing"),
		// The values the steps of docs/headset-performance.md change, and the lenses' hidden area's switch.
		TEXT("r.HairStrands.SkyAO"), TEXT("r.AmbientOcclusionMaxQuality"), TEXT("r.SSS.HalfRes"),
		TEXT("r.HairStrands.Voxelization"), TEXT("r.Shadow.PerObject"), TEXT("vr.HiddenAreaMask"),
		TEXT("sandbox.CharacterShadow"), TEXT("sandbox.DynamicResolution"),
		// NVIDIA's DLSS (Tools\dlss.ps1): on or off, its preset, and the engine's hook for an upscaler; absent without the plugin.
		TEXT("r.NGX.DLSS.Enable"), TEXT("r.NGX.DLSS.Preset"), TEXT("r.TemporalAA.Upscaler") };
	// Frames to keep rendering after the request so it is serviced before the process exits.
	constexpr int32 ScreenshotFrames = 30;
	// The body has fallen once its pelvis is below this fraction of the height it started at.
	constexpr double FallenPelvisHeightFraction = 0.5;
	// A body that went down is at rest when it moves and turns no faster than this as a whole (root mean
	// square over its bodies, weighted by mass). The runner's own figures, whatever the tuning says.
	constexpr double RestRmsSpeedMps = 0.05;
	constexpr double RestRmsAngularSpeedRadS = 0.2;
	// Deepest two bodies of a character under control may overlap in its spawn pose, cm.
	constexpr double SpawnSelfPenetrationLimitCm = 0.1;
	// The floor's top face, which gravitational energy is counted from.
	constexpr double FloorZCm = 0.0;

	/**
	 * How far a joint of a body is outside its limits, in degrees, measured as the solver limits it: the twist
	 * and each of the two swings against its own range (FSandboxPoseRig::LimitExcessDeg).
	 * (Until M3 part 5 this compared the engine's GetCurrentSwing1, GetCurrentSwing2 and GetCurrentTwist with the
	 * limits. Those are not the solver's angles: a wrist that swings and twists at once read 40 degrees outside a
	 * range it was inside of, and hard limits "gave" as much as soft ones.)
	 */
	inline double JointLimitViolationDeg(const USkeletalMeshComponent* Mesh, const FConstraintInstance& Constraint, FVector* OutAnglesDeg = nullptr, FVector* OutLimitsDeg = nullptr)
	{
		const FBodyInstance* Child = Mesh ? Mesh->GetBodyInstance(Constraint.GetChildBoneName()) : nullptr;
		const FBodyInstance* Parent = Mesh ? Mesh->GetBodyInstance(Constraint.GetParentBoneName()) : nullptr;
		if (!Child || !Parent || !Child->IsValidBodyInstance() || !Parent->IsValidBodyInstance())
		{
			return 0.0;
		}
		FSandboxJointLimits Limits;
		Limits.bValid = true;
		Limits.ChildFrame = Constraint.GetRefFrame(EConstraintFrame::Frame1).GetRotation();
		Limits.ParentFrame = Constraint.GetRefFrame(EConstraintFrame::Frame2).GetRotation();
		Limits.Swing1Deg = Constraint.GetAngularSwing1Motion() == ACM_Locked ? 0.0 : Constraint.GetAngularSwing1Limit();
		Limits.Swing2Deg = Constraint.GetAngularSwing2Motion() == ACM_Locked ? 0.0 : Constraint.GetAngularSwing2Limit();
		Limits.TwistDeg = Constraint.GetAngularTwistMotion() == ACM_Locked ? 0.0 : Constraint.GetAngularTwistLimit();
		Limits.bSwing1Free = Constraint.GetAngularSwing1Motion() == ACM_Free;
		Limits.bSwing2Free = Constraint.GetAngularSwing2Motion() == ACM_Free;
		Limits.bTwistFree = Constraint.GetAngularTwistMotion() == ACM_Free;
		if (OutLimitsDeg)
		{
			*OutLimitsDeg = FVector(Limits.bTwistFree ? -1.0 : Limits.TwistDeg, Limits.bSwing1Free ? -1.0 : Limits.Swing1Deg, Limits.bSwing2Free ? -1.0 : Limits.Swing2Deg);
		}
		return FSandboxPoseRig::LimitExcessDeg(Parent->GetUnrealWorldTransform().GetRotation(), Child->GetUnrealWorldTransform().GetRotation(), Limits, OutAnglesDeg);
	}

	inline uint32 HashDoubles(const double* Values, int32 Count, uint32 Previous)
	{
		return FCrc::MemCrc32(Values, Count * sizeof(double), Previous);
	}

	inline uint32 HashTransform(const FTransform& Transform, uint32 Previous)
	{
		const FVector P = Transform.GetLocation();
		const FQuat Q = Transform.GetRotation();
		const double Values[7] = { P.X, P.Y, P.Z, Q.X, Q.Y, Q.Z, Q.W };
		return HashDoubles(Values, 7, Previous);
	}

	inline TSharedRef<FJsonObject> MakeCheck(const FString& Name, bool bPass, const TSharedPtr<FJsonValue>& Value, const TSharedPtr<FJsonValue>& Limit)
	{
		const TSharedRef<FJsonObject> Check = MakeShared<FJsonObject>();
		Check->SetStringField(TEXT("name"), Name);
		Check->SetBoolField(TEXT("pass"), bPass);
		Check->SetField(TEXT("value"), Value);
		Check->SetField(TEXT("limit"), Limit);
		return Check;
	}

	inline TSharedPtr<FJsonValue> Number(double Value) { return MakeShared<FJsonValueNumber>(Value); }

	/** Mean, median, 99th percentile and maximum of a list of millisecond samples. */
	inline TSharedRef<FJsonObject> Summarise(TArray<float> Samples)
	{
		const TSharedRef<FJsonObject> Summary = MakeShared<FJsonObject>();
		if (Samples.Num() == 0)
		{
			return Summary;
		}
		Samples.Sort();
		double Sum = 0.0;
		for (const float Sample : Samples)
		{
			Sum += Sample;
		}
		const auto Percentile = [&Samples](double Fraction)
		{
			return Samples[FMath::Clamp(FMath::CeilToInt32(Fraction * Samples.Num()) - 1, 0, Samples.Num() - 1)];
		};
		Summary->SetNumberField(TEXT("mean"), Sum / Samples.Num());
		Summary->SetNumberField(TEXT("p50"), Percentile(0.50));
		Summary->SetNumberField(TEXT("p99"), Percentile(0.99));
		Summary->SetNumberField(TEXT("min"), Samples[0]);
		Summary->SetNumberField(TEXT("max"), Samples.Last());
		return Summary;
	}
	inline TSharedPtr<FJsonValue> Boolean(bool bValue) { return MakeShared<FJsonValueBoolean>(bValue); }
	inline TSharedPtr<FJsonValue> Null() { return MakeShared<FJsonValueNull>(); }

	/** The value at a dotted path of a result; a number is an index into a list. Null pointer if there is none. */
	inline TSharedPtr<FJsonValue> AtPath(const TSharedRef<FJsonObject>& Root, const FString& Path)
	{
		TArray<FString> Parts;
		Path.ParseIntoArray(Parts, TEXT("."));
		TSharedPtr<FJsonValue> Value = MakeShared<FJsonValueObject>(Root);
		for (const FString& Part : Parts)
		{
			const TSharedPtr<FJsonObject>* Object = nullptr;
			const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
			if (Value.IsValid() && Value->TryGetObject(Object))
			{
				Value = (*Object)->TryGetField(Part);
			}
			else if (Value.IsValid() && Value->TryGetArray(List) && Part.IsNumeric() && List->IsValidIndex(FCString::Atoi(*Part)))
			{
				Value = (*List)[FCString::Atoi(*Part)];
			}
			else
			{
				return nullptr;
			}
		}
		return Value;
	}

	/** One entry of trace.json: world transforms of the bodies and component-space transforms of the bones. */
	inline TSharedPtr<FJsonValue> MakeCheckpoint(double TimeS, int32 Frame, const TArray<FSandboxBodySample>& Bodies, const TArray<FTransform>& Bones)
	{
		const TSharedRef<FJsonObject> Checkpoint = MakeShared<FJsonObject>();
		Checkpoint->SetNumberField(TEXT("t"), TimeS);
		Checkpoint->SetNumberField(TEXT("frame"), Frame);

		TArray<TSharedPtr<FJsonValue>> BodyValues;
		for (const FSandboxBodySample& Body : Bodies)
		{
			const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
			Entry->SetStringField(TEXT("bone"), Body.Bone.ToString());
			Entry->SetArrayField(TEXT("p"), SandboxJson::VectorToArray(Body.WorldTransform.GetLocation()));
			Entry->SetArrayField(TEXT("q"), SandboxJson::QuatToArray(Body.WorldTransform.GetRotation()));
			BodyValues.Add(MakeShared<FJsonValueObject>(Entry));
		}
		Checkpoint->SetArrayField(TEXT("bodies"), BodyValues);

		TArray<TSharedPtr<FJsonValue>> BoneValues;
		for (const FTransform& Bone : Bones)
		{
			const FVector P = Bone.GetLocation();
			const FQuat Q = Bone.GetRotation();
			BoneValues.Add(MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{
				Number(P.X), Number(P.Y), Number(P.Z), Number(Q.X), Number(Q.Y), Number(Q.Z), Number(Q.W) }));
		}
		Checkpoint->SetArrayField(TEXT("bones"), BoneValues);
		return MakeShared<FJsonValueObject>(Checkpoint);
	}
}

/** What the checks and the parts of the result share (AQ-5): worked out once, by Finish and AddChecks. */
struct UScenarioRunnerSubsystem::FFinishState
{
	double WallTimeS = 0.0;
	double SimTimeS = 0.0;
	const USkeletalMeshComponent* Mesh = nullptr;
	const UPhysicsSettings* PhysicsSettings = nullptr;
	bool bAtRestAtEnd = false;
	double TimeToRestS = 0.0;
	const USandboxBodyController* Controller = nullptr;
	bool bHaveHead = false;
	TArray<float> SortedStepMs;
	bool bFell = false;
	double FallTimeS = 0.0;
	double EffectorImpulseNs = 0.0;
	double EffectorForceN = 0.0;
	double EffectorPenetrationCm = 0.0;
	int32 EffectorTunnelFrames = 0;
	bool bHaveMargins = false;
	bool bWentDown = false;
	bool bRestAfterFall = false;
	double RestAfterFallS = 0.0;
	FString StateSequence;
	FString EndState;
	/** The checks in their order, and whether every one passed. */
	TArray<TSharedPtr<FJsonValue>> Checks;
	bool bPass = true;
};
