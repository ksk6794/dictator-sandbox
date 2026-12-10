#include "SandboxFaceProbe.h"

#include "Components/SkeletalMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "SandboxJson.h"
#include "Serialization/MemoryWriter.h"

bool FSandboxFaceProbe::Begin(const USandboxFaceRigComponent& Face, FString& OutError)
{
	Moments.Reset();
	MapNames.Reset();
	if (!Face.ReadSurface(Surface, OutError))
	{
		Surface = FSandboxFaceSurface();
		return false;
	}
	if (!Face.ReadSkin(Skin, OutError))
	{
		Surface = FSandboxFaceSurface();
		return false;
	}
	const USkeletalMeshComponent* Component = Face.GetFace();
	MeshName = Component && Component->GetSkeletalMeshAsset() ? Component->GetSkeletalMeshAsset()->GetPathName() : FString();
	return true;
}

bool FSandboxFaceProbe::AddMoment(const USandboxFaceRigComponent& Face, double TimeS, const FString& Label, FString& OutError)
{
	FMoment Moment;
	Moment.TimeS = TimeS;
	Moment.Label = Label;
	if (!Face.ReadPosed(Moment.Positions, OutError))
	{
		return false;
	}
	if (Moment.Positions.Num() != Surface.UVs.Num())
	{
		OutError = FString::Printf(TEXT("face probe: %d posed vertices for the surface's %d"), Moment.Positions.Num(), Surface.UVs.Num());
		return false;
	}
	Face.ReadBones(Moment.Bones);
	Face.ReadControls(Moment.Controls);
	Face.ReadMaps(MapNames, Moment.Maps);
	Face.ReadControlNames(ControlNames);
	Moments.Add(MoveTemp(Moment));
	return true;
}

bool FSandboxFaceProbe::Write(const FString& Dir, FString& OutError) const
{
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes);
	uint32 Magic = 0x31504653; // "SFP1"
	int32 NumVertices = Surface.UVs.Num();
	int32 NumTriangles = Surface.Indices.Num() / 3;
	int32 NumMoments = Moments.Num();
	Writer << Magic << NumVertices << NumTriangles << NumMoments;
	for (const FVector2f& UV : Surface.UVs)
	{
		float U = UV.X;
		float V = UV.Y;
		Writer << U << V;
	}
	for (int32 Corner : Surface.Indices)
	{
		Writer << Corner;
	}
	const auto WritePositions = [&Writer](const TArray<FVector3f>& Positions)
	{
		for (const FVector3f& Position : Positions)
		{
			float X = Position.X;
			float Y = Position.Y;
			float Z = Position.Z;
			Writer << X << Y << Z;
		}
	};
	WritePositions(Surface.RefPositions);
	for (const FMoment& Moment : Moments)
	{
		WritePositions(Moment.Positions);
	}
	const FString BinFile = FPaths::Combine(Dir, TEXT("face_probe.bin"));
	if (!FFileHelper::SaveArrayToFile(Bytes, *BinFile))
	{
		OutError = FString::Printf(TEXT("Cannot write '%s'"), *BinFile);
		return false;
	}

	{
		TArray<uint8> SkinBytes;
		FMemoryWriter SkinWriter(SkinBytes);
		uint32 SkinMagic = 0x31534653; // "SFS1"
		int32 NumBones = Skin.Bones.Num();
		int32 NumInfluences = Skin.MaxInfluences;
		SkinWriter << SkinMagic << NumBones << NumVertices << NumInfluences << NumMoments;
		for (uint16 Bone : Skin.InfluenceBones)
		{
			SkinWriter << Bone;
		}
		for (float Weight : Skin.InfluenceWeights)
		{
			SkinWriter << Weight;
		}
		for (const FMoment& Moment : Moments)
		{
			for (int32 Bone = 0; Bone < NumBones; ++Bone)
			{
				const FMatrix44f Matrix(Moment.Bones.IsValidIndex(Bone) ? Moment.Bones[Bone].ToMatrixWithScale() : FMatrix::Identity);
				for (int32 Row = 0; Row < 4; ++Row)
				{
					for (int32 Column = 0; Column < 4; ++Column)
					{
						float Value = Matrix.M[Row][Column];
						SkinWriter << Value;
					}
				}
			}
		}
		const FString SkinFile = FPaths::Combine(Dir, TEXT("face_probe_skin.bin"));
		if (!FFileHelper::SaveArrayToFile(SkinBytes, *SkinFile))
		{
			OutError = FString::Printf(TEXT("Cannot write '%s'"), *SkinFile);
			return false;
		}
	}

	const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetStringField(TEXT("mesh"), MeshName);
	TArray<TSharedPtr<FJsonValue>> BoneList;
	for (int32 Bone = 0; Bone < Skin.Bones.Num(); ++Bone)
	{
		const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetStringField(TEXT("name"), Skin.Bones[Bone].ToString());
		Entry->SetNumberField(TEXT("parent"), Skin.Parents[Bone]);
		BoneList.Add(MakeShared<FJsonValueObject>(Entry));
	}
	Root->SetArrayField(TEXT("bones"), BoneList);
	Root->SetNumberField(TEXT("lod"), 0);
	Root->SetNumberField(TEXT("vertices"), NumVertices);
	Root->SetNumberField(TEXT("triangles"), NumTriangles);
	Root->SetNumberField(TEXT("morph_targets"), Surface.MorphTargets);
	TArray<TSharedPtr<FJsonValue>> Sections;
	for (const FSandboxFaceSurface::FSection& Section : Surface.Sections)
	{
		const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetStringField(TEXT("slot"), Section.Slot);
		Entry->SetNumberField(TEXT("first_triangle"), Section.FirstTriangle);
		Entry->SetNumberField(TEXT("triangles"), Section.NumTriangles);
		Sections.Add(MakeShared<FJsonValueObject>(Entry));
	}
	Root->SetArrayField(TEXT("sections"), Sections);
	TArray<TSharedPtr<FJsonValue>> States;
	for (const FMoment& Moment : Moments)
	{
		const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetNumberField(TEXT("t"), Moment.TimeS);
		Entry->SetStringField(TEXT("label"), Moment.Label);
		const TSharedRef<FJsonObject> Controls = MakeShared<FJsonObject>();
		for (const TPair<FString, float>& Control : Moment.Controls)
		{
			Controls->SetNumberField(Control.Key, Control.Value);
		}
		Entry->SetObjectField(TEXT("controls"), Controls);
		// Every map, the ones at 0 too: which maps the rig has is part of what is read.
		const TSharedRef<FJsonObject> Maps = MakeShared<FJsonObject>();
		for (int32 Map = 0; Map < MapNames.Num() && Map < Moment.Maps.Num(); ++Map)
		{
			Maps->SetNumberField(MapNames[Map], Moment.Maps[Map]);
		}
		Entry->SetObjectField(TEXT("maps"), Maps);
		States.Add(MakeShared<FJsonValueObject>(Entry));
	}
	Root->SetArrayField(TEXT("moments"), States);
	// Which controls the rig has at all: a moment lists only those that are not 0.
	TArray<TSharedPtr<FJsonValue>> Names;
	for (const FString& Name : ControlNames)
	{
		Names.Add(MakeShared<FJsonValueString>(Name));
	}
	Root->SetArrayField(TEXT("raw_controls"), Names);
	return SandboxJson::SaveObject(FPaths::Combine(Dir, TEXT("face_probe.json")), Root, OutError);
}
