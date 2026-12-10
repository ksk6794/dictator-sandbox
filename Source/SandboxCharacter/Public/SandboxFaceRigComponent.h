#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Components/ActorComponent.h"
#include "SandboxFaceLayers.h"
#include "SandboxFaceLife.h"
#include "SandboxFaceReact.h"
#include "SandboxFaceRigComponent.generated.h"

class FRigInstance;
class FRigLogic;
class UMaterialInstanceDynamic;
class USandboxBodyController;
class USkeletalMesh;
class USkeletalMeshComponent;
struct FSandboxBodyEvent;
struct FSharedRigRuntimeContext;

/** One key of a face's expression over a scenario's time: the rig's raw controls (0 to 1) by name. */
struct FSandboxFaceKey
{
	double TimeS = 0.0;
	TMap<FString, double> Controls;
};

/**
 * The shares of the rig's animated maps (its wrinkle maps) that reach the skin's material, the tuning's face.wrinkle_*: All times
 * the share of a map's region. All 0: no map is worked out and no material is touched (F1 of docs/face.md).
 */
struct FSandboxFaceMapShares
{
	double All = 0.0;
	double Lids = 0.0;
	double Brows = 0.0;
	double Cheeks = 0.0;
	double Mouth = 0.0;
	double Neck = 0.0;
};

/**
 * A corrective of our own on the rig's joints, by one raw control of the rig (F4 of docs/face.md): keys by the control's value,
 * each a translation for a joint, cm, relative to its parent, added to what the rig gives. Linear between keys, nothing at 0,
 * the last key's from there on.
 */
struct FSandboxFaceCorrective
{
	FString Control;
	struct FKey
	{
		double At = 1.0;
		TMap<FName, FVector> Offsets;
	};
	TArray<FKey> Keys;
};

/** A named expression of Specs/face/expressions.json (F6 of docs/face.md): its layer and the rig's raw controls it sets. */
struct FSandboxFaceExpression
{
	FString Layer;
	TMap<FString, double> Controls;
	/** F14: how much of a flush of the skin the expression asks for, 0 to 1. */
	double Flush = 0.0;
};

/** The flush of the face's skin by the tuning's face.flush* (F14 of docs/face.md). */
struct FSandboxFaceSkinTuning
{
	/** The share of a flush that reaches the skin's material; 0: no material is touched. */
	double Flush = 0.0;
	/** What the skin's colour is multiplied by at a full flush. */
	FLinearColor FlushColour = FLinearColor::White;
	/** The lag of the flush while it grows and while it goes: the time to 63% of the way, s. */
	double RiseS = 0.0;
	double FallS = 0.0;
};

/** How the drawn face's finest level is bound to its bones, for a probe: what does not change with the pose. */
struct FSandboxFaceSkin
{
	TArray<FName> Bones;
	TArray<int32> Parents;
	/** Per vertex MaxInfluences bones of the mesh (by index into Bones) and their weights, 0 where there is none. */
	int32 MaxInfluences = 0;
	TArray<uint16> InfluenceBones;
	TArray<float> InfluenceWeights;
};

/** The drawn face's surface as its finest level has it, for a probe: what does not change with the pose. */
struct FSandboxFaceSurface
{
	/** Per vertex: its place in the skin's texture, and its place in the reference pose (the mesh's own space, cm). */
	TArray<FVector2f> UVs;
	TArray<FVector3f> RefPositions;
	/** Three vertices a triangle. */
	TArray<int32> Indices;
	/** The mesh's sections in the order of their triangles: the material slot's name, the first triangle, how many. */
	struct FSection
	{
		FString Slot;
		int32 FirstTriangle = 0;
		int32 NumTriangles = 0;
	};
	TArray<FSection> Sections;
	int32 MorphTargets = 0;
};

/** What the face's pose is composed by, fixed once its rig is made: per bone of the face, by the mesh's index (AQ-21). */
struct FSandboxFaceRigMap
{
	/** The body's bone of that name, or INDEX_NONE. */
	TArray<int32> BodyBone;
	/** The rig's joint of that name, or INDEX_NONE. */
	TArray<int32> RigJoint;
	TArray<int32> Parent;
	TArray<FTransform> RefPose;
};

/**
 * What the face component asks of the face's animation in a frame (AQ-21): the rig's raw controls, the body's bones as the body has them
 * this frame, and the correctives' translations. Its arrays are kept between frames: the component and the proxy swap two of them.
 */
