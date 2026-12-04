#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SandboxGroomStrands.generated.h"

class UGroomAsset;

/**
 * A groom's strands out to a file and back, for a haircut styled by a script (Tools/hair-style.ps1, decision 277): the
 * editor's Python calls these as unreal.SandboxGroomStrands.export_strands and replace_strands.
 *
 * The file (little endian): "SGS1", int32 strands, int32 points, int32 donor[strands], int32 points_of[strands],
 * float position[points][3] (cm, the groom's own space), float width[points] (cm; below 0 keeps the donor's).
 * A file that begins "SGS2" has a tone for every point after the widths, float tone[points] (0 to 1; below 0 keeps the
 * donor's colour): the point's colour, a grey, which a hair material reads as the base colour attribute (decision 299).
 * Exported, every strand is its own donor and the width is the point's own, or the strand's, or -1; the export writes "SGS1".
 * Replaced, each strand takes every attribute of its donor strand (root UV, clump, guide, colour...) and every point the
 * attributes of the donor's point at the same share of its length, then its own position and width: a strand may be
 * resampled, dropped (not listed) or cloned (one donor listed twice).
 */
UCLASS()
class SANDBOXEDITOR_API USandboxGroomStrands : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Writes the groom's strands to File. Returns "" on success, else what went wrong. */
	UFUNCTION(BlueprintCallable, Category = "Sandbox|Groom")
	static FString ExportStrands(UGroomAsset* Groom, const FString& File);

	/**
	 * Replaces the groom's strands by File's, whose donors are strands of Source (the groom it was styled from; Groom itself
	 * when null), and rebuilds it (not saved). Returns "" on success, else what went wrong.
	 */
	UFUNCTION(BlueprintCallable, Category = "Sandbox|Groom")
	static FString ReplaceStrands(UGroomAsset* Groom, UGroomAsset* Source, const FString& File);

	/**
	 * Writes a skeletal mesh's surface at a LOD as drawn, in the mesh's own space (where a groom bound to it lies): "SMS1",
	 * int32 points, int32 triangles, float position[points][3] (cm), int32 corner[triangles][3]. "" on success.
	 */
	UFUNCTION(BlueprintCallable, Category = "Sandbox|Groom")
	static FString ExportMeshSurface(USkeletalMesh* Mesh, int32 LOD, const FString& File);
};
