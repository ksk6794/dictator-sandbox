#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "SandboxBoneFacts.h"

namespace
{
	const EAutomationTestFlags BoneFactsTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	/** The body's own names, the bones beside them a mesh has, and names of another case or none. */
	const TCHAR* const BoneFactsNames[] = {
		TEXT("pelvis"), TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03"), TEXT("spine_04"), TEXT("spine_05"), TEXT("neck_01"),
		TEXT("neck_02"), TEXT("head"), TEXT("clavicle_l"), TEXT("clavicle_r"), TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"),
		TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"), TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"), TEXT("ball_l"),
		TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r"), TEXT("ball_r"), TEXT("lowerarm_twist_01_l"), TEXT("clavicle_pec_r"),
		TEXT("thigh_twist_01_r"), TEXT("index_01_l"), TEXT("Head"), TEXT("HAND_R"), TEXT("Spine_03"), TEXT("root"), TEXT("ik_foot_l"),
		TEXT("FACIAL_C_FacialRoot"), TEXT("None") };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoneFactsSameAsNamesTest, "DictatorSandbox.Body.BoneFacts.SameAsTheNamesTests", BoneFactsTestFlags)
bool FBoneFactsSameAsNamesTest::RunTest(const FString& Parameters)
{
	// Each fact against the test the controller made on the name before AQ-2, written out here as it was.
	for (const TCHAR* Raw : BoneFactsNames)
	{
		const FName Bone(Raw);
		const FString Name = Bone.ToString();
		const FSandboxBoneFacts Facts = FSandboxBoneFacts::Of(Bone);
		const FString What = FString::Printf(TEXT("'%s'"), *Name);
		TestEqual(What + TEXT(" group"), static_cast<int32>(Facts.Group), static_cast<int32>(FSandboxBodyTuning::GroupOfBone(Bone)));
		TestEqual(What + TEXT(" left"), Facts.Side == 0, Name.EndsWith(TEXT("_l")));
		TestEqual(What + TEXT(" right"), Facts.Side == 1, Name.EndsWith(TEXT("_r")));
		TestEqual(What + TEXT(" hand or forearm"), Facts.bHandOrForearm, Name.StartsWith(TEXT("hand")) || Name.StartsWith(TEXT("lowerarm")));
		TestEqual(What + TEXT(" spine or neck"), Facts.bSpineOrNeck, Name.StartsWith(TEXT("spine")) || Name.StartsWith(TEXT("neck")));
		TestEqual(What + TEXT(" arm chain"), Facts.bArmChain, Name.StartsWith(TEXT("clavicle")) || Name.StartsWith(TEXT("upperarm")) ||
			Name.StartsWith(TEXT("lowerarm")) || Name.StartsWith(TEXT("hand")));
		TestEqual(What + TEXT(" leg segment"), Facts.bLegSegment, Name.StartsWith(TEXT("thigh_")) || Name.StartsWith(TEXT("calf_")) ||
			Name.StartsWith(TEXT("foot_")) || Name.StartsWith(TEXT("ball_")));
		TestEqual(What + TEXT(" foot"), Facts.bFootPrefix, Name.StartsWith(TEXT("foot")));
		int32 PoseJoint = INDEX_NONE;
		for (int32 Joint = 0; Joint < SandboxPoseJointCount; ++Joint)
		{
			if (FCString::Strcmp(SandboxPoseJoints[Joint], *Name) == 0)
			{
				PoseJoint = Joint;
				break;
			}
		}
		TestEqual(What + TEXT(" pose joint"), static_cast<int32>(Facts.PoseJoint), PoseJoint);
		FSandboxBodyTuning Tuning;
		const FSandboxJointScale* Scale = Tuning.JointScale(Bone);
		TestTrue(What + TEXT(" joint kind"), Tuning.JointScaleOfKind(Facts.JointKind) == Scale);
		const uint8 Limb = Name.StartsWith(TEXT("clavicle_")) || Name.StartsWith(TEXT("upperarm_")) ? 1 : Name.StartsWith(TEXT("thigh_")) ? 2 : 0;
		TestEqual(What + TEXT(" start limb"), static_cast<int32>(Facts.StartLimb), static_cast<int32>(Limb));
		const uint8 Trunk = Name.StartsWith(TEXT("neck_")) || Name == TEXT("head") ? 6 :
			Name == TEXT("spine_03") || Name == TEXT("spine_04") || Name == TEXT("spine_05") ? 5 :
			Name == TEXT("spine_01") || Name == TEXT("spine_02") ? 4 : 0;
		TestEqual(What + TEXT(" start trunk"), static_cast<int32>(Facts.StartTrunk), static_cast<int32>(Trunk));
	}
	TestTrue(TEXT("the knee's pose joint"), FSandboxBoneFacts::Of(TEXT("calf_l")).PoseJoint >= 0);
	TestEqual(TEXT("a name of another case is no pose joint"), static_cast<int32>(FSandboxBoneFacts::Of(TEXT("CALF_L")).PoseJoint),
		static_cast<int32>(INDEX_NONE));
	return true;
}

