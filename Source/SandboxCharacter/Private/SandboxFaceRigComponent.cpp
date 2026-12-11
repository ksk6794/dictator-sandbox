#include "SandboxFaceRigComponent.h"

#include "Animation/AnimNodeBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "DNA.h"
#include "DNAAsset.h"
#include "DNAAssetUserData.h"
#include "DNAReader.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "RigInstance.h"
#include "RigLogic.h"
#include "SandboxBodyController.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"
#include "SharedRigRuntimeContext.h"
#include "UObject/UObjectIterator.h"

namespace
{
	// RigLogic's joint outputs: translation (3), rotation as a quaternion (4), scale (3), as FAnimNode_RigLogic reads them.
	constexpr int32 AttrsPerJoint = 10;
	// Fixed, the MetaHuman rig's own: how far a look control at 1 turns an eye, degrees: up, down, away from the nose and toward
	// it. Measured on the posed face by the probe on 4 December 2026 (docs/testing.md, "The face, F11"); each is linear in its
	// control. Another rig would need its own.
	constexpr double EyeUpDeg = 30.0;
	constexpr double EyeDownDeg = 40.0;
	constexpr double EyeOutDeg = 42.6;
	constexpr double EyeInDeg = 37.5;
	// Fixed, a MetaHuman eyeball's own: its material slot by eye, and its pupil at the middle of its texture, so the points
	// whose texture coordinates lie in this ring round the middle lie round the pupil (three rings inside it gave the same
	// way within 0.05 degrees on 6 December 2026, docs/testing.md, "The eyes' look against the photos").
	const TCHAR* const EyeballSlots[2] = {TEXT("eyeLeft"), TEXT("eyeRight")};
	constexpr double PupilRingFrom = 0.02;
	constexpr double PupilRingTo = 0.16;
	// Fixed: a pupil measured further than this from its joint's look is a mesh this was not written for, and is not used.
	constexpr double PupilDownMostDeg = 10.0;
	// Fixed (AQ-21): how long a face may go undrawn before its rig is no longer worked out, s. Far over a frame a headset drops or
	// reprojects (11 to 22 ms) and a blink (0.15 s), so a face only looked away from is not stopped; the frame it is seen again shows the
	// rig's outputs from when it was last seen, once.
	constexpr double UnseenSkipS = 0.5;

	FString CurveName(const FString& Control)
	{
		// The rig names a raw control "CTRL_expressions.jawOpen"; an animation's curve for it is "CTRL_expressions_jawOpen".
		return Control.Replace(TEXT("."), TEXT("_"));
	}

	/**
	 * The share of the region a map belongs to, by a word of the map's name (the rig names a map after the expression that drives
	 * it: "head_wm1_normal.head_wm1_blink_L"). False for a name with none of the words: a map of a rig this was not written for.
	 */
	bool RegionShare(const FString& Map, const FSandboxFaceMapShares& Shares, double& OutShare)
	{
		const TPair<const TCHAR*, double> Words[] = {
			{TEXT("blink"), Shares.Lids},
			{TEXT("brows"), Shares.Brows},
			{TEXT("squint"), Shares.Cheeks}, {TEXT("cheekRaise"), Shares.Cheeks}, {TEXT("noseWrinkler"), Shares.Cheeks},
			{TEXT("neckStretch"), Shares.Neck},
			{TEXT("chinRaise"), Shares.Mouth}, {TEXT("jawOpen"), Shares.Mouth}, {TEXT("purse"), Shares.Mouth}, {TEXT("lips"), Shares.Mouth},
			{TEXT("mouthStretch"), Shares.Mouth}, {TEXT("smile"), Shares.Mouth}};
		for (const TPair<const TCHAR*, double>& Word : Words)
		{
			if (Map.Contains(Word.Key, ESearchCase::CaseSensitive))
			{
				OutShare = Word.Value;
				return true;
			}
		}
		return false;
	}
}

USandboxFaceRigComponent::USandboxFaceRigComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

USandboxFaceRigComponent::~USandboxFaceRigComponent() = default;

namespace
{
	/**
	 * AQ-7 (decision 584): the face's records of its reactions and of the expressions asked of it are kept for a run's metrics; a
	 * session of hours added to them without end. Fixed, not tuned: far more than any scenario makes (a few tens), and the oldest go first.
	 */
	constexpr int32 MaxFaceRecords = 512;

	template <typename T>
	void KeepRecent(TArray<T>& Records)
	{
		if (Records.Num() >= MaxFaceRecords)
		{
			Records.RemoveAt(0, Records.Num() - MaxFaceRecords + 1, EAllowShrinking::No);
		}
	}
}

void USandboxFaceRigComponent::FRigInstanceDeleter::operator()(FRigInstance* InInstance) const
{
	delete InInstance;
}

bool USandboxFaceRigComponent::HasRig(USkeletalMesh* InFace)
{
	if (!InFace)
	{
		return false;
	}
	if (const UDNAAssetUserData* UserData = InFace->GetAssetUserData<UDNAAssetUserData>())
	{
		return UserData->DNAAsset != nullptr;
	}
	return InFace->GetAssetUserData<UDNAAsset>() != nullptr;
}

