#include "SandboxGroomStrands.h"

#include "GroomAsset.h"
#include "HairDescription.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/FileHelper.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "SandboxCore.h"

namespace
{
// The file's first four bytes: a file of another layout is refused, not misread.
constexpr uint32 GroomStrandsMagic = 0x31534753; // "SGS1"
// The same with a tone for every point after the widths (ReplaceStrands reads both, ExportStrands writes the first).
constexpr uint32 GroomStrandsMagicTone = 0x32534753; // "SGS2"

// Every element of one attribute copied into the same attribute of another set, element Dst from element Map[Dst]. A plain
// value, a fixed array of values (each channel); an attribute of arrays of any length is left at its default and named.
template <typename IDType, typename T>
void CopyAttribute(TAttributesSet<IDType>& To, const FName Name, TMeshAttributesRef<IDType, T> From, const TArray<int32>& Map, TArray<FName>& Skipped)
{
	TMeshAttributesRef<IDType, T> Dest = To.template GetAttributesRef<T>(Name);
	if (!Dest.IsValid())
	{
		Skipped.Add(Name);
		return;
	}
	const int32 Channels = FMath::Min(From.GetNumChannels(), Dest.GetNumChannels());
	for (int32 Index = 0; Index < Map.Num(); ++Index)
	{
		for (int32 Channel = 0; Channel < Channels; ++Channel)
		{
			Dest.Set(IDType(Index), Channel, From.Get(IDType(Map[Index]), Channel));
		}
	}
}

template <typename IDType, typename T>
void CopyAttribute(TAttributesSet<IDType>& To, const FName Name, TMeshAttributesRef<IDType, TArrayView<T>> From, const TArray<int32>& Map, TArray<FName>& Skipped)
{
	TMeshAttributesRef<IDType, TArrayView<T>> Dest = To.template GetAttributesRef<TArrayView<T>>(Name);
	if (!Dest.IsValid())
	{
		Skipped.Add(Name);
		return;
	}
	for (int32 Index = 0; Index < Map.Num(); ++Index)
	{
		const TArrayView<T> Source = From.Get(IDType(Map[Index]));
		const TArrayView<T> Target = Dest.Get(IDType(Index));
		for (int32 Item = 0; Item < FMath::Min(Source.Num(), Target.Num()); ++Item)
		{
			Target[Item] = Source[Item];
		}
	}
}

template <typename IDType, typename T>
void CopyAttribute(TAttributesSet<IDType>&, const FName Name, TMeshAttributesRef<IDType, TArrayAttribute<T>>, const TArray<int32>&, TArray<FName>& Skipped)
{
	Skipped.Add(Name);
}

// Where each strand's points begin in the description's points.
TArray<int32> StrandOffsets(const FHairDescription& Description, TArray<int32>& OutCounts)
{
	TStrandAttributesConstRef<int> Counts = Description.StrandAttributes().GetAttributesRef<int>(HairAttribute::Strand::VertexCount);
	TArray<int32> Offsets;
	Offsets.SetNum(Description.GetNumStrands());
	OutCounts.SetNum(Description.GetNumStrands());
	int32 Offset = 0;
	for (int32 Strand = 0; Strand < Description.GetNumStrands(); ++Strand)
	{
		Offsets[Strand] = Offset;
		OutCounts[Strand] = Counts[FStrandID(Strand)];
		Offset += OutCounts[Strand];
	}
	return Offsets;
}

// A point's width as the description has it: its own, its strand's, the groom's, or -1.
float PointWidth(const FHairDescription& Description, int32 Strand, int32 Point)
{
	TVertexAttributesConstRef<float> VertexWidth = Description.VertexAttributes().GetAttributesRef<float>(HairAttribute::Vertex::Width);
	if (VertexWidth.IsValid())
	{
		return VertexWidth[FVertexID(Point)];
	}
	TStrandAttributesConstRef<float> StrandWidth = Description.StrandAttributes().GetAttributesRef<float>(HairAttribute::Strand::Width);
	if (StrandWidth.IsValid())
	{
		return StrandWidth[FStrandID(Strand)];
	}
	TGroomAttributesConstRef<float> GroomWidth = Description.GroomAttributes().GetAttributesRef<float>(HairAttribute::Groom::Width);
	if (GroomWidth.IsValid())
	{
		return GroomWidth[FGroomID(0)];
	}
	return -1.0f;
}
}

