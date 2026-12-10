#pragma once

#include "CoreMinimal.h"

/**
 * The frame held to its budget by the size it is rendered at, in a headset (docs/headset-performance.md, D3).
 *
 * The engine's own dynamic resolution refuses whenever stereo is on ("No VR platforms are officially supporting dynamic
 * resolution with Engine default's dynamic resolution state"), and its heuristic is not exported. This is a state of our own
 * with a small rule: the GPU's time of the last frames against a budget; over it, the size comes down at once by what the
 * time says, under it with room to spare, it goes back up a step at a time. The picture's size stays: temporal
 * anti-aliasing brings the smaller picture up to it.
 *
 * A choice of drawing alone: it reads the GPU's time and writes the size a view is rendered at, nothing of a body. Off
 * unless `sandbox.DynamicResolution` is 1 when the session starts (USandboxPlaySubsystem; a scenario run never installs it, AQ-7).
 */
class SANDBOXSESSION_API FSandboxDynamicResolution
{
public:
	/** Gives the engine this state if the console variable asks for it; once a process. */
	static void InstallIfAsked();

	/** The share of the full size, by its side, that the last frame was asked to render at; 1 when the state is not in. */
	static float GetFraction();
};