bool USandboxFaceRigComponent::Init(USkeletalMeshComponent* InBody, USkeletalMesh* InFace, const TArray<FSandboxFaceKey>& InKeys,
	FString& OutError)
{
	if (!InBody || !InFace || InKeys.IsEmpty())
	{
		OutError = TEXT("face rig: a body, a face mesh and at least one key are needed");
		return false;
	}
	if (const UDNAAssetUserData* UserData = InFace->GetAssetUserData<UDNAAssetUserData>())
	{
		if (UserData->DNAAsset)
		{
			Rig = UserData->DNAAsset->GetRigRuntimeContext();
		}
	}
	else if (UDNAAsset* Legacy = InFace->GetAssetUserData<UDNAAsset>())
	{
		Rig = Legacy->GetRigRuntimeContext();
	}
	if (!Rig.IsValid() || !Rig->RigLogic.IsValid() || !Rig->DNAReader.IsValid())
	{
		OutError = FString::Printf(TEXT("face rig: %s has no rig (no DNA, or its rig is not made)"), *InFace->GetName());
		return false;
	}
	const IDNAReader& Reader = *Rig->DNAReader;

	TMap<FString, int32> ControlIndex;
	for (uint16 Index = 0; Index < Reader.GetRawControlCount(); ++Index)
	{
		ControlIndex.Add(CurveName(Reader.GetRawControlName(Index)), Index);
	}
	TArray<FSandboxFaceKey> Keys = InKeys;
	Keys.StableSort([](const FSandboxFaceKey& A, const FSandboxFaceKey& B) { return A.TimeS < B.TimeS; });
	for (const FSandboxFaceKey& Key : Keys)
	{
		TArray<float>& Values = KeyValues.AddDefaulted_GetRef();
		Values.Init(0.0f, Reader.GetRawControlCount());
		for (const TPair<FString, double>& Control : Key.Controls)
		{
			const int32* Index = ControlIndex.Find(CurveName(Control.Key));
			if (!Index)
			{
				// Name the rig's controls that share the last word asked for, to find the right one.
				FString Word = CurveName(Control.Key);
				int32 Underscore = INDEX_NONE;
				if (Word.FindLastChar(TEXT('_'), Underscore))
				{
					Word = Word.RightChop(Underscore + 1);
				}
				TArray<FString> Like;
				for (const TPair<FString, int32>& Known : ControlIndex)
				{
					if (Known.Key.Contains(Word.Left(5)) && Like.Num() < 40)
					{
						Like.Add(Known.Key);
					}
				}
				OutError = FString::Printf(TEXT("face rig: '%s' is not a control of %s's rig (%d controls; like it: %s)"), *Control.Key,
					*InFace->GetName(), ControlIndex.Num(), *FString::Join(Like, TEXT(", ")));
				return false;
			}
			Values[*Index] = FMath::Clamp(static_cast<float>(Control.Value), 0.0f, 1.0f);
		}
		KeyTimes.Add(Key.TimeS);
	}
	// The face's own blinks go to the blink's two controls.
	const TCHAR* const BlinkNames[2] = {TEXT("CTRL_expressions_eyeBlinkL"), TEXT("CTRL_expressions_eyeBlinkR")};
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const int32* Index = ControlIndex.Find(BlinkNames[Side]);
		BlinkControls[Side] = Index ? *Index : INDEX_NONE;
	}
	// The named expressions, each as a value for every raw control.
	// (F14: one value more than the rig has controls, the last: the flush of the skin an expression asks for. It goes through the
	// layers as a control does, eased and added, and is taken off again before the rig is given its controls.)
	Layers.Reset(ExpressionLayers, Reader.GetRawControlCount() + 1);
	Answers.Reset(ExpressionLayers, Reader.GetRawControlCount() + 1);
	for (const TPair<FString, FSandboxFaceExpression>& Expression : ExpressionSpecs)
	{
		TArray<float> Values;
		Values.Init(0.0f, Reader.GetRawControlCount() + 1);
		Values.Last() = FMath::Clamp(static_cast<float>(Expression.Value.Flush), 0.0f, 1.0f);
		for (const TPair<FString, double>& Control : Expression.Value.Controls)
		{
			const int32* Index = ControlIndex.Find(CurveName(Control.Key));
			if (!Index)
			{
				OutError = FString::Printf(TEXT("face rig: expression '%s': '%s' is not a control of %s's rig"), *Expression.Key, *Control.Key,
					*InFace->GetName());
				return false;
			}
			Values[*Index] = FMath::Clamp(static_cast<float>(Control.Value), 0.0f, 1.0f);
		}
		if (!Layers.Add(Expression.Key, Expression.Value.Layer, Values, OutError) ||
			!Answers.Add(Expression.Key, Expression.Value.Layer, Values, OutError))
		{
			OutError = TEXT("face rig: ") + OutError;
			return false;
		}
	}

	Body = InBody;
	Face = NewObject<USkeletalMeshComponent>(GetOwner());
	Face->SetupAttachment(InBody);
	Face->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Face->SetGenerateOverlapEvents(false);
	Face->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Face->bEnableUpdateRateOptimizations = false;
	Face->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	// The MetaHuman face's own post-process blueprint (its rig with every control at 0) would pose it again, neutral.
	Face->SetDisablePostProcessBlueprint(true);
	Face->RegisterComponent();
	Face->SetSkeletalMeshAsset(InFace);
	Face->SetAnimInstanceClass(USandboxFacePoseInstance::StaticClass());
	// The face's pose is worked out in this component's tick, after the body's: the face evaluates after both.
	Face->AddTickPrerequisiteComponent(this);

	const FReferenceSkeleton& FaceBones = InFace->GetRefSkeleton();
	const FReferenceSkeleton& BodyBones = InBody->GetSkeletalMeshAsset()->GetRefSkeleton();
	TMap<FName, int32> JointIndex;
	for (uint16 Index = 0; Index < Reader.GetJointCount(); ++Index)
	{
		JointIndex.Add(FName(*Reader.GetJointName(Index)), Index);
	}
	BodyBone.Init(INDEX_NONE, FaceBones.GetNum());
	RigJoint.Init(INDEX_NONE, FaceBones.GetNum());
	for (int32 Bone = 0; Bone < FaceBones.GetNum(); ++Bone)
	{
		const FName Name = FaceBones.GetBoneName(Bone);
		BodyBone[Bone] = BodyBones.FindBoneIndex(Name);
		if (const int32* Joint = JointIndex.Find(Name))
		{
			RigJoint[Bone] = *Joint;
		}
	}

	Instance.Reset(new FRigInstance(Rig->RigLogic.Get()));
	Instance->SetLOD(0);
	// AQ-21: what the face's animation composes the bones by, fixed from here.
	{
		const TSharedRef<FSandboxFaceRigMap> Map = MakeShared<FSandboxFaceRigMap>();
		Map->BodyBone = BodyBone;
		Map->RigJoint = RigJoint;
		Map->RefPose = FaceBones.GetRefBonePose();
		Map->Parent.SetNum(FaceBones.GetNum());
		for (int32 Bone = 0; Bone < FaceBones.GetNum(); ++Bone)
		{
			Map->Parent[Bone] = FaceBones.GetParentIndex(Bone);
		}
		BoneMap = Map;
	}
	PostedSerial = 0;
	AwaitedSerial = 0;
	Face->RegisterOnBoneTransformsFinalizedDelegate(FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &USandboxFaceRigComponent::TakePosedFace));

	// The eyes' look (F11, step 2): its eight controls, and each eye's frame at a look straight ahead relative to the nearest
	// bone above it that the body has.
	const TCHAR* const LookNames[2][4] = {
		{TEXT("CTRL_expressions_eyeLookUpL"), TEXT("CTRL_expressions_eyeLookDownL"), TEXT("CTRL_expressions_eyeLookLeftL"),
			TEXT("CTRL_expressions_eyeLookRightL")},
		{TEXT("CTRL_expressions_eyeLookUpR"), TEXT("CTRL_expressions_eyeLookDownR"), TEXT("CTRL_expressions_eyeLookLeftR"),
			TEXT("CTRL_expressions_eyeLookRightR")}};
	const TCHAR* const LidNames[2][3] = {
		{TEXT("CTRL_expressions_eyeUpperLidUpL"), TEXT("CTRL_expressions_eyeWidenL"), TEXT("CTRL_expressions_eyeLowerLidUpL")},
		{TEXT("CTRL_expressions_eyeUpperLidUpR"), TEXT("CTRL_expressions_eyeWidenR"), TEXT("CTRL_expressions_eyeLowerLidUpR")}};
	for (int32 Eye = 0; Eye < 2; ++Eye)
	{
		for (int32 Way = 0; Way < 3; ++Way)
		{
			const int32* Index = ControlIndex.Find(LidNames[Eye][Way]);
			LidControls[Eye][Way] = Index ? *Index : INDEX_NONE;
		}
	}
	const TCHAR* const BrowRaiseNames[2][2] = {
		{TEXT("CTRL_expressions_browRaiseInL"), TEXT("CTRL_expressions_browRaiseOuterL")},
		{TEXT("CTRL_expressions_browRaiseInR"), TEXT("CTRL_expressions_browRaiseOuterR")}};
	for (int32 Eye = 0; Eye < 2; ++Eye)
	{
		for (int32 Way = 0; Way < 2; ++Way)
		{
			const int32* Index = ControlIndex.Find(BrowRaiseNames[Eye][Way]);
			BrowRaiseControls[Eye][Way] = Index ? *Index : INDEX_NONE;
		}
	}
	const TCHAR* const EyeNames[2] = {TEXT("FACIAL_L_Eye"), TEXT("FACIAL_R_Eye")};
	const TArrayView<const float> NeutralJoints = Rig->RigLogic->GetNeutralJointValues();
	bEyesFound = true;
	for (int32 Eye = 0; Eye < 2; ++Eye)
	{
		for (int32 Way = 0; Way < 4; ++Way)
		{
			const int32* Index = ControlIndex.Find(LookNames[Eye][Way]);
			LookControls[Eye][Way] = Index ? *Index : INDEX_NONE;
			bEyesFound = bEyesFound && Index != nullptr;
		}
		EyeBone[Eye] = FaceBones.FindBoneIndex(EyeNames[Eye]);
		EyeZero[Eye] = FTransform::Identity;
		int32 Bone = EyeBone[Eye];
		while (Bone != INDEX_NONE && BodyBone[Bone] == INDEX_NONE)
		{
			FTransform Neutral = FaceBones.GetRefBonePose()[Bone];
			if (RigJoint[Bone] != INDEX_NONE && (RigJoint[Bone] + 1) * AttrsPerJoint <= NeutralJoints.Num())
			{
				const float* N = NeutralJoints.GetData() + RigJoint[Bone] * AttrsPerJoint;
				Neutral = FTransform(FQuat(N[3], N[4], N[5], N[6]), FVector(N[0], N[1], N[2]));
			}
			EyeZero[Eye] = EyeZero[Eye] * Neutral;
			Bone = FaceBones.GetParentIndex(Bone);
		}
		EyeAnchor[Eye] = Bone;
		bEyesFound = bEyesFound && EyeBone[Eye] != INDEX_NONE && Bone != INDEX_NONE;
	}
	Gaze = FGazeTally();
	bPupilsMeasured = false;
	PupilDownDeg[0] = PupilDownDeg[1] = 0.0;

	// The correctives by the rig's own indices. Nothing is kept with no share: the pose is then the rig's to the bit.
	ResolvedCorrectives.Reset();
	for (const FSandboxFaceCorrective& Corrective : Correctives)
	{
		if (CorrectiveShare <= 0.0)
		{
			break;
		}
		const int32* Control = ControlIndex.Find(CurveName(Corrective.Control));
		if (!Control)
		{
			OutError = FString::Printf(TEXT("face rig: a corrective's control '%s' is not a control of %s's rig"), *Corrective.Control,
				*InFace->GetName());
			return false;
		}
		FResolvedCorrective& Resolved = ResolvedCorrectives.AddDefaulted_GetRef();
		Resolved.Control = *Control;
		TArray<FSandboxFaceCorrective::FKey> Sorted = Corrective.Keys;
		Sorted.StableSort([](const FSandboxFaceCorrective::FKey& A, const FSandboxFaceCorrective::FKey& B) { return A.At < B.At; });
		for (const FSandboxFaceCorrective::FKey& Key : Sorted)
		{
			if (Key.At <= 0.0 || Key.At > 1.0 || (!Resolved.At.IsEmpty() && Key.At <= Resolved.At.Last()))
			{
				OutError = FString::Printf(TEXT("face rig: a corrective of '%s' has a key at %g (keys are over 0, up to 1 and apart)"),
					*Corrective.Control, Key.At);
				return false;
			}
			Resolved.At.Add(Key.At);
			TArray<TPair<int32, FVector>>& Offsets = Resolved.Offsets.AddDefaulted_GetRef();
			for (const TPair<FName, FVector>& Offset : Key.Offsets)
			{
				const int32 Bone = FaceBones.FindBoneIndex(Offset.Key);
				if (Bone == INDEX_NONE || RigJoint[Bone] == INDEX_NONE || BodyBone[Bone] != INDEX_NONE)
				{
					OutError = FString::Printf(TEXT("face rig: a corrective's joint '%s' is not a joint %s's rig poses"),
						*Offset.Key.ToString(), *InFace->GetName());
					return false;
				}
				Offsets.Emplace(Bone, Offset.Value * CorrectiveShare);
			}
		}
	}

	// The rig's animated maps: the scalar of the skin's material each one is, and its share. With no share nothing more is
	// done here or in any frame, and the face's materials stay the assets they are.
	MapParameter.Reset();
	MapShare.Reset();
	MapMaterials.Reset();
	for (uint16 Index = 0; Index < Reader.GetAnimatedMapCount(); ++Index)
	{
		const FString Name = CurveName(Reader.GetAnimatedMapName(Index));
		double Region = 0.0;
		if (!RegionShare(Name, MapShares, Region) && MapShares.All > 0.0)
		{
			OutError = FString::Printf(TEXT("face rig: the animated map '%s' of %s's rig belongs to no region of face.wrinkle_*"), *Name,
				*InFace->GetName());
			return false;
		}
		MapParameter.Add(FName(*Name));
		MapShare.Add(static_cast<float>(MapShares.All * Region));
	}
	MapSet.Init(0.0f, MapParameter.Num());
	MapInMaterial.Init(false, MapParameter.Num());
	if (MapShares.All > 0.0)
	{
		for (int32 Slot = 0; Slot < Face->GetNumMaterials(); ++Slot)
		{
			const UMaterialInterface* Material = Face->GetMaterial(Slot);
			bool bHasMaps = false;
			for (int32 Map = 0; Material && Map < MapParameter.Num(); ++Map)
			{
				float Value = 0.0f;
				if (Material->GetScalarParameterValue(FHashedMaterialParameterInfo(MapParameter[Map]), Value))
				{
					MapInMaterial[Map] = true;
					bHasMaps = true;
				}
			}
			if (bHasMaps)
			{
				if (UMaterialInstanceDynamic* Dynamic = Face->CreateAndSetMaterialInstanceDynamic(Slot))
				{
					MapMaterials.Add(Dynamic);
				}
			}
		}
		// A switch that is on and reaches nothing must not pass for a setting that makes no difference.
		if (MapMaterials.IsEmpty())
		{
			OutError = FString::Printf(TEXT("face rig: face.wrinkle_maps is %g and no material of %s has a scalar of its rig's %d animated maps"),
				MapShares.All, *InFace->GetName(), MapParameter.Num());
			return false;
		}
	}

	// F14: the skin's flush. Without a share nothing is done here or in any frame.
	SkinMaterials.Reset();
	FlushNow = 0.0;
	FlushMax = 0.0;
	FlushSet = 0.0f;
	FlushTimeS = -1.0;
	static const FName FlushParameter(TEXT("Basecolor Global Multiply Post-Bake"));
	for (int32 Slot = 0; Slot < Face->GetNumMaterials() && Skin.Flush > 0.0; ++Slot)
	{
		UMaterialInterface* Material = Face->GetMaterial(Slot);
		FLinearColor Colour;
		if (!Material || !Material->GetVectorParameterValue(FHashedMaterialParameterInfo(FlushParameter), Colour))
		{
			continue;
		}
		// (A slot the wrinkle maps made dynamic already is that same instance.)
		UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(Material);
		if (!Dynamic)
		{
			Dynamic = Face->CreateAndSetMaterialInstanceDynamic(Slot);
		}
		if (Dynamic)
		{
			SkinMaterials.Add(Dynamic);
		}
	}
	// A switch that is on and reaches nothing must not pass for a setting that makes no difference.
	if (Skin.Flush > 0.0 && SkinMaterials.IsEmpty())
	{
		OutError = FString::Printf(TEXT("face rig: face.flush is %g and no material of %s has the colour '%s'"), Skin.Flush, *InFace->GetName(),
			*FlushParameter.ToString());
		return false;
	}

	AddTickPrerequisiteComponent(InBody);
	Pose(0.0, /*bNow*/ true);
	return true;
}

