#pragma once

#include "CoreMinimal.h"
#include "HAL/CriticalSection.h"
#include <openxr/openxr.h>

// The lenses' mask between the headset's runtime and the engine (docs/headset-performance.md, D2; decision 538).
//
// The engine's OpenXR plugin asks the runtime for each eye's visible area first and its hidden area only if the visible one came
// (FOpenXRHMD::BuildOcclusionMeshes), and gives both up when either is missing: SteamVR with the PlayStation VR2 gave the plugin
// no mask ("Failed to create all visibility mask meshes"), and every pass shaded the corners no lens shows. The hidden area is
// what saves the time (the depth pass marks it, and nothing is shaded there after); the visible one only bounds the
// post-processing. So this layer, put by the plugin between itself and the runtime (IOpenXRExtensionPlugin::InsertOpenXRAPILayer):
//  - passes every call through unchanged;
//  - writes to the log what the runtime answers for each eye and kind, once a different answer comes, with the share of the eye's
//    view the hidden area takes;
//  - when the runtime has a hidden area for an eye and no visible one, answers for the visible one a rectangle over the whole view
//    (the post-processing then covers the view as it does without a mask);
//  - when the runtime gave nothing and has a hidden area later, tells the engine so by the event the runtime would send,
//    XR_TYPE_EVENT_DATA_VISIBILITY_MASK_CHANGED_KHR, which makes the plugin ask again (it asks only on its first frame otherwise).
// A runtime that gives both, every headset that works today, sees no change. `sandbox.XR.VisibilityMask` 0 leaves the answers as the
// runtime gives them and only writes the log.
//
// The layer's state is one per process, as the plugin's instance is; the arithmetic is apart from it for the tests.
namespace SandboxVisibilityMask
{
	// One function pointer as another, as every OpenXR lookup hands them (through a plain pointer, which the compiler takes
	// without its warning on a cast between function types).
	template <typename To, typename From>
	To CastFunction(From Function)
	{
		return reinterpret_cast<To>(reinterpret_cast<void*>(Function));
	}

	// The share of an eye's view, the rectangle of its field of view in the tangent plane, that a list of triangles in that plane
	// covers: their areas summed, the triangles taken as the runtime gives them, apart from one another; at most 1.
	double CoveredShare(const XrVector2f* Vertices, uint32 VertexCount, const uint32* Indices, uint32 IndexCount, const XrFovf& Fov);

	// A visible area over the whole view: four corners in the tangent plane, far past any lens's field of view (the rasteriser
	// clips them), and its two triangles.
	constexpr uint32 FullViewVertexCount = 4;
	constexpr uint32 FullViewIndexCount = 6;
	void FullView(XrVector2f* OutVertices, uint32* OutIndices);
}

class FSandboxVisibilityMaskLayer
{
public:
	// The layer the runtime's calls go to: the process's own, or one a test puts in its place for its length (and puts back, with
	// what this returned). Every call of the process then goes to the test's layer, so a test runs only in a process with no
	// session of its own (`HasSession`; the unit tests run without a renderer, `Tools\test.ps1`).
	static FSandboxVisibilityMaskLayer& Get();
	static FSandboxVisibilityMaskLayer* SetActive(FSandboxVisibilityMaskLayer* Layer);
	bool HasSession() const;

	// The plugin's chain: what to call for every function, and what the plugin calls instead from now on.
	void SetNext(PFN_xrGetInstanceProcAddr InNext);
	static XRAPI_ATTR XrResult XRAPI_CALL GetInstanceProcAddr(XrInstance Instance, const char* Name, PFN_xrVoidFunction* Function);

	// Back to no runtime and nothing heard (a new chain).
	void Reset();

	// `sandbox.XR.VisibilityMask` for this layer alone: 1 or 0 whatever the variable says, -1 the variable (the tests).
	void SetMode(int32 InMode);