struct FSandboxFaceRigFrame
{
	/** The rig and its instance, the component's: used only while the face's animation works the frame out. */
	FRigLogic* Logic = nullptr;
	FRigInstance* Instance = nullptr;
	/** The rig's raw controls; empty: the rig is not worked out again (a face long unseen) and its last outputs pose it. */
	TArray<float> Values;
	/** The body's bones in its component's space. */
	TArray<FTransform> BodySpace;
	/** Per bone of the face: what the correctives add to its translation; empty with none. */
	TArray<FVector> Extra;
	/** The component's count of frames asked for; 0: none. */
	int32 Serial = 0;
};

/**
 * The face's pose for the frame (AQ-21): RigLogic worked out on the frame's controls and each bone composed relative to its parent, in
 * Evaluate, which the engine runs on the animation's worker threads where it evaluates in parallel; the frame taken over in PreUpdate.
 */
struct FSandboxFacePoseProxy : public FAnimInstanceProxy
{
	FSandboxFacePoseProxy() = default;
	explicit FSandboxFacePoseProxy(UAnimInstance* InAnimInstance) : FAnimInstanceProxy(InAnimInstance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	/** The frame the instance holds, if one was posted since the last (a swap of their arrays). */
	void TakePosted(class USandboxFacePoseInstance& From);
	/** The rig and the bones for the frame taken, once a frame: into Local and Space. */
	void WorkOut();

	FSandboxFaceRigFrame Frame;
	TSharedPtr<const FSandboxFaceRigMap> Map;
	/** The frame last worked out. */
	int32 WorkedSerial = 0;
	/** Each bone relative to its parent, and in the face's component space; empty: the reference pose. */
	TArray<FTransform> Local;
	TArray<FTransform> Space;
};

/** A native animation instance that gives its mesh the pose USandboxFaceRigComponent asks for (no Animation Blueprint). */
UCLASS(Transient)
class SANDBOXCHARACTER_API USandboxFacePoseInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** The frame posted for the next evaluation, and whether one waits; the bones' map. */
	FSandboxFaceRigFrame Frame;
	bool bFramePosted = false;
	TSharedPtr<const FSandboxFaceRigMap> Map;

	/** The proxy on the game thread (the engine first waits for an evaluation under way). */
	FSandboxFacePoseProxy& GetPoseProxy() { return GetProxyOnGameThread<FSandboxFacePoseProxy>(); }

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;
};

/**
 * A MetaHuman face posed by its own rig (RigLogic, from the face mesh's DNA) for what a scenario asks of it: controls such as
 * "CTRL_expressions_jawOpen" keyed over time, linear between keys. The face is a copy of the mesh attached to the body at its
 * origin, a skeletal mesh posed through USandboxFacePoseInstance (so that a groom binds to it as to any face): every bone the body has is where the body's is, every other bone is the rig's (its neutral pose and what the
 * controls add) or the reference pose. Every attached face with a rig is posed by one (FScenarioStage::SpawnBody), at rest with
 * the tuning's face.* controls and a scenario's "body.face_controls" added to them (decision 278): it touches no body, no physics
 * and nothing a run measures (the bones hash is the body mesh's).
 */