void USandboxFaceRigComponent::ControlsAt(double TimeS, TArray<float>& OutValues) const
{
	OutValues = KeyValues[0];
	if (TimeS <= KeyTimes[0])
	{
		return;
	}
	for (int32 Key = 1; Key < KeyTimes.Num(); ++Key)
	{
		if (TimeS < KeyTimes[Key])
		{
			const double Alpha = (TimeS - KeyTimes[Key - 1]) / FMath::Max(KeyTimes[Key] - KeyTimes[Key - 1], 1e-6);
			for (int32 Index = 0; Index < OutValues.Num(); ++Index)
			{
				OutValues[Index] = FMath::Lerp(KeyValues[Key - 1][Index], KeyValues[Key][Index], static_cast<float>(Alpha));
			}
			return;
		}
	}
	OutValues = KeyValues.Last();
}

void USandboxFaceRigComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	SANDBOX_TIMED_SCOPE(FaceTick, Face);
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const double Now = GetWorld()->GetTimeSeconds();
	if (StartS < 0.0)
	{
		StartS = Now;
	}
	Pose(Now - StartS);
}

void USandboxFaceRigComponent::Pose(double TimeS, bool bNow)
{
	if (!Face || !Body || !Instance)
	{
		return;
	}
	TArray<float>& Values = ControlValues;
	ControlsAt(TimeS, Values);
	// Where the pose's own keys have each eye, before a layer or the gaze turns it: what the lids' follow counts from.
	const double RestPitchDeg[2] = {EyePitchDeg(Values, 0), EyePitchDeg(Values, 1)};
	ReactToBody(TimeS);
	// (F14: the flush the layers ask for rides them as one value after the rig's controls.)
	Values.Add(0.0f);
	Layers.AddTo(TimeS, Values);
	Answers.AddTo(TimeS, Values);
	const double FlushAsked = Values.Pop(EAllowShrinking::No);
	// The face's own blink shuts what is left open of the lids.
	const float Blink = static_cast<float>(Life.BlinkAt(TimeS));
	if (Blink > 0.0f)
	{
		for (const int32 Control : BlinkControls)
		{
			if (Values.IsValidIndex(Control))
			{
				Values[Control] = FMath::Clamp(Values[Control] + (1.0f - Values[Control]) * Blink, 0.0f, 1.0f);
			}
		}
	}
	LookWithEyes(TimeS, Values);
	FollowWithLids(Values, RestPitchDeg);
	RaisePupils(Values);
	PosedTimeS = TimeS;
	USandboxFacePoseInstance* Anim = Cast<USandboxFacePoseInstance>(Face->GetAnimInstance());
	if (!Anim)
	{
		return;
	}
	const FReferenceSkeleton& FaceBones = Face->GetSkinnedAsset()->GetRefSkeleton();
	// AQ-21: the frame for the face's animation. Its arrays are the ones the proxy gave back at its last swap, refilled.
	FSandboxFaceRigFrame& Frame = Anim->Frame;
	// A face that has not been drawn for a while, in a process that draws, keeps its rig's last outputs and is only carried with the body
	// (its own bones on the body's): nothing of the rig is worked out, and no map is told. A process that never draws (a run headless, a
	// probe) works the rig out in every frame. Drawn, the rig is worked out at the level of detail the face is drawn at. The time it was
	// last drawn is the one the engine's own WasRecentlyRendered reads, in the world's time (its time on the screen is not kept here:
	// measured -1000 through a rendered run, 10 December 2026).
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	const double SeenS = FMath::Max<double>(Face->GetLastRenderTime(), StartS);
	const bool bRig = bNow || !FApp::CanEverRender() || Now - SeenS <= UnseenSkipS;
	if (bRig)
	{
		Frame.Values = Values;
		Instance->SetLOD(static_cast<uint16>(FMath::Max(Face->GetPredictedLODLevel(), 0)));
	}
	else
	{
		Frame.Values.Reset();
	}
	Frame.Logic = Rig->RigLogic.Get();
	Frame.Instance = Instance.Get();
	Frame.BodySpace = Body->GetComponentSpaceTransforms();
	Frame.Serial = ++PostedSerial;
	Anim->Map = BoneMap;
	Anim->bFramePosted = true;
	AwaitedSerial = Frame.Serial;
	bAwaitedRig = bRig;
	// The correctives: each control's value between its keys, from nothing at 0.
	TArray<FVector>& ExtraTranslation = Frame.Extra;
	ExtraTranslation.Reset();
	for (const FResolvedCorrective& Corrective : ResolvedCorrectives)
	{
		const double Value = Values.IsValidIndex(Corrective.Control) ? Values[Corrective.Control] : 0.0;
		if (Value <= 0.0 || Corrective.At.IsEmpty())
		{
			continue;
		}
		if (ExtraTranslation.IsEmpty())
		{
			ExtraTranslation.Init(FVector::ZeroVector, FaceBones.GetNum());
		}
		int32 Next = 0;
		while (Next < Corrective.At.Num() - 1 && Value > Corrective.At[Next])
		{
			++Next;
		}
		const double From = Next > 0 ? Corrective.At[Next - 1] : 0.0;
		const double Alpha = FMath::Clamp((Value - From) / (Corrective.At[Next] - From), 0.0, 1.0);
		for (const TPair<int32, FVector>& Offset : Corrective.Offsets[Next])
		{
			ExtraTranslation[Offset.Key] += Offset.Value * Alpha;
		}
		if (Next > 0)
		{
			for (const TPair<int32, FVector>& Offset : Corrective.Offsets[Next - 1])
			{
				ExtraTranslation[Offset.Key] += Offset.Value * (1.0 - Alpha);
			}
		}
	}
	// The flush rides the layers and touches no bone: told now, as before the bones.
	ApplySkin(TimeS, FlushAsked);
	if (bNow)
	{
		// Before the face has evaluated (Init): the frame worked out here, on the game thread, by the same proxy.
		FSandboxFacePoseProxy& Proxy = Anim->GetPoseProxy();
		Proxy.TakePosted(*Anim);
		Proxy.WorkOut();
		PosedSpace = Proxy.Space;
		AwaitedSerial = 0;
		FinishPose(/*bRigWorked*/ true);
	}
}

