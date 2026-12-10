#pragma once

#include "CoreMinimal.h"
#include "Features/IModularFeature.h"

class UWorld;

/**
 * What the session's self-test asks of the debug overlays (AQ-15). The overlays live in a module of the harness's side that a
 * Shipping build leaves out, which the session must not depend on: they register this as a modular feature, and a session
 * without them finds none.
 */
class SANDBOXSESSION_API ISandboxOverlayQuery : public IModularFeature
{
public:
	static FName GetModularFeatureName()
	{
		static const FName Name(TEXT("SandboxOverlayQuery"));
		return Name;
	}

	/** The world's overlays, or none (a world without the overlays' subsystem). */
	virtual bool HasOverlays(UWorld& World) const = 0;
	virtual uint32 GetLayers(UWorld& World) const = 0;
	virtual void SetLayers(UWorld& World, uint32 Layers) = 0;
	/** Every layer at once (what the V key turns on from nothing). */
	virtual uint32 AllLayers() const = 0;
	virtual int32 GetDrawnLineCount(UWorld& World) const = 0;
	virtual int32 GetDrawnLabelCount(UWorld& World) const = 0;
	/** "com support joints", or "off". */
	virtual FString LayerNames(uint32 Layers) const = 0;

	/** The registered overlays, or null when no module of them is loaded. */
	static ISandboxOverlayQuery* Find();
};