UCLASS()
class SANDBOXCHARACTER_API USandboxFaceRigComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USandboxFaceRigComponent();
	virtual ~USandboxFaceRigComponent() override;

	/** Whether a mesh has a rig this component can pose it by (a MetaHuman face's DNA). */
	static bool HasRig(USkeletalMesh* InFace);

	/** False with a reason if the mesh has no rig (no DNA) or a control is not the rig's. */
	bool Init(USkeletalMeshComponent* InBody, USkeletalMesh* InFace, const TArray<FSandboxFaceKey>& InKeys, FString& OutError);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** The raw controls' values the keys give at a time. */
	void ControlsAt(double TimeS, TArray<float>& OutValues) const;

	/** The posed face, for what attaches to it (a groom). */
	USkeletalMeshComponent* GetFace() const { return Face; }

	/** The wrinkle maps' shares; before Init. */
	void SetMapShares(const FSandboxFaceMapShares& InShares) { MapShares = InShares; }
	/** The joints' correctives, each times a share; before Init. A control or a joint that is not the rig's fails Init. */
	void SetCorrectives(const TArray<FSandboxFaceCorrective>& InCorrectives, double InShare)
	{
		Correctives = InCorrectives;
		CorrectiveShare = InShare;
	}

	/**
	 * The named expressions the face may be asked for, their layers in order, and the time of a change when an ask gives none;
	 * before Init. A control that is not the rig's fails Init.
	 */
	void SetExpressions(const TArray<FString>& InLayers, const TMap<FString, FSandboxFaceExpression>& InExpressions, double InBlendS)
	{
		ExpressionLayers = InLayers;
		ExpressionSpecs = InExpressions;
		ExpressionBlendS = InBlendS;
	}
	/**
	 * Asks the face for a named expression, added over its rest and a scenario's keys (FSandboxFaceLayers::Ask); BlendS under 0:
	 * the time given to SetExpressions. False with a reason for a name or a layer that is not known. Every ask is kept.
	 */
	bool AskExpression(const FString& Name, const FString& Layer, double BlendS, FString& OutError);
	/**
	 * What the face does by itself (F11 of docs/face.md: its blinks) and the seed its pauses are drawn by; before Init. A blink
	 * shuts what the rest, the keys and the layers leave open of the lids, by its share.
	 */
	void SetLife(const FSandboxFaceLifeTuning& InTuning, int32 InSeed) { Life.Reset(InSeed, InTuning); }
	/** Another seed for the same life, from the face's time 0: a session's, told to a character as it is put into the world. */
	void SetLifeSeed(int32 InSeed) { Life.Reset(InSeed, Life.GetTuning()); }
	const FSandboxFaceLife& GetLife() const { return Life; }
	/**
	 * How the face answers what happens to the body (F12 of docs/face.md); before Init. With its share over 0 the face listens to
	 * the body's events and to what its perception makes of a blow, and asks its own layers for pain, fright, a wince and
	 * effort; the body is only heard and read.
	 */
	void SetReact(const FSandboxFaceReactTuning& InTuning) { React.Reset(InTuning); }
	/**
	 * The skin's flush (F14 of docs/face.md); before Init. With a share the face's skin materials are made dynamic and told the
	 * flush the layers' expressions ask for, lagged. A share that reaches no material fails Init.
	 */
	void SetSkin(const FSandboxFaceSkinTuning& InTuning) { Skin = InTuning; }
	/** The flush the skin shows now and the most it showed, 0 to 1 (before the tuning's share). */
	bool HasFlush() const { return !SkinMaterials.IsEmpty(); }
	double GetFlush() const { return FlushNow; }
	double GetFlushMax() const { return FlushMax; }
	const FSandboxFaceReact& GetReact() const { return React; }
	/** An answer of the face to the body, as it was asked of the layers. */
	struct FReaction
	{
		double TimeS = 0.0;
		FString Name;
		FString Layer;
		double Share = 0.0;
		FString Why;
		bool bTaken = false;
	};
	const TArray<FReaction>& GetReactions() const { return Reactions; }
	/** F11, step 2: what the eyes looked at over the face's life, for a result file. */
	struct FGazeTally
	{
		/** Poses with a thing to look at, and of them those where the thing lay beyond the eyes' bounds. */
		int32 Frames = 0;
		int32 AtBoundFrames = 0;
		/**
		 * Over the poses with the thing within the bounds, the angle between where a posed eye points and the way from it to the
		 * thing, both eyes' mean, deg: its sum and its largest. It holds the eyes' small moves and the time they take to turn.
		 * With face.pupil_aim an eye points, by height, where its pupil does (by that share), and to a side where its joint does.
		 */
		double ErrorSumDeg = 0.0;
		double ErrorMaxDeg = 0.0;
		/** What the eyes are on in the pose last worked out ("gaze", "viewer"), or none. */
		FName On;
	};
	const FGazeTally& GetGaze() const { return Gaze; }
	/** Decision 418: whether the pupils were measured (only with face.pupil_aim over 0), and how far each points below its joint's look, deg: left, right. */
	bool HasPupils() const { return bPupilsMeasured; }
	double GetPupilDownDeg(int32 Eye) const { return Eye >= 0 && Eye < 2 ? PupilDownDeg[Eye] : 0.0; }
	/** An ask as it was taken or refused, at the time of the pose it was made after. */
	struct FAsk
	{
		double TimeS = 0.0;
		FString Name;
		FString Layer;
		double BlendS = 0.0;
		bool bTaken = false;
		FString Reason;
	};
	const TArray<FAsk>& GetAsks() const { return Asks; }
	const FSandboxFaceLayers& GetLayers() const { return Layers; }

	// What a probe reads of the posed face (FSandboxFaceProbe). Each reads only: no bone, no material and no body is written to.

	/** The surface of the face's finest level of detail. False with a reason if the mesh keeps none of it for the processor. */
	bool ReadSurface(FSandboxFaceSurface& OutSurface, FString& OutError) const;
	/**
	 * Where each vertex of that surface is in the world, cm, for the pose last worked out: the engine's own skinning on the
	 * processor by this component's bones, which are the ones the drawn face is given (the face has no morph target).
	 */
	bool ReadPosed(TArray<FVector3f>& OutPositions, FString& OutError) const;
	/** The bones and the weights of that surface's vertices. */
	bool ReadSkin(FSandboxFaceSkin& OutSkin, FString& OutError) const;
	/** Where each bone is in the world for the pose last worked out. */
	void ReadBones(TArray<FTransform>& OutBones) const;
	/** The rig's raw controls that are not 0 in the pose last worked out, by their curve names. */
	void ReadControls(TMap<FString, float>& OutControls) const;
	/** Every raw control of the rig by the name a scenario gives it, in the rig's order (Tools\face-match.ps1 checks its guesses by them). */
	void ReadControlNames(TArray<FString>& OutNames) const;
	/** The rig's animated maps for the pose last worked out, by the names of the material's scalars, whatever the shares are. */
	void ReadMaps(TArray<FString>& OutNames, TArray<float>& OutValues) const;