void USandboxFaceRigComponent::TakePosedFace()
{
	// The face's mesh has finalised its bones, on the game thread, the same frame as the pose was asked for (the mesh ticks after this
	// component, its prerequisite): the bones the proxy composed for the frame awaited, if it was that one.
	USandboxFacePoseInstance* Anim = AwaitedSerial > 0 && Face ? Cast<USandboxFacePoseInstance>(Face->GetAnimInstance()) : nullptr;
	if (!Anim)
	{
		return;
	}
	const FSandboxFacePoseProxy& Proxy = Anim->GetPoseProxy();
	if (Proxy.WorkedSerial != AwaitedSerial)
	{
		return;
	}
	AwaitedSerial = 0;
	PosedSpace = Proxy.Space;
	FinishPose(bAwaitedRig);
}

void USandboxFaceRigComponent::FinishPose(bool bRigWorked)
{
	const TArray<FTransform>& Space = PosedSpace;
	// What the eyes look at, as the posed eyes have it: how far each points from the way to the thing. Only in a frame whose rig was worked
	// out: an unseen face keeps its last eyes (a process that never draws works it out in every frame).
	if (bRigWorked && bLooksAt && Space.IsValidIndex(EyeBone[0]) && Space.IsValidIndex(EyeBone[1]))
	{
		double ErrorDeg = 0.0;
		for (int32 Eye = 0; Eye < 2; ++Eye)
		{
			const FTransform& Posed = Space[EyeBone[Eye]];
			const FVector Way = (LookThingSpace - Posed.GetLocation()).GetSafeNormal();
			FVector Points = Posed.GetUnitAxis(EAxis::Z);
			const double PupilDeg = Life.GetTuning().PupilAim * PupilDownDeg[Eye];
			if (PupilDeg != 0.0)
			{
				// By height the eye points where its pupil does: that far under its joint's look (y is down).
				const double Rad = FMath::DegreesToRadians(PupilDeg);
				Points = Posed.TransformVectorNoScale(FVector(0.0, FMath::Sin(Rad), FMath::Cos(Rad)));
			}
			ErrorDeg += 0.5 * FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Points | Way, -1.0, 1.0)));
		}
		++Gaze.Frames;
		if (bLookAtBound)
		{
			++Gaze.AtBoundFrames;
		}
		else
		{
			Gaze.ErrorSumDeg += ErrorDeg;
			Gaze.ErrorMaxDeg = FMath::Max(Gaze.ErrorMaxDeg, ErrorDeg);
		}
	}
	Gaze.On = bLooksAt ? LookWhat : NAME_None;
	if (bRigWorked)
	{
		ApplyMaps();
	}
}

void USandboxFaceRigComponent::ApplySkin(double TimeS, double Asked)
{
	if (SkinMaterials.IsEmpty())
	{
		return;
	}
	// A flush comes in a second or two and goes in many: toward what is asked by a first-order lag, by the time since the last pose
	// (a pose asked for again at its own time, or at an earlier one, moves nothing).
	const double Step = FlushTimeS >= 0.0 ? TimeS - FlushTimeS : 0.0;
	FlushTimeS = TimeS;
	if (Step > 0.0)
	{
		const double Lag = Asked > FlushNow ? Skin.RiseS : Skin.FallS;
		FlushNow += (Asked - FlushNow) * (Lag > 0.0 ? 1.0 - FMath::Exp(-Step / Lag) : 1.0);
		FlushMax = FMath::Max(FlushMax, FlushNow);
	}
	const float Share = static_cast<float>(FMath::Clamp(FlushNow * Skin.Flush, 0.0, 1.0));
	// The materials are told only of a flush that changed by something a picture can hold.
	if (FMath::Abs(Share - FlushSet) < 1.0f / 1024.0f && !(Share == 0.0f && FlushSet != 0.0f))
	{
		return;
	}
	FlushSet = Share;
	static const FName FlushParameter(TEXT("Basecolor Global Multiply Post-Bake"));
	const FLinearColor Colour = FMath::Lerp(FLinearColor::White, Skin.FlushColour, Share);
	for (UMaterialInstanceDynamic* Material : SkinMaterials)
	{
		Material->SetVectorParameterValue(FlushParameter, Colour);
	}
}