FString USandboxGroomStrands::ExportStrands(UGroomAsset* Groom, const FString& File)
{
	if (!Groom)
	{
		return TEXT("no groom");
	}
	const FHairDescription Description = Groom->GetHairDescription();
	if (!Description.IsValid())
	{
		return TEXT("the groom has no hair description");
	}
	TArray<int32> Counts;
	const TArray<int32> Offsets = StrandOffsets(Description, Counts);
	TVertexAttributesConstRef<FVector3f> Positions = Description.VertexAttributes().GetAttributesRef<FVector3f>(HairAttribute::Vertex::Position);

	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes);
	uint32 Magic = GroomStrandsMagic;
	int32 NumStrands = Description.GetNumStrands();
	int32 NumPoints = Description.GetNumVertices();
	Writer << Magic << NumStrands << NumPoints;
	for (int32 Strand = 0; Strand < NumStrands; ++Strand)
	{
		int32 Donor = Strand;
		Writer << Donor;
	}
	for (int32 Strand = 0; Strand < NumStrands; ++Strand)
	{
		Writer << Counts[Strand];
	}
	for (int32 Point = 0; Point < NumPoints; ++Point)
	{
		FVector3f Position = Positions[FVertexID(Point)];
		Writer << Position.X << Position.Y << Position.Z;
	}
	for (int32 Strand = 0; Strand < NumStrands; ++Strand)
	{
		for (int32 Point = Offsets[Strand]; Point < Offsets[Strand] + Counts[Strand]; ++Point)
		{
			float Width = PointWidth(Description, Strand, Point);
			Writer << Width;
		}
	}
	if (!FFileHelper::SaveArrayToFile(Bytes, *File))
	{
		return FString::Printf(TEXT("cannot write %s"), *File);
	}
	TArray<FName> VertexNames;
	TArray<FName> StrandNames;
	Description.VertexAttributes().GetAttributeNames(VertexNames);
	Description.StrandAttributes().GetAttributeNames(StrandNames);
	UE_LOG(LogSandbox, Display, TEXT("Groom %s: %d strands, %d points, point attributes %s, strand attributes %s, written to %s"),
		*Groom->GetPathName(), NumStrands, NumPoints, *FString::JoinBy(VertexNames, TEXT(" "), [](FName N) { return N.ToString(); }),
		*FString::JoinBy(StrandNames, TEXT(" "), [](FName N) { return N.ToString(); }), *File);
	return FString();
}

