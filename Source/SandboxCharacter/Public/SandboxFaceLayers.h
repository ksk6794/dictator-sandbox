#pragma once

#include "CoreMinimal.h"

/**
 * Named expressions of a face, in layers (F6 of docs/face.md): arithmetic on the values of a rig's raw controls, with no engine
 * object in it. A layer (the emotion, the blink, the gaze, the mouth) shows one expression at a time; asked for another, it goes
 * there from what it shows at that moment, eased over a time (slow, fast, slow), so an ask in the middle of a change starts
 * from where the face is. What the layers show is added to the controls the face has without them (its rest, a scenario's
 * keys), each control kept within 0 to 1: a blink over a squint shuts the eye and no more. Names are held in lower case.
 */
class SANDBOXCHARACTER_API FSandboxFaceLayers
{
public:
	/** Empties it: the layers by name and how many raw controls the rig has. */
	void Reset(const TArray<FString>& InLayers, int32 InNumControls);

	/**
	 * An expression of a layer: each raw control's value. False with a reason for a layer that is not known, a name already
	 * taken, the word "none" or a layer's name, or values that are not one a control.
	 */
	bool Add(const FString& Name, const FString& Layer, const TArray<float>& Values, FString& OutError);

	/**
	 * An expression by its name takes its layer (a layer given with it has to be that one). "none" empties the layer named, or
	 * every layer when none is named. From what the layer shows at NowS, over BlendS (0: at once). False with a reason for a
	 * name or a layer that is not known; nothing changes then. Share: that much of the expression, 0 to 1 (F12: pain by a
	 * hit's impulse).
	 */
	bool Ask(const FString& Name, const FString& Layer, double NowS, double BlendS, FString& OutError, double Share = 1.0);

	/** Whether a layer was last asked for an expression and not for nothing. */
	bool Shows(const FString& Layer) const;

	/** Adds what the layers show at a time to the controls, each kept within 0 to 1. */
	void AddTo(double TimeS, TArray<float>& InOutValues) const;

	/** Each layer and the expression last asked of it ("none" for an empty one), in the layers' order. */
	void GetAsked(TArray<TPair<FString, FString>>& OutAsked) const;

	/** The expressions' names, sorted. */
	TArray<FString> GetNames() const;

	int32 NumLayers() const { return Layers.Num(); }

private:
	struct FLayer
	{
		FString Name;
		FString Asked = TEXT("none");
		/** What the layer showed when it was last asked, and what it goes to; empty: nothing. */
		TArray<float> From;
		TArray<float> To;
		double StartS = 0.0;
		double BlendS = 0.0;
	};
	struct FExpression
	{
		int32 Layer = INDEX_NONE;
		TArray<float> Values;
	};

	/** A layer's values at a time; empty when it shows nothing. */
	void Show(const FLayer& Layer, double TimeS, TArray<float>& OutValues) const;
	void Turn(FLayer& Layer, const FString& Asked, const TArray<float>& To, double NowS, double BlendS) const;

	TArray<FLayer> Layers;
	TMap<FString, FExpression> Expressions;
	int32 NumControls = 0;
};