	// What the runtime answered last for each eye, for the log and the tests.
	struct FViewAnswer
	{
		int32 VisibleTriangles = -1;
		int32 HiddenTriangles = -1;
		double HiddenShare = -1.0;
		bool bVisibleMade = false;
		XrResult LastFailure = XR_SUCCESS;
	};
	TArray<FViewAnswer> GetAnswers() const;
	int32 GetEventsSent() const;

	// How many polls of the engine's events go by between two questions to the runtime once it gave nothing for an eye: the engine
	// polls once a frame, so at 90 frames a second about one question a second; and how many events at most it is told in a
	// session, should the plugin still not take a mask the runtime has.
	static constexpr int32 PollsBetweenAsks = 90;
	static constexpr int32 MaxEvents = 5;

private:
	static XRAPI_ATTR XrResult XRAPI_CALL GetVisibilityMask(XrSession Session, XrViewConfigurationType ViewConfigurationType,
		uint32_t ViewIndex, XrVisibilityMaskTypeKHR VisibilityMaskType, XrVisibilityMaskKHR* VisibilityMask);
	static XRAPI_ATTR XrResult XRAPI_CALL PollEvent(XrInstance Instance, XrEventDataBuffer* EventData);
	static XRAPI_ATTR XrResult XRAPI_CALL LocateViews(XrSession Session, const XrViewLocateInfo* ViewLocateInfo, XrViewState* ViewState,
		uint32_t ViewCapacityInput, uint32_t* ViewCountOutput, XrView* Views);
	static XRAPI_ATTR XrResult XRAPI_CALL CreateSession(XrInstance Instance, const XrSessionCreateInfo* CreateInfo, XrSession* Session);
	static XRAPI_ATTR XrResult XRAPI_CALL DestroySession(XrSession Session);

	XrResult OnGetVisibilityMask(XrSession Session, XrViewConfigurationType ViewConfigurationType, uint32_t ViewIndex,
		XrVisibilityMaskTypeKHR VisibilityMaskType, XrVisibilityMaskKHR* VisibilityMask);
	XrResult OnPollEvent(XrInstance Instance, XrEventDataBuffer* EventData);
	XrResult OnLocateViews(XrSession Session, const XrViewLocateInfo* ViewLocateInfo, XrViewState* ViewState, uint32_t ViewCapacityInput,
		uint32_t* ViewCountOutput, XrView* Views);
	void ForgetSession();
	bool IsOn() const;
	int32 AskHiddenTriangles(XrSession Session, XrViewConfigurationType ViewConfigurationType, uint32 ViewIndex) const;
	double AskHiddenShare(XrSession Session, XrViewConfigurationType ViewConfigurationType, uint32 ViewIndex) const;
	FViewAnswer& Answer(uint32 ViewIndex);
	void MarkEmpty(uint32 ViewIndex, bool bEmpty);
	void Tell(uint32 ViewIndex, const TCHAR* What);

	mutable FCriticalSection Lock;
	PFN_xrGetInstanceProcAddr Next = nullptr;
	PFN_xrGetVisibilityMaskKHR NextGetVisibilityMask = nullptr;
	PFN_xrPollEvent NextPollEvent = nullptr;
	PFN_xrLocateViews NextLocateViews = nullptr;
	PFN_xrCreateSession NextCreateSession = nullptr;
	PFN_xrDestroySession NextDestroySession = nullptr;
	int32 Mode = -1;

	// The session the engine asked for a mask in, until it is destroyed; nothing is asked of the runtime without one.
	XrSession LastSession = XR_NULL_HANDLE;
	XrViewConfigurationType LastViewConfiguration = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
	TArray<FViewAnswer> Answers;
	TArray<FViewAnswer> Told;
	// Each eye's field of view as the engine last located the views of the session's configuration.
	TArray<XrFovf> Fovs;
	// The eyes the engine got no mask for, one bit each: what the polls ask the runtime about again.
	uint32 EmptyViews = 0;
	int32 PollsSinceAsk = 0;
	int32 EventsSent = 0;
};