void USandboxFaceRigComponent::HearBody(const FSandboxBodyEvent& Event)
{
	// The face's own time: what the body tells between two poses happened at the last one.
	if (Event.Type == ESandboxBodyEventType::Hit)
	{
		React.TellHit(PosedTimeS, Event.ImpulseNs.Size());
	}
	else if (Event.Type == ESandboxBodyEventType::StateChanged)
	{
		const ESandboxFaceBodyState State = Event.State == ESandboxBodyState::Falling ? ESandboxFaceBodyState::Falling
			: Event.State == ESandboxBodyState::Lying ? ESandboxFaceBodyState::Lying
			: Event.State == ESandboxBodyState::GetUp ? ESandboxFaceBodyState::GettingUp : ESandboxFaceBodyState::Upright;
		React.TellState(PosedTimeS, State);
	}
}

void USandboxFaceRigComponent::ReactToBody(double TimeS)
{
	if (!React.IsOn())
	{
		return;
	}
	if (!Attention.IsValid() && GetOwner())
	{
		Attention = GetOwner()->FindComponentByClass<USandboxBodyController>();
	}
	if (!Attention.IsValid())
	{
		return;
	}
	if (!bHearsBody)
	{
		// The body tells whoever listens and does not know who hears: listening changes nothing of it.
		if (USandboxBodyController* Teller = GetOwner()->FindComponentByClass<USandboxBodyController>())
		{
			Teller->OnBodyEvent.AddUObject(this, &USandboxFaceRigComponent::HearBody);
		}
		bHearsBody = true;
		BlowsSeen = Attention->GetPerceptionView().Anticipations;
	}
	// A blow seen coming: the body's own anticipation began (a body that perceives).
	const int32 Seen = Attention->GetPerceptionView().Anticipations;
	if (Seen > BlowsSeen)
	{
		React.TellThreat(TimeS);
	}
	BlowsSeen = Seen;
	TArray<FSandboxFaceReact::FAsk> Due;
	React.Advance(TimeS, Due);
	for (const FSandboxFaceReact::FAsk& Ask : Due)
	{
		KeepRecent(Reactions);
		FReaction& Reaction = Reactions.AddDefaulted_GetRef();
		Reaction.TimeS = TimeS;
		Reaction.Name = Ask.Name;
		Reaction.Layer = Ask.Layer;
		Reaction.Share = Ask.Share;
		Reaction.Why = Ask.Why;
		FString Reason;
		Reaction.bTaken = Answers.Ask(Ask.Name, Ask.Layer, TimeS, Ask.BlendS, Reason, Ask.Share);
		if (!Reaction.bTaken)
		{
			Reaction.Why += TEXT(" (refused: ") + Reason + TEXT(")");
		}
	}
}

void USandboxFaceRigComponent::LookWithEyes(double TimeS, TArray<float>& Values)
{
	bLooksAt = false;
	bLookAtBound = false;
	if (!Life.HasEyes() || !bEyesFound)
	{
		return;
	}
	const TArray<FTransform>& BodySpace = Body->GetComponentSpaceTransforms();
	FTransform EyeFrame[2];
	for (int32 Eye = 0; Eye < 2; ++Eye)
	{
		if (!BodySpace.IsValidIndex(BodyBone[EyeAnchor[Eye]]))
		{
			return;
		}
		EyeFrame[Eye] = EyeZero[Eye] * BodySpace[BodyBone[EyeAnchor[Eye]]];
	}
	const auto Value = [&Values](int32 Control) { return Values.IsValidIndex(Control) ? static_cast<double>(Values[Control]) : 0.0; };
	// Where the pose has the eyes without this: the left eye's controls say it for both.
	FSandboxEyeLook Base;
	Base.PitchDeg = Value(LookControls[0][0]) * EyeUpDeg - Value(LookControls[0][1]) * EyeDownDeg;
	Base.YawDeg = Value(LookControls[0][2]) * EyeOutDeg - Value(LookControls[0][3]) * EyeInDeg;
	const FSandboxFaceLifeTuning& Tuning = Life.GetTuning();
	FSandboxEyeLook Target;
	// A look asked for by name (the gaze's layer, Sandbox.Face) is the eyes' own while it is asked: nothing else is looked at.
	if (Tuning.Gaze > 0.0 && !Layers.Shows(TEXT("gaze")))
	{
		if (!Attention.IsValid() && GetOwner())
		{
			Attention = GetOwner()->FindComponentByClass<USandboxBodyController>();
		}
		FVector PointCm = FVector::ZeroVector;
		if (Attention.IsValid() && Attention->GetLookPoint(Tuning.GazeViewerCm, PointCm, LookWhat))
		{
			LookThingSpace = Body->GetComponentTransform().InverseTransformPosition(PointCm);
			// Seen from between the eyes, in an eye's frame at a look straight ahead: z the look, x the person's left, y down.
			const FVector Way = 0.5 * (EyeFrame[0].InverseTransformPosition(LookThingSpace) + EyeFrame[1].InverseTransformPosition(LookThingSpace));
			// Fixed: a thing level with the eyes or behind them is not looked at; a centimetre before them is "in front".
			constexpr double InFrontCm = 1.0;
			if (Way.Z > InFrontCm)
			{
				bLooksAt = true;
				Target.YawDeg = FMath::RadiansToDegrees(FMath::Atan2(Way.X, Way.Z));
				Target.PitchDeg = FMath::RadiansToDegrees(FMath::Atan2(-Way.Y, FVector2D(Way.X, Way.Z).Size()));
				// Each eye turns toward the nose by the angle half the eyes' distance is seen under from the thing.
				Target.VergeDeg = FMath::RadiansToDegrees(FMath::Atan2(0.5 * FVector::Dist(EyeFrame[0].GetLocation(), EyeFrame[1].GetLocation()), Way.Size()));
				bLookAtBound = FMath::Abs(Target.YawDeg) > Tuning.GazeMaxYawDeg || FMath::Abs(Target.PitchDeg) > Tuning.GazeMaxPitchDeg;
			}
		}
	}
	const FSandboxEyeLook Look = Life.LookAt(TimeS, Base, bLooksAt, Target);
	const auto Set = [&Values](int32 Control, double To)
	{
		if (Values.IsValidIndex(Control))
		{
			Values[Control] = static_cast<float>(FMath::Clamp(To, 0.0, 1.0));
		}
	};
	for (int32 Eye = 0; Eye < 2; ++Eye)
	{
		// The left eye is on the person's left: toward the nose it turns to the right, the right eye to the left.
		const double YawDeg = Look.YawDeg + (Eye == 0 ? -Look.VergeDeg : Look.VergeDeg);
		const double LeftDeg = Eye == 0 ? EyeOutDeg : EyeInDeg;
		const double RightDeg = Eye == 0 ? EyeInDeg : EyeOutDeg;
		Set(LookControls[Eye][0], Look.PitchDeg > 0.0 ? Look.PitchDeg / EyeUpDeg : 0.0);
		Set(LookControls[Eye][1], Look.PitchDeg < 0.0 ? -Look.PitchDeg / EyeDownDeg : 0.0);
		Set(LookControls[Eye][2], YawDeg > 0.0 ? YawDeg / LeftDeg : 0.0);
		Set(LookControls[Eye][3], YawDeg < 0.0 ? -YawDeg / RightDeg : 0.0);
	}
}

double USandboxFaceRigComponent::EyePitchDeg(const TArray<float>& Values, int32 Eye) const
{
	const int32 Up = LookControls[Eye][0];
	const int32 Down = LookControls[Eye][1];
	return (Values.IsValidIndex(Up) ? Values[Up] * EyeUpDeg : 0.0) - (Values.IsValidIndex(Down) ? Values[Down] * EyeDownDeg : 0.0);
}

