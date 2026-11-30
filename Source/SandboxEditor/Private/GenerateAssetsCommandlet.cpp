#include "GenerateAssetsCommandlet.h"

#include "AnimationRuntime.h"
#include "Engine/SkeletalMesh.h"
#include "HAL/FileManager.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "PhysicsAssetGenerator.h"
#include "PhysicsAssetSpec.h"
#include "RoomGenerator.h"
#include "Misc/Parse.h"
#include "SandboxCore.h"
#include "SandboxJson.h"

int32 UGenerateAssetsCommandlet::Main(const FString& Params)
{
	FString ResultPath;
	if (!FParse::Value(*Params, TEXT("Result="), ResultPath))
	{
		ResultPath = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Tools"), TEXT("gen-assets.json"));
	}
	ResultPath = FPaths::ConvertRelativePathToFull(ResultPath);

	// -DumpBones=<mesh> writes that skeletal mesh's reference pose to the result file and generates nothing: every bone with its
	// parent and its place and turn in the mesh's space (the floor at z = 0), which editor Python cannot read (a MetaHuman's
	// skeleton asset is shared by every body; only the mesh has its own proportions). For measuring a body (FR-66).
	FString DumpMesh;
	if (FParse::Value(*Params, TEXT("DumpBones="), DumpMesh))
	{
		const USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, *DumpMesh);
		if (!Mesh)
		{
			UE_LOG(LogSandbox, Error, TEXT("GenerateAssets: cannot load the mesh '%s'"), *DumpMesh);
			return 1;
		}
		const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton();
		TArray<FTransform> ComponentSpace;
		FAnimationRuntime::FillUpComponentSpaceTransforms(Skeleton, Skeleton.GetRefBonePose(), ComponentSpace);
		TArray<TSharedPtr<FJsonValue>> Bones;
		for (int32 Index = 0; Index < ComponentSpace.Num(); ++Index)
		{
			const TSharedRef<FJsonObject> Bone = MakeShared<FJsonObject>();
			Bone->SetStringField(TEXT("name"), Skeleton.GetBoneName(Index).ToString());
			const int32 Parent = Skeleton.GetParentIndex(Index);
			Bone->SetStringField(TEXT("parent"), Parent == INDEX_NONE ? FString() : Skeleton.GetBoneName(Parent).ToString());
			Bone->SetArrayField(TEXT("location_cm"), SandboxJson::VectorToArray(ComponentSpace[Index].GetLocation()));
			const FQuat Turn = ComponentSpace[Index].GetRotation();
			Bone->SetArrayField(TEXT("quat"), {MakeShared<FJsonValueNumber>(Turn.X), MakeShared<FJsonValueNumber>(Turn.Y),
				MakeShared<FJsonValueNumber>(Turn.Z), MakeShared<FJsonValueNumber>(Turn.W)});
			Bones.Add(MakeShared<FJsonValueObject>(Bone));
		}
		const TSharedRef<FJsonObject> Dump = MakeShared<FJsonObject>();
		Dump->SetBoolField(TEXT("ok"), true);
		Dump->SetStringField(TEXT("mesh"), DumpMesh);
		Dump->SetArrayField(TEXT("bones"), Bones);
		const FBox Bounds = Mesh->GetImportedBounds().GetBox();
		Dump->SetArrayField(TEXT("bounds_min_cm"), SandboxJson::VectorToArray(Bounds.Min));
		Dump->SetArrayField(TEXT("bounds_max_cm"), SandboxJson::VectorToArray(Bounds.Max));
		FString DumpError;
		if (!SandboxJson::SaveObject(ResultPath, Dump, DumpError))
		{
			UE_LOG(LogSandbox, Error, TEXT("GenerateAssets: %s"), *DumpError);
			return 2;
		}
		UE_LOG(LogSandbox, Display, TEXT("GenerateAssets: the reference pose of %s (%d bones) written to %s"), *DumpMesh, Bones.Num(), *ResultPath);
		return 0;
	}

	// -Force regenerates everything, including maps that are newer than their spec.
	const bool bForce = FParse::Param(*Params, TEXT("Force"));

	TArray<TSharedPtr<FJsonValue>> Generated;
	TArray<TSharedPtr<FJsonValue>> UpToDate;
	TArray<TSharedPtr<FJsonValue>> Errors;

	// Physics assets: one per Specs/physics/*.json.
	for (const FString& SpecFile : FPhysicsAssetSpec::FindSpecFiles())
	{
		FPhysicsAssetSpec Spec;
		FString Error;
		if (!FPhysicsAssetSpec::LoadFile(SpecFile, Spec, Error) || !FPhysicsAssetGenerator::Generate(Spec, Error))
		{
			UE_LOG(LogSandbox, Error, TEXT("GenerateAssets: %s"), *Error);
			Errors.Add(MakeShared<FJsonValueString>(Error));
			continue;
		}
		UE_LOG(LogSandbox, Display, TEXT("GenerateAssets: %s (%d bodies) from %s"), *Spec.OutputPath, Spec.Bodies.Num(), *SpecFile);
		Generated.Add(MakeShared<FJsonValueString>(Spec.OutputPath));
	}

	// Room maps: one per Specs/rooms/*.json. Saved unlit; Tools/bake-lighting.ps1 builds the lightmaps.
	for (const FString& SpecFile : FRoomSpec::FindSpecFiles())
	{
		FRoomSpec Spec;
		FString Error;
		if (!FRoomSpec::LoadFile(SpecFile, Spec, Error))
		{
			UE_LOG(LogSandbox, Error, TEXT("GenerateAssets: %s"), *Error);
			Errors.Add(MakeShared<FJsonValueString>(Error));
			continue;
		}

		// Regenerating a map discards its baked lighting, so a map newer than its spec is left alone.
		const FString MapFile = FPackageName::LongPackageNameToFilename(Spec.OutputPath, FPackageName::GetMapPackageExtension());
		const FDateTime MapTime = IFileManager::Get().GetTimeStamp(*MapFile);
		if (!bForce && MapTime != FDateTime::MinValue() && MapTime >= IFileManager::Get().GetTimeStamp(*SpecFile))
		{
			UE_LOG(LogSandbox, Display, TEXT("GenerateAssets: %s is up to date"), *Spec.OutputPath);
			UpToDate.Add(MakeShared<FJsonValueString>(Spec.OutputPath));
			continue;
		}

		if (!FRoomGenerator::Generate(Spec, Error))
		{
			UE_LOG(LogSandbox, Error, TEXT("GenerateAssets: %s"), *Error);
			Errors.Add(MakeShared<FJsonValueString>(Error));
			continue;
		}
		UE_LOG(LogSandbox, Display, TEXT("GenerateAssets: %s from %s"), *Spec.OutputPath, *SpecFile);
		Generated.Add(MakeShared<FJsonValueString>(Spec.OutputPath));
	}

	const TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();
	Result->SetBoolField(TEXT("ok"), Errors.Num() == 0);
	Result->SetArrayField(TEXT("generated"), Generated);
	Result->SetArrayField(TEXT("up_to_date"), UpToDate);
	Result->SetArrayField(TEXT("errors"), Errors);

	FString Error;
	if (!SandboxJson::SaveObject(ResultPath, Result, Error))
	{
		UE_LOG(LogSandbox, Error, TEXT("GenerateAssets: %s"), *Error);
		return 2;
	}

	UE_LOG(LogSandbox, Display, TEXT("GenerateAssets: %d asset(s) generated, %d error(s). Result: %s"), Generated.Num(), Errors.Num(), *ResultPath);
	return Errors.Num() == 0 ? 0 : 1;
}
