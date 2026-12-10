#pragma once

#include "CoreMinimal.h"
#include "SandboxFaceRigComponent.h"

class FJsonObject;

/**
 * The posed face as numbers (F1 of docs/face.md): where every vertex of the drawn face's finest level is in the world for each
 * of a scenario's moments ("body.face_probe"), with the rig's controls and its animated maps at that moment. Kept in memory over
 * the run and written beside the run's metrics: face_probe.bin (the surface once, then each moment's positions) and
 * face_probe.json (what the file holds; Tools\python\face_probe.py reads both). It reads the face through
 * USandboxFaceRigComponent's Read functions and writes to nothing of it.
 *
 * face_probe.bin, little endian: "SFP1"; int32 vertices, triangles, moments; per vertex its UV (2 float32); per triangle its
 * three vertices (int32); per vertex its place in the reference pose (3 float32, the mesh's space); then per moment its
 * vertices' places in the world (3 float32 each, cm).
 *
 * face_probe_skin.bin, for what fits a corrective on the rig's joints (F4): "SFS1"; int32 bones, vertices, influences a
 * vertex, moments; per vertex its bones (uint16 each, an index into face_probe.json's "bones") and then its weights (float32
 * each, 0 where there is none); then per moment each bone's place in the world as a matrix (16 float32, rows; a point as a
 * row times it).
 */
class SANDBOXMEASURE_API FSandboxFaceProbe
{
public:
	/** The surface, once. False with a reason if the face cannot be read. */
	bool Begin(const USandboxFaceRigComponent& Face, FString& OutError);
	/** The face as it is posed now. */
	bool AddMoment(const USandboxFaceRigComponent& Face, double TimeS, const FString& Label, FString& OutError);
	bool Write(const FString& Dir, FString& OutError) const;

	bool HasBegun() const { return !Surface.UVs.IsEmpty(); }
	int32 NumMoments() const { return Moments.Num(); }
	int32 NumVertices() const { return Surface.UVs.Num(); }
	int32 NumMorphTargets() const { return Surface.MorphTargets; }

private:
	struct FMoment
	{
		double TimeS = 0.0;
		FString Label;
		TArray<FVector3f> Positions;
		TArray<FTransform> Bones;
		TMap<FString, float> Controls;
		TArray<float> Maps;
	};

	FString MeshName;
	FSandboxFaceSurface Surface;
	FSandboxFaceSkin Skin;
	TArray<FString> MapNames;
	/** Every raw control the rig has, by name. */
	TArray<FString> ControlNames;
	TArray<FMoment> Moments;
};