void USandboxFaceRigComponent::FollowWithLids(TArray<float>& Values, const double RestPitchDeg[2])
{
	if (Life.GetTuning().LidFollow <= 0.0 || !bEyesFound)
	{
		return;
	}
	for (int32 Eye = 0; Eye < 2; ++Eye)
	{
		// A lid a blink (the face's own, pain's, a key's) brings down is not held up: the follow goes by what is left open.
		double Open = Values.IsValidIndex(BlinkControls[Eye]) ? 1.0 - Values[BlinkControls[Eye]] : 1.0;
		// A raised brow has lifted the skin that lies on the lid: the lid is as far up as the follow would bring it, and with
		// both the eye stares (the expression after the photo with the brows up, filmed with the eyes on a viewer).
		double BrowRaise = 0.0;
		for (const int32 Control : BrowRaiseControls[Eye])
		{
			BrowRaise = FMath::Max(BrowRaise, Values.IsValidIndex(Control) ? static_cast<double>(Values[Control]) : 0.0);
		}
		Open *= 1.0 - FMath::Clamp(BrowRaise, 0.0, 1.0);
		const FSandboxLidFollow Follow = FSandboxFaceLife::LidFollow(Life.GetTuning(), Eye, EyePitchDeg(Values, Eye) - RestPitchDeg[Eye], Open);
		const double Add[3] = {Follow.Upper, Follow.Widen, Follow.Lower};
		for (int32 Way = 0; Way < 3; ++Way)
		{
			const int32 Control = LidControls[Eye][Way];
			if (Values.IsValidIndex(Control))
			{
				Values[Control] = static_cast<float>(FMath::Clamp(Values[Control] + Add[Way], 0.0, 1.0));
			}
		}
	}
}

void USandboxFaceRigComponent::RaisePupils(TArray<float>& Values)
{
	const double Share = Life.GetTuning().PupilAim;
	if (Share <= 0.0 || !bEyesFound)
	{
		return;
	}
	if (!bPupilsMeasured)
	{
		MeasurePupils();
	}
	for (int32 Eye = 0; Eye < 2; ++Eye)
	{
		const int32 Up = LookControls[Eye][0];
		const int32 Down = LookControls[Eye][1];
		if (!Values.IsValidIndex(Up) || !Values.IsValidIndex(Down) || PupilDownDeg[Eye] == 0.0)
		{
			continue;
		}
		const double PitchDeg = Values[Up] * EyeUpDeg - Values[Down] * EyeDownDeg + Share * PupilDownDeg[Eye];
		Values[Up] = static_cast<float>(FMath::Clamp(PitchDeg > 0.0 ? PitchDeg / EyeUpDeg : 0.0, 0.0, 1.0));
		Values[Down] = static_cast<float>(FMath::Clamp(PitchDeg < 0.0 ? -PitchDeg / EyeDownDeg : 0.0, 0.0, 1.0));
	}
}

void USandboxFaceRigComponent::MeasurePupils()
{
	bPupilsMeasured = true;
	PupilDownDeg[0] = PupilDownDeg[1] = 0.0;
	const USkeletalMesh* Mesh = Face ? Face->GetSkeletalMeshAsset() : nullptr;
	FSandboxFaceSurface Surface;
	FString Error;
	if (!Mesh || !ReadSurface(Surface, Error))
	{
		UE_LOG(LogSandbox, Warning, TEXT("face rig: the pupils are not measured, face.pupil_aim does nothing (%s)"), *Error);
		return;
	}
	const TArray<FMatrix44f>& ToBone = Mesh->GetRefBasesInvMatrix();
	for (int32 Eye = 0; Eye < 2; ++Eye)
	{
		if (!ToBone.IsValidIndex(EyeBone[Eye]))
		{
			continue;
		}
		// The eyeball's points in its joint's frame, each once, and of them those round the pupil.
		TSet<int32> Taken;
		TArray<FVector> Eyeball;
		TArray<FVector> RoundPupil;
		for (const FSandboxFaceSurface::FSection& Section : Surface.Sections)
		{
			if (!Section.Slot.StartsWith(EyeballSlots[Eye]))
			{
				continue;
			}
			for (int32 Index = Section.FirstTriangle * 3; Index < (Section.FirstTriangle + Section.NumTriangles) * 3 && Index < Surface.Indices.Num(); ++Index)
			{
				const int32 Vertex = Surface.Indices[Index];
				if (!Surface.RefPositions.IsValidIndex(Vertex) || Taken.Contains(Vertex))
				{
					continue;
				}
				Taken.Add(Vertex);
				const FVector Place(ToBone[EyeBone[Eye]].TransformPosition(Surface.RefPositions[Vertex]));
				Eyeball.Add(Place);
				const double FromMiddle = FVector2D::Distance(FVector2D(Surface.UVs[Vertex]), FVector2D(0.5, 0.5));
				if (FromMiddle >= PupilRingFrom && FromMiddle < PupilRingTo)
				{
					RoundPupil.Add(Place);
				}
			}
		}
		double DownDeg = 0.0;
		if (!FSandboxFaceLife::PupilDownDeg(Eyeball, RoundPupil, DownDeg) || FMath::Abs(DownDeg) > PupilDownMostDeg)
		{
			UE_LOG(LogSandbox, Warning, TEXT("face rig: the %s pupil of %s is not measured (%d points of the eyeball, %d round the pupil, %.2f deg): that eye is aimed by its joint"),
				Eye == 0 ? TEXT("left") : TEXT("right"), *Mesh->GetName(), Eyeball.Num(), RoundPupil.Num(), DownDeg);
			continue;
		}
		PupilDownDeg[Eye] = DownDeg;
	}
	UE_LOG(LogSandbox, Log, TEXT("face rig: the pupils of %s point %.2f (left) and %.2f (right) degrees below their joints' look"), *Mesh->GetName(),
		PupilDownDeg[0], PupilDownDeg[1]);
}

void USandboxFaceRigComponent::ApplyMaps()
{
	if (MapMaterials.IsEmpty())
	{
		return;
	}
	Rig->RigLogic->CalculateAnimatedMaps(Instance.Get());
	const TArrayView<const float> Maps = Instance->GetAnimatedMapOutputs();
	for (int32 Map = 0; Map < MapParameter.Num() && Map < Maps.Num(); ++Map)
	{
		// A material is told only of a map that changed: most of the 41 stay where they are from frame to frame.
		const float Value = Maps[Map] * MapShare[Map];
		if (MapInMaterial[Map] && Value != MapSet[Map])
		{
			for (UMaterialInstanceDynamic* Material : MapMaterials)
			{
				Material->SetScalarParameterValue(MapParameter[Map], Value);
			}
			MapSet[Map] = Value;
		}
	}
}