namespace
{
	/** The source with its comments, string literals and character literals blanked out (their length kept), so that what is
	 *  left is code alone. */
	FString CodeOnly(const FString& Source)
	{
		FString Out = Source;
		TCHAR* Text = Out.GetCharArray().GetData();
		const int32 Length = Out.Len();
		for (int32 At = 0; At < Length; ++At)
		{
			if (Text[At] == TEXT('/') && At + 1 < Length && Text[At + 1] == TEXT('/'))
			{
				for (; At < Length && Text[At] != TEXT('\n'); ++At)
				{
					Text[At] = TEXT(' ');
				}
			}
			else if (Text[At] == TEXT('/') && At + 1 < Length && Text[At + 1] == TEXT('*'))
			{
				for (; At < Length && !(Text[At] == TEXT('*') && At + 1 < Length && Text[At + 1] == TEXT('/')); ++At)
				{
					Text[At] = Text[At] == TEXT('\n') ? TEXT('\n') : TEXT(' ');
				}
				if (At + 1 < Length)
				{
					Text[At] = TEXT(' ');
					Text[At + 1] = TEXT(' ');
					++At;
				}
			}
			else if (Text[At] == TEXT('"') || Text[At] == TEXT('\''))
			{
				const TCHAR Quote = Text[At];
				for (++At; At < Length && Text[At] != Quote; ++At)
				{
					if (Text[At] == TEXT('\\') && At + 1 < Length)
					{
						Text[At] = TEXT(' ');
						++At;
					}
					Text[At] = TEXT(' ');
				}
			}
		}
		return Out;
	}