FString USandboxGroomStrands::ReplaceStrands(UGroomAsset* Groom, UGroomAsset* Source, const FString& File)
{
	if (!Groom)
	{
		return TEXT("no groom");
	}
	if (!Source)
	{
		Source = Groom;
	}
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *File))
	{
		return FString::Printf(TEXT("cannot read %s"), *File);
	}
	FHairDescription Old = Source->GetHairDescription();
	if (!Old.IsValid())
	{
		return TEXT("the groom has no hair description");
	}
	TArray<int32> OldCounts;
	const TArray<int32> OldOffsets = StrandOffsets(Old, OldCounts);

	FMemoryReader Reader(Bytes);
	uint32 Magic = 0;
	int32 NumStrands = 0;
	int32 NumPoints = 0;
	Reader << Magic << NumStrands << NumPoints;
	const bool bHasTones = Magic == GroomStrandsMagicTone;
	if ((Magic != GroomStrandsMagic && !bHasTones) || NumStrands <= 0 || NumPoints <= 0)
	{
		return TEXT("not a strands file, or no strands in it");
	}
	const int64 Expected = 12 + int64(NumStrands) * 8 + int64(NumPoints) * (bHasTones ? 20 : 16);
	if (Bytes.Num() != Expected)
	{
		return FString::Printf(TEXT("the file has %d bytes, its header says %lld"), Bytes.Num(), Expected);
	}
	TArray<int32> Donors;
	TArray<int32> Counts;
	Donors.SetNum(NumStrands);
	Counts.SetNum(NumStrands);
	for (int32& Donor : Donors)
	{
		Reader << Donor;
		if (Donor < 0 || Donor >= Old.GetNumStrands())
		{
			return FString::Printf(TEXT("a donor %d out of the groom's %d strands"), Donor, Old.GetNumStrands());
		}
	}
	int32 Sum = 0;
	for (int32& Count : Counts)
	{
		Reader << Count;
		if (Count < 2)
		{
			return TEXT("a strand of fewer than two points");
		}
		Sum += Count;
	}
	if (Sum != NumPoints)
	{
		return TEXT("the strands' points do not add up to the header's");
	}
	TArray<FVector3f> Positions;
	TArray<float> Widths;
	Positions.SetNum(NumPoints);
	Widths.SetNum(NumPoints);
	for (FVector3f& Position : Positions)
	{
		Reader << Position.X << Position.Y << Position.Z;
	}
	for (float& Width : Widths)
	{
		Reader << Width;
	}
	TArray<float> Tones;
	if (bHasTones)
	{
		Tones.SetNum(NumPoints);
		for (float& Tone : Tones)
		{
			Reader << Tone;
		}
	}

	// Which old strand and which old point each new one takes its attributes from: a point at the same share of its length.
	TArray<int32> PointDonors;
	PointDonors.SetNum(NumPoints);
	int32 Point = 0;
	for (int32 Strand = 0; Strand < NumStrands; ++Strand)
	{
		const int32 Donor = Donors[Strand];
		for (int32 Index = 0; Index < Counts[Strand]; ++Index, ++Point)
		{
			const int32 Along = FMath::RoundToInt(float(Index) * float(OldCounts[Donor] - 1) / float(Counts[Strand] - 1));
			PointDonors[Point] = OldOffsets[Donor] + Along;
		}
	}

	FHairDescription New = Old;
	New.InitializeStrands(NumStrands);
	New.InitializeVertices(NumPoints);
	TArray<FName> Skipped;
	Old.StrandAttributes().ForEach([&New, &Donors, &Skipped](const FName Name, auto From) { CopyAttribute(New.StrandAttributes(), Name, From, Donors, Skipped); });
	Old.VertexAttributes().ForEach([&New, &PointDonors, &Skipped](const FName Name, auto From) { CopyAttribute(New.VertexAttributes(), Name, From, PointDonors, Skipped); });

	TStrandAttributesRef<int> NewCounts = New.StrandAttributes().GetAttributesRef<int>(HairAttribute::Strand::VertexCount);
	for (int32 Strand = 0; Strand < NumStrands; ++Strand)
	{
		NewCounts[FStrandID(Strand)] = Counts[Strand];
	}
	TVertexAttributesRef<FVector3f> NewPositions = New.VertexAttributes().GetAttributesRef<FVector3f>(HairAttribute::Vertex::Position);
	for (int32 Index = 0; Index < NumPoints; ++Index)
	{
		NewPositions[FVertexID(Index)] = Positions[Index];
	}
	// A width given for any point puts a width on every point: the given one, or what the donor's point had.
	if (Widths.ContainsByPredicate([](float Width) { return Width >= 0.0f; }))
	{
		if (!New.VertexAttributes().HasAttribute(HairAttribute::Vertex::Width))
		{
			New.VertexAttributes().RegisterAttribute<float>(HairAttribute::Vertex::Width, 1, 0.0f);
		}
		TVertexAttributesRef<float> NewWidths = New.VertexAttributes().GetAttributesRef<float>(HairAttribute::Vertex::Width);
		Point = 0;
		for (int32 Strand = 0; Strand < NumStrands; ++Strand)
		{
			for (int32 Index = 0; Index < Counts[Strand]; ++Index, ++Point)
			{
				NewWidths[FVertexID(Point)] = Widths[Point] >= 0.0f ? Widths[Point] : FMath::Max(0.0f, PointWidth(Old, Donors[Strand], PointDonors[Point]));
			}
		}
	}

	// A tone given for a point is its colour, a grey (what a hair material reads as the hair's base colour attribute: the
	// MetaHuman's blends its second colour in by it, "Ombre"); a point without one keeps what its donor's point had.
	if (Tones.ContainsByPredicate([](float Tone) { return Tone >= 0.0f; }))
	{
		if (!New.VertexAttributes().HasAttribute(HairAttribute::Vertex::Color))
		{
			New.VertexAttributes().RegisterAttribute<FVector3f>(HairAttribute::Vertex::Color, 1, FVector3f::ZeroVector);
		}
		TVertexAttributesRef<FVector3f> NewColors = New.VertexAttributes().GetAttributesRef<FVector3f>(HairAttribute::Vertex::Color);
		for (int32 Index = 0; Index < NumPoints; ++Index)
		{
			if (Tones[Index] >= 0.0f)
			{
				NewColors[FVertexID(Index)] = FVector3f(FMath::Min(Tones[Index], 1.0f));
			}
		}
	}

	Groom->Modify();
	// As the importer and the RBF deformer do: the source description, which the groom then builds from.
	Groom->CommitHairDescription(MoveTemp(New), EHairDescriptionType::Source);
	if (!Groom->CacheDerivedDatas())
	{
		return TEXT("the groom did not build from the new strands");
	}
	Groom->MarkPackageDirty();
	UE_LOG(LogSandbox, Display, TEXT("Groom %s: %d strands of %d points from %s (%d before); attributes left at their default: %s"),
		*Groom->GetPathName(), NumStrands, NumPoints, *File, Old.GetNumStrands(),
		Skipped.Num() ? *FString::JoinBy(Skipped, TEXT(" "), [](FName N) { return N.ToString(); }) : TEXT("none"));
	return FString();
}