bool USandboxFaceRigComponent::ReadSurface(FSandboxFaceSurface& OutSurface, FString& OutError) const
{
	const USkeletalMesh* Mesh = Face ? Face->GetSkeletalMeshAsset() : nullptr;
	const FSkeletalMeshRenderData* RenderData = Mesh ? Mesh->GetResourceForRendering() : nullptr;
	if (!RenderData || RenderData->LODRenderData.IsEmpty())
	{
		OutError = TEXT("face rig: the face has no mesh data to read");
		return false;
	}
	const FSkeletalMeshLODRenderData& Data = RenderData->LODRenderData[0];
	const FPositionVertexBuffer& Positions = Data.StaticVertexBuffers.PositionVertexBuffer;
	const FStaticMeshVertexBuffer& Vertices = Data.StaticVertexBuffers.StaticMeshVertexBuffer;
	const int32 NumVertices = static_cast<int32>(Positions.GetNumVertices());
	if (NumVertices == 0 || !Positions.GetVertexData() || static_cast<int32>(Vertices.GetNumVertices()) != NumVertices || Vertices.GetNumTexCoords() == 0)
	{
		OutError = FString::Printf(TEXT("face rig: %s keeps no vertices of its finest level for the processor"), *Mesh->GetName());
		return false;
	}
	OutSurface = FSandboxFaceSurface();
	OutSurface.UVs.SetNumUninitialized(NumVertices);
	OutSurface.RefPositions.SetNumUninitialized(NumVertices);
	for (int32 Vertex = 0; Vertex < NumVertices; ++Vertex)
	{
		OutSurface.UVs[Vertex] = Vertices.GetVertexUV(Vertex, 0);
		OutSurface.RefPositions[Vertex] = Positions.VertexPosition(Vertex);
	}
	TArray<uint32> Indices;
	Data.MultiSizeIndexContainer.GetIndexBuffer(Indices);
	OutSurface.Indices.SetNumUninitialized(Indices.Num());
	for (int32 Index = 0; Index < Indices.Num(); ++Index)
	{
		OutSurface.Indices[Index] = static_cast<int32>(Indices[Index]);
	}
	// A section's material is the level's own choice of slot where the level has one (the built face draws its finest level's
	// skin in the slot "head_LOD1", not in the slot its section's index names).
	const TArray<FSkeletalMaterial>& Materials = Mesh->GetMaterials();
	const FSkeletalMeshLODInfo* LODInfo = Mesh->GetLODInfo(0);
	for (int32 SectionIndex = 0; SectionIndex < Data.RenderSections.Num(); ++SectionIndex)
	{
		const FSkelMeshRenderSection& Section = Data.RenderSections[SectionIndex];
		int32 MaterialIndex = Section.MaterialIndex;
		if (LODInfo && LODInfo->LODMaterialMap.IsValidIndex(SectionIndex) && Materials.IsValidIndex(LODInfo->LODMaterialMap[SectionIndex]))
		{
			MaterialIndex = LODInfo->LODMaterialMap[SectionIndex];
		}
		FSandboxFaceSurface::FSection& Out = OutSurface.Sections.AddDefaulted_GetRef();
		Out.Slot = Materials.IsValidIndex(MaterialIndex) ? Materials[MaterialIndex].MaterialSlotName.ToString() : FString();
		Out.FirstTriangle = static_cast<int32>(Section.BaseIndex / 3);
		Out.NumTriangles = static_cast<int32>(Section.NumTriangles);
	}
	OutSurface.MorphTargets = Mesh->GetMorphTargets().Num();
	return true;
}

bool USandboxFaceRigComponent::ReadPosed(TArray<FVector3f>& OutPositions, FString& OutError) const
{
	const USkeletalMesh* Mesh = Face ? Face->GetSkeletalMeshAsset() : nullptr;
	const FSkeletalMeshRenderData* RenderData = Mesh ? Mesh->GetResourceForRendering() : nullptr;
	if (!RenderData || RenderData->LODRenderData.IsEmpty())
	{
		OutError = TEXT("face rig: the face has no mesh data to read");
		return false;
	}
	const FSkeletalMeshLODRenderData& Data = RenderData->LODRenderData[0];
	const TArray<FMatrix44f>& RefInverse = Mesh->GetRefBasesInvMatrix();
	if (!Data.StaticVertexBuffers.PositionVertexBuffer.GetVertexData() || Data.SkinWeightVertexBuffer.GetNumVertices() == 0 ||
		PosedSpace.Num() < RefInverse.Num())
	{
		OutError = FString::Printf(TEXT("face rig: %s keeps no vertices or weights of its finest level for the processor, or is not posed yet"),
			*Mesh->GetName());
		return false;
	}
	// The engine's own skinning, by the bones this component gives the face (not by the face component's, which the animation
	// takes over a frame later).
	TArray<FMatrix44f> RefToLocal;
	RefToLocal.SetNumUninitialized(RefInverse.Num());
	for (int32 Bone = 0; Bone < RefInverse.Num(); ++Bone)
	{
		RefToLocal[Bone] = RefInverse[Bone] * FMatrix44f(PosedSpace[Bone].ToMatrixWithScale());
	}
	USkinnedMeshComponent::ComputeSkinnedPositions(Face, OutPositions, RefToLocal, Data, Data.SkinWeightVertexBuffer);
	const FTransform ToWorld = Face->GetComponentTransform();
	for (FVector3f& Position : OutPositions)
	{
		Position = FVector3f(ToWorld.TransformPosition(FVector(Position)));
	}
	return true;
}

bool USandboxFaceRigComponent::ReadSkin(FSandboxFaceSkin& OutSkin, FString& OutError) const
{
	const USkeletalMesh* Mesh = Face ? Face->GetSkeletalMeshAsset() : nullptr;
	const FSkeletalMeshRenderData* RenderData = Mesh ? Mesh->GetResourceForRendering() : nullptr;
	if (!RenderData || RenderData->LODRenderData.IsEmpty() || RenderData->LODRenderData[0].SkinWeightVertexBuffer.GetNumVertices() == 0)
	{
		OutError = TEXT("face rig: the face keeps no weights of its finest level for the processor");
		return false;
	}
	const FReferenceSkeleton& Bones = Mesh->GetRefSkeleton();
	OutSkin.Bones.Reset();
	OutSkin.Parents.Reset();
	for (int32 Bone = 0; Bone < Bones.GetNum(); ++Bone)
	{
		OutSkin.Bones.Add(Bones.GetBoneName(Bone));
		OutSkin.Parents.Add(Bones.GetParentIndex(Bone));
	}
	const FSkeletalMeshLODRenderData& Data = RenderData->LODRenderData[0];
	const FSkinWeightVertexBuffer& Weights = Data.SkinWeightVertexBuffer;
	const int32 NumVertices = static_cast<int32>(Weights.GetNumVertices());
	OutSkin.MaxInfluences = FMath::Min<int32>(Weights.GetMaxBoneInfluences(), MAX_TOTAL_INFLUENCES);
	OutSkin.InfluenceBones.Init(0, NumVertices * OutSkin.MaxInfluences);
	OutSkin.InfluenceWeights.Init(0.0f, NumVertices * OutSkin.MaxInfluences);
	for (int32 Vertex = 0; Vertex < NumVertices; ++Vertex)
	{
		// A vertex names its bones through its section's own list of them.
		int32 Section = INDEX_NONE;
		int32 InSection = INDEX_NONE;
		Data.GetSectionFromVertexIndex(Vertex, Section, InSection);
		if (!Data.RenderSections.IsValidIndex(Section))
		{
			continue;
		}
		const TArray<FBoneIndexType>& SectionBones = Data.RenderSections[Section].BoneMap;
		const FSkinWeightInfo Info = Weights.GetVertexSkinWeights(Vertex);
		for (int32 Influence = 0; Influence < OutSkin.MaxInfluences; ++Influence)
		{
			if (Info.InfluenceWeights[Influence] > 0 && SectionBones.IsValidIndex(Info.InfluenceBones[Influence]))
			{
				OutSkin.InfluenceBones[Vertex * OutSkin.MaxInfluences + Influence] = SectionBones[Info.InfluenceBones[Influence]];
				OutSkin.InfluenceWeights[Vertex * OutSkin.MaxInfluences + Influence] = Info.InfluenceWeights[Influence] / 65535.0f;
			}
		}
	}
	return true;
}

void USandboxFaceRigComponent::ReadBones(TArray<FTransform>& OutBones) const
{
	OutBones.Reset();
	if (!Face)
	{
		return;
	}
	const FTransform ToWorld = Face->GetComponentTransform();
	for (const FTransform& Bone : PosedSpace)
	{
		OutBones.Add(Bone * ToWorld);
	}
}

void USandboxFaceRigComponent::ReadControls(TMap<FString, float>& OutControls) const
{
	OutControls.Reset();
	if (!Instance || !Rig.IsValid() || !Rig->DNAReader.IsValid())
	{
		return;
	}
	const TArrayView<const float> Raw = const_cast<const FRigInstance*>(Instance.Get())->GetRawControlValues();
	for (int32 Index = 0; Index < Raw.Num(); ++Index)
	{
		if (Raw[Index] != 0.0f)
		{
			OutControls.Add(CurveName(Rig->DNAReader->GetRawControlName(static_cast<uint16>(Index))), Raw[Index]);
		}
	}
}

void USandboxFaceRigComponent::ReadControlNames(TArray<FString>& OutNames) const
{
	OutNames.Reset();
	if (!Rig.IsValid() || !Rig->DNAReader.IsValid())
	{
		return;
	}
	for (uint16 Index = 0; Index < Rig->DNAReader->GetRawControlCount(); ++Index)
	{
		OutNames.Add(CurveName(Rig->DNAReader->GetRawControlName(Index)));
	}
}