	/** The body of a function of a class (the controller or a behaviour) defined at the start of a line, its braces included; empty if not found. */
	FString FunctionBody(const FString& Code, const FString& Owner, const FString& Function)
	{
		const FString Signature = FString::Printf(TEXT("%s::%s("), *Owner, *Function);
		int32 From = 0;
		while (true)
		{
			const int32 At = Code.Find(Signature, ESearchCase::CaseSensitive, ESearchDir::FromStart, From);
			if (At == INDEX_NONE)
			{
				return FString();
			}
			int32 LineStart = At;
			while (LineStart > 0 && Code[LineStart - 1] != TEXT('\n'))
			{
				--LineStart;
			}
			From = At + Signature.Len();
			if (LineStart < At && Code[LineStart] != TEXT('\t') && Code[LineStart] != TEXT(' '))
			{
				const int32 Open = Code.Find(TEXT("\n{"), ESearchCase::CaseSensitive, ESearchDir::FromStart, At);
				if (Open == INDEX_NONE)
				{
					return FString();
				}
				int32 Depth = 0;
				for (int32 Index = Open + 1; Index < Code.Len(); ++Index)
				{
					Depth += Code[Index] == TEXT('{') ? 1 : Code[Index] == TEXT('}') ? -1 : 0;
					if (Depth == 0)
					{
						return Code.Mid(Open + 1, Index - Open);
					}
				}
				return FString();
			}
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoneFactsNoStringsInTickTest, "DictatorSandbox.Body.BoneFacts.NoNameWorkInTheTick", BoneFactsTestFlags)
bool FBoneFactsNoStringsInTickTest::RunTest(const FString& Parameters)
{
	// AQ-2's acceptance: the functions every contact and every tick go through make no string of a bone's name, but in a statement
	// that logs, changes the state or gives a reason (what happens once, with the event it tells of).
	// (AQ-11: a function that moved to a behaviour is read in the behaviour's file: the cover's measure, the fall's crouch, the carry's aim;
	// the audit's point 9: the contacts felt, FSandboxBodyFeel's Frame and OnHit; the clips', FSandboxBodyClips's StartPartOf; the pose's, FSandboxBodyPose's.)
	struct FWhere
	{
		const TCHAR* File;
		const TCHAR* Owner;
		const TCHAR* Function;
	};
	const TCHAR* const Controller = TEXT("SandboxBody/Private/SandboxBodyController.cpp");
	const TCHAR* const Own = TEXT("USandboxBodyController");
	const FWhere Functions[] = { { TEXT("SandboxBody/Private/SandboxBodyFeel.cpp"), TEXT("FSandboxBodyFeel"), TEXT("OnHit") },
		{ TEXT("SandboxBody/Private/SandboxBodyFeel.cpp"), TEXT("FSandboxBodyFeel"), TEXT("Frame") }, { TEXT("SandboxBody/Private/SandboxBodyPose.cpp"), TEXT("FSandboxBodyPose"), TEXT("ScaleSideTurns") },
		{ TEXT("SandboxBody/Private/SandboxBodyClips.cpp"), TEXT("FSandboxBodyClips"), TEXT("StartPartOf") }, { TEXT("SandboxBody/Private/Behaviours/SandboxCarryAim.cpp"), TEXT("FSandboxCarryAim"), TEXT("Update") }, { TEXT("SandboxBody/Private/SandboxBodyPose.cpp"), TEXT("FSandboxBodyPose"), TEXT("UpdatePoseTurns") },
		{ TEXT("SandboxBody/Private/Behaviours/SandboxCover.cpp"), TEXT("FSandboxCover"), TEXT("Measure") }, { TEXT("SandboxBody/Private/Behaviours/SandboxFall.cpp"), TEXT("FSandboxFall"), TEXT("ChooseCrouchPropSide") },
		{ Controller, Own, TEXT("TrunkForward") }, { Controller, Own, TEXT("IsFromFront") } };
	TMap<FString, FString> Codes;
	const TCHAR* const Banned[] = { TEXT("ToString("), TEXT("ToLower("), TEXT("Printf("), TEXT("GroupOfBone("), TEXT("JointScale(") };
	// (A line built for the log, "Line +=", is logging too: the lead's line, a tenth of a second apart.)
	const TCHAR* const Allowed[] = { TEXT("Line +="), TEXT("UE_LOG("), TEXT("EnterState("), TEXT("DropClipLead("), TEXT("GiveUpGetUp("), TEXT("Why ="),
		TEXT("Reason ="), TEXT("OutError =") };
	for (const FWhere& Where : Functions)
	{
		const TCHAR* const Function = Where.Function;
		if (!Codes.Contains(Where.File))
		{
			const FString Path = FPaths::Combine(FPaths::GameSourceDir(), Where.File);
			FString Source;
			if (!FFileHelper::LoadFileToString(Source, *Path))
			{
				AddError(FString::Printf(TEXT("cannot read %s"), *Path));
				return false;
			}
			Codes.Add(Where.File, CodeOnly(Source));
		}
		const FString Body = FunctionBody(Codes[Where.File], Where.Owner, Function);
		if (!TestFalse(FString::Printf(TEXT("%s::%s is found in %s"), Where.Owner, Function, Where.File), Body.IsEmpty()))
		{
			continue;
		}
		// Statements: split at a semicolon, an opening or a closing brace outside parentheses.
		FString Statement;
		int32 Depth = 0;
		for (const TCHAR Char : Body)
		{
			Depth += Char == TEXT('(') ? 1 : Char == TEXT(')') ? -1 : 0;
			if (Depth == 0 && (Char == TEXT(';') || Char == TEXT('{') || Char == TEXT('}')))
			{
				bool bBanned = false;
				for (const TCHAR* Token : Banned)
				{
					bBanned = bBanned || Statement.Contains(Token, ESearchCase::CaseSensitive);
				}
				bool bAllowed = false;
				for (const TCHAR* Token : Allowed)
				{
					bAllowed = bAllowed || Statement.Contains(Token, ESearchCase::CaseSensitive);
				}
				if (bBanned && !bAllowed)
				{
					AddError(FString::Printf(TEXT("%s works on a name in the tick: %s"), Function, *Statement.TrimStartAndEnd().Left(200)));
				}
				Statement.Reset();
				continue;
			}
			Statement.AppendChar(Char);
		}
	}
	return true;
}

#endif