FString USandboxGroomStrands::ExportMeshSurface(USkeletalMesh* Mesh, int32 LOD, const FString& File)
{
	if (!Mesh)
	{
		return TEXT("no mesh");
	}
	const FSkeletalMeshRenderData* RenderData = Mesh->GetResourceForRendering();
	if (!RenderData || !RenderData->LODRenderData.IsValidIndex(LOD))
	{
		return FString::Printf(TEXT("the mesh has no LOD %d drawn"), LOD);
	}
	const FSkeletalMeshLODRenderData& Data = RenderData->LODRenderData[LOD];
	const FPositionVertexBuffer& Positions = Data.StaticVertexBuffers.PositionVertexBuffer;
	TArray<uint32> Indices;
	Data.MultiSizeIndexContainer.GetIndexBuffer(Indices);

	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes);
	uint32 Magic = 0x31534D53; // "SMS1"
	int32 NumPoints = int32(Positions.GetNumVertices());
	int32 NumTriangles = Indices.Num() / 3;
	Writer << Magic << NumPoints << NumTriangles;
	for (int32 Point = 0; Point < NumPoints; ++Point)
	{
		FVector3f Position = Positions.VertexPosition(Point);
		Writer << Position.X << Position.Y << Position.Z;
	}
	for (int32 Index = 0; Index < NumTriangles * 3; ++Index)
	{
		int32 Corner = int32(Indices[Index]);
		Writer << Corner;
	}
	if (!FFileHelper::SaveArrayToFile(Bytes, *File))
	{
		return FString::Printf(TEXT("cannot write %s"), *File);
	}
	return FString();
}