void USandboxFaceRigComponent::ReadMaps(TArray<FString>& OutNames, TArray<float>& OutValues) const
{
	OutNames.Reset();
	OutValues.Reset();
	if (!Instance || !Rig.IsValid() || !Rig->RigLogic.IsValid())
	{
		return;
	}
	// The maps are an output of their own in the rig: working them out moves no joint and no control.
	Rig->RigLogic->CalculateAnimatedMaps(Instance.Get());
	const TArrayView<const float> Maps = Instance->GetAnimatedMapOutputs();
	for (int32 Map = 0; Map < MapParameter.Num() && Map < Maps.Num(); ++Map)
	{
		OutNames.Add(MapParameter[Map].ToString());
		OutValues.Add(Maps[Map]);
	}
}

void FSandboxFacePoseProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	if (USandboxFacePoseInstance* Instance = Cast<USandboxFacePoseInstance>(InAnimInstance))
	{
		TakePosted(*Instance);
	}
}

void FSandboxFacePoseProxy::TakePosted(USandboxFacePoseInstance& From)
{
	// On the game thread. A swap: the instance keeps the proxy's last arrays to fill again, and neither side makes new ones.
	if (From.bFramePosted)
	{
		Swap(Frame, From.Frame);
		From.bFramePosted = false;
	}
	Map = From.Map;
}

void FSandboxFacePoseProxy::WorkOut()
{
	// Once a frame, wherever the engine evaluates the face (a worker thread, or the game thread). Only this proxy touches the rig's
	// instance from PreUpdate to the end of the evaluation; the component reads it again after the bones are finalised.
	if (Frame.Serial == 0 || Frame.Serial == WorkedSerial || !Frame.Logic || !Frame.Instance || !Map.IsValid())
	{
		return;
	}
	WorkedSerial = Frame.Serial;
	FRigLogic& Logic = *Frame.Logic;
	if (!Frame.Values.IsEmpty())
	{
		SANDBOX_SCOPE(FaceRigLogic);
		TArrayView<float> Raw = Frame.Instance->GetRawControlValues();
		for (int32 Index = 0; Index < Raw.Num() && Index < Frame.Values.Num(); ++Index)
		{
			Raw[Index] = Frame.Values[Index];
		}
		Logic.CalculateMLControls(Frame.Instance);
		Logic.CalculateRBFControls(Frame.Instance);
		Logic.CalculatePSDControls(Frame.Instance);
		Logic.CalculateJoints(Frame.Instance);
	}
	SANDBOX_SCOPE(FaceCompose);
	const TArrayView<const float> Delta = Frame.Instance->GetJointOutputs();
	const TArrayView<const float> Neutral = Logic.GetNeutralJointValues();
	const FSandboxFaceRigMap& Bones = *Map;
	const int32 NumBones = Bones.Parent.Num();
	const TArray<FTransform>& BodySpace = Frame.BodySpace;
	const TArray<FVector>& ExtraTranslation = Frame.Extra;
	Space.SetNum(NumBones);
	Local.SetNum(NumBones);
	for (int32 Bone = 0; Bone < NumBones; ++Bone)
	{
		const int32 Parent = Bones.Parent[Bone];
		const FTransform ParentSpace = Parent == INDEX_NONE ? FTransform::Identity : Space[Parent];
		if (Bones.BodyBone[Bone] != INDEX_NONE && BodySpace.IsValidIndex(Bones.BodyBone[Bone]))
		{
			Space[Bone] = BodySpace[Bones.BodyBone[Bone]];
			Local[Bone] = Space[Bone].GetRelativeTransform(ParentSpace);
			continue;
		}
		if (Bones.RigJoint[Bone] != INDEX_NONE && (Bones.RigJoint[Bone] + 1) * AttrsPerJoint <= Neutral.Num())
		{
			const float* N = Neutral.GetData() + Bones.RigJoint[Bone] * AttrsPerJoint;
			const float* D = Delta.GetData() + Bones.RigJoint[Bone] * AttrsPerJoint;
			Local[Bone] = FTransform(FQuat(N[3], N[4], N[5], N[6]) * FQuat(D[3], D[4], D[5], D[6]),
				FVector(N[0] + D[0], N[1] + D[1], N[2] + D[2]), FVector(N[7] + D[7], N[8] + D[8], N[9] + D[9]));
			if (!ExtraTranslation.IsEmpty())
			{
				Local[Bone].AddToTranslation(ExtraTranslation[Bone]);
			}
		}
		else
		{
			Local[Bone] = Bones.RefPose[Bone];
		}
		Space[Bone] = Local[Bone] * ParentSpace;
	}
}

bool FSandboxFacePoseProxy::Evaluate(FPoseContext& Output)
{
	WorkOut();
	Output.ResetToRefPose();
	const FBoneContainer& Container = Output.Pose.GetBoneContainer();
	for (int32 Bone = 0; Bone < Local.Num(); ++Bone)
	{
		const FCompactPoseBoneIndex Index = Container.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bone));
		if (Index != INDEX_NONE)
		{
			Output.Pose[Index] = Local[Bone];
		}
	}
	return true;
}

FAnimInstanceProxy* USandboxFacePoseInstance::CreateAnimInstanceProxy()
{
	return new FSandboxFacePoseProxy(this);
}

void USandboxFacePoseInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete InProxy;
}

bool USandboxFaceRigComponent::AskExpression(const FString& Name, const FString& Layer, double BlendS, FString& OutError)
{
	KeepRecent(Asks);
	FAsk& Ask = Asks.AddDefaulted_GetRef();
	Ask.TimeS = PosedTimeS;
	Ask.Name = Name.ToLower();
	Ask.Layer = Layer.ToLower();
	Ask.BlendS = BlendS < 0.0 ? ExpressionBlendS : BlendS;
	Ask.bTaken = Layers.Ask(Name, Layer, PosedTimeS, Ask.BlendS, Ask.Reason);
	OutError = Ask.Reason;
	return Ask.bTaken;
}

namespace
{
	// F6 of docs/face.md: the console in any session and a scenario's console event ask every face of the world posed by its rig.
	FAutoConsoleCommandWithWorldAndArgs SandboxFaceCommand(
		TEXT("Sandbox.Face"),
		TEXT("Asks the face for a named expression of Specs/face/expressions.json: Sandbox.Face <name> [seconds] takes the name's layer; Sandbox.Face none [layer] [seconds] empties a layer, or all of them; without a word it lists the names."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (!World)
			{
				UE_LOG(LogSandbox, Error, TEXT("Sandbox.Face: there is no world to ask"));
				return;
			}
			if (Args.Num() > 3)
			{
				UE_LOG(LogSandbox, Error, TEXT("Sandbox.Face: give a name, then at most a layer and a time in seconds"));
				return;
			}
			FString Layer;
			double BlendS = -1.0;
			for (int32 Index = 1; Index < Args.Num(); ++Index)
			{
				if (Args[Index].IsNumeric())
				{
					BlendS = FMath::Max(FCString::Atod(*Args[Index]), 0.0);
				}
				else
				{
					Layer = Args[Index];
				}
			}
			int32 Faces = 0;
			int32 Taken = 0;
			for (TObjectIterator<USandboxFaceRigComponent> It; It; ++It)
			{
				if (It->GetWorld() != World || !IsValid(*It))
				{
					continue;
				}
				++Faces;
				if (Args.IsEmpty())
				{
					UE_LOG(LogSandbox, Display, TEXT("Sandbox.Face: %s"), *FString::Join(It->GetLayers().GetNames(), TEXT(", ")));
					continue;
				}
				FString Reason;
				if (It->AskExpression(Args[0], Layer, BlendS, Reason))
				{
					++Taken;
				}
				else
				{
					UE_LOG(LogSandbox, Error, TEXT("Sandbox.Face: %s"), *Reason);
				}
			}
			if (Faces == 0)
			{
				UE_LOG(LogSandbox, Error, TEXT("Sandbox.Face: no face in this world is posed by its rig"));
			}
			else if (!Args.IsEmpty())
			{
				UE_LOG(LogSandbox, Display, TEXT("Sandbox.Face: %s asked of %d face(s), taken by %d"), *Args[0], Faces, Taken);
			}
		}));
}