private:
	/**
	 * The face's controls for a time on the game thread, and the frame they make posted to the face's animation (AQ-21). bNow: worked
	 * out at once on the game thread (Init, before the face has evaluated); else by the animation, the pose then taken in TakePosedFace.
	 */
	void Pose(double TimeS, bool bNow = false);
	/** The face's bones have been evaluated (the mesh's OnBoneTransformsFinalized, on the game thread): the posed bones taken in. */
	void TakePosedFace();
	/** What reads the posed bones on the game thread: the gaze's tally and the rig's maps (bRigWorked: the rig was worked out). */
	void FinishPose(bool bRigWorked);
	/**
	 * F11, step 2: turns the look's controls in Values to where the face's life has the eyes: toward the point the body's attention
	 * is on (USandboxBodyController::GetLookPoint), with the eyes' small moves. Nothing with face.gaze and face.darts at 0.
	 */
	void LookWithEyes(double TimeS, TArray<float>& Values);
	/** Decision 418: each eye turned up by the share of what its pupil points below its joint's look, whatever aimed the eye. */
	void RaisePupils(TArray<float>& Values);
	/** How far the look's controls in Values have an eye turned up (down: negative), deg. */
	double EyePitchDeg(const TArray<float>& Values, int32 Eye) const;
	/**
	 * Decision 428: the lids of each eye follow it as far as it is turned up over RestPitchDeg, where the pose's own keys have
	 * it: added to the upper lid's raise, the widening and the lower lid's raise in Values. Nothing with face.lid_follow at 0,
	 * nothing of it on a lid a blink brings down, and less by as much as the eye's brow is raised (a raised brow has lifted
	 * the skin over the lid already: with both the eye stares).
	 */
	void FollowWithLids(TArray<float>& Values, const double RestPitchDeg[2]);
	/** Each eyeball's pupil against its joint's look, read from the face mesh in its reference pose; once. */
	void MeasurePupils();
	/** F12: what the body told since the last pose, as asks of the layers. */
	void ReactToBody(double TimeS);
	void HearBody(const FSandboxBodyEvent& Event);
	/** The rig's maps into the skin's materials, for the pose just worked out; only with a share. */
	void ApplyMaps();
	/** F14: the flush asked for at a time into the skin's materials, lagged; only with a share. */
	void ApplySkin(double TimeS, double Asked);

	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> Face;

	TSharedPtr<FSharedRigRuntimeContext> Rig;
	/** Deletes the rig's instance where its type is known (RigLogic stays the module's private dependency, AQ-6). */
	struct FRigInstanceDeleter
	{
		void operator()(FRigInstance* InInstance) const;
	};
	TUniquePtr<FRigInstance, FRigInstanceDeleter> Instance;
	/** Per key, per raw control of the rig: its value (unset controls 0). */
	TArray<TArray<float>> KeyValues;
	TArray<double> KeyTimes;
	/** Per bone of the face: the body's bone of that name, or INDEX_NONE. */
	TArray<int32> BodyBone;
	/** Per bone of the face: the rig's joint of that name, or INDEX_NONE. */
	TArray<int32> RigJoint;
	double StartS = -1.0;
	/** AQ-21: the bones' map the face's animation composes by; the controls of the frame, kept between frames. */
	TSharedPtr<const FSandboxFaceRigMap> BoneMap;
	TArray<float> ControlValues;
	/** The frames posted, the one whose pose is awaited from the face's animation, and whether its rig was worked out (seen). */
	int32 PostedSerial = 0;
	int32 AwaitedSerial = 0;
	bool bAwaitedRig = false;

	FSandboxFaceMapShares MapShares;
	/**
	 * Per animated map of the rig: the material's scalar of its name, its share (All times its region's), and whether a material
	 * has a scalar of that name (the rig has each map twice, for the relief and for the colour, 82 in all; the MetaHuman's skin
	 * takes the 41 named for the relief for both).
	 */
	TArray<FName> MapParameter;
	TArray<float> MapShare;
	TArray<bool> MapInMaterial;
	/** Per animated map: the value last given to the materials (they begin at 0). */
	TArray<float> MapSet;
	/** The face's materials that have the maps' scalars, each made dynamic once, when a share is first above 0. */
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> MapMaterials;
	/** F14: the face's materials that have the skin's colour multiply, each dynamic. */
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> SkinMaterials;
	FSandboxFaceSkinTuning Skin;
	/** The flush now, the most it was, what the materials were last told, and the time it was last moved at (under 0: never). */
	double FlushNow = 0.0;
	double FlushMax = 0.0;
	float FlushSet = 0.0f;
	double FlushTimeS = -1.0;
	/** Per bone of the face: where the pose last worked out has it, in the component's space. */
	TArray<FTransform> PosedSpace;

	TArray<FSandboxFaceCorrective> Correctives;
	double CorrectiveShare = 0.0;
	/** A corrective by the rig's indices: its control, and per key its value and each bone's translation. */
	struct FResolvedCorrective
	{
		int32 Control = INDEX_NONE;
		TArray<double> At;
		TArray<TArray<TPair<int32, FVector>>> Offsets;
	};
	TArray<FResolvedCorrective> ResolvedCorrectives;

	TArray<FString> ExpressionLayers;
	TMap<FString, FSandboxFaceExpression> ExpressionSpecs;
	double ExpressionBlendS = 0.0;
	FSandboxFaceLayers Layers;
	FSandboxFaceLife Life;
	/** The blink's two raw controls of the rig, or INDEX_NONE on a rig without them. */
	int32 BlinkControls[2] = {INDEX_NONE, INDEX_NONE};
	/** The look's raw controls per eye (the left, the right): up, down, to the person's left, to the right. */
	int32 LookControls[2][4] = {{INDEX_NONE, INDEX_NONE, INDEX_NONE, INDEX_NONE}, {INDEX_NONE, INDEX_NONE, INDEX_NONE, INDEX_NONE}};
	/** The lids' raw controls per eye (the left, the right) that follow the eye: the upper lid up, the eye widened, the lower lid up. */
	int32 LidControls[2][3] = {{INDEX_NONE, INDEX_NONE, INDEX_NONE}, {INDEX_NONE, INDEX_NONE, INDEX_NONE}};
	/** The raw controls per eye (the left, the right) that raise its brow, the inner end and the outer: the follow gives way to them. */
	int32 BrowRaiseControls[2][2] = {{INDEX_NONE, INDEX_NONE}, {INDEX_NONE, INDEX_NONE}};
	/**
	 * Per eye: its bone; the nearest bone above it that the body has (both by the face's index); and the eye's frame at a look
	 * straight ahead relative to that bone, the rig's neutral pose down the chain: its z the look, its x the person's left, its
	 * y down. bEyesFound: the rig has all of it.
	 */
	int32 EyeBone[2] = {INDEX_NONE, INDEX_NONE};
	int32 EyeAnchor[2] = {INDEX_NONE, INDEX_NONE};
	FTransform EyeZero[2];
	bool bEyesFound = false;
	double PupilDownDeg[2] = {0.0, 0.0};
	bool bPupilsMeasured = false;
	/** The body's controller, asked where its attention is; found when first needed. */
	TWeakObjectPtr<const USandboxBodyController> Attention;
	/** The thing looked at in the pose being worked out, in the component's space, and whether it lies beyond the eyes' bounds. */
	bool bLooksAt = false;
	bool bLookAtBound = false;
	FVector LookThingSpace = FVector::ZeroVector;
	FName LookWhat;
	FGazeTally Gaze;
	FSandboxFaceReact React;
	/**
	 * The face's own answers to the body are layers of their own, with the same expressions, added over the asked ones: pain
	 * over an expression Sandbox.Face asked for leaves that expression where it was when the pain is gone.
	 */
	FSandboxFaceLayers Answers;
	TArray<FReaction> Reactions;
	/** Whether the face listens to the body's events yet, and how many blows the body had seen coming at the last pose. */
	bool bHearsBody = false;
	int32 BlowsSeen = 0;
	TArray<FAsk> Asks;
	/** The time of the pose last worked out, since the face's first: where an ask's change begins. */
	double PosedTimeS = 0.0;
};
