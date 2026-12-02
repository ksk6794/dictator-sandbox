#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "GenerateAssetsCommandlet.generated.h"

/**
 * Regenerates Content/Generated from the text specs in Specs/.
 *
 *   UnrealEditor-Cmd.exe DictatorSandbox.uproject -run=GenerateAssets [-Result=<path to result.json>] [-Force] [-DumpBones=<mesh>]
 *
 * Always writes a result JSON, because a commandlet's exit code alone is not a reliable success signal.
 * Generators: physics assets from Specs/physics/*.json (FPhysicsAssetGenerator) and room maps from Specs/rooms/*.json
 * (FRoomGenerator; a map newer than its spec is kept unless -Force). -DumpBones writes a skeletal mesh's reference pose to
 * the result file and generates nothing.
 */
UCLASS()
class SANDBOXEDITOR_API UGenerateAssetsCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
