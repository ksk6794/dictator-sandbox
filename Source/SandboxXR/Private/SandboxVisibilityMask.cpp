#include "SandboxVisibilityMask.h"

#include "HAL/IConsoleManager.h"
#include "Misc/ScopeLock.h"

#include <atomic>

DEFINE_LOG_CATEGORY_STATIC(LogSandboxXR, Log, All);

namespace
{
	TAutoConsoleVariable<int32> CVarVisibilityMask(
		TEXT("sandbox.XR.VisibilityMask"),
		1,
		TEXT("The lenses' mask between the headset's runtime and the engine (docs/headset-performance.md, D2): 1 gives the engine the ")
		TEXT("runtime's hidden area whatever part it asks for first (a visible area over the whole view where the runtime has none, ")
		TEXT("and a word to the engine when the runtime has a mask later); 0 leaves the runtime's answers as they are. Either way the ")
		TEXT("log says what the runtime answered."),
		ECVF_Default);

	// Far past any lens's field of view in the tangent plane (about 84 degrees from the middle); the rasteriser clips the rest.
	constexpr float FullViewTangent = 9.0f;
}

double SandboxVisibilityMask::CoveredShare(const XrVector2f* Vertices, uint32 VertexCount, const uint32* Indices, uint32 IndexCount,
	const XrFovf& Fov)
{
	const double Width = FMath::Tan(static_cast<double>(Fov.angleRight)) - FMath::Tan(static_cast<double>(Fov.angleLeft));
	const double Height = FMath::Tan(static_cast<double>(Fov.angleUp)) - FMath::Tan(static_cast<double>(Fov.angleDown));
	if (!Vertices || !Indices || Width <= 0.0 || Height <= 0.0)
	{
		return -1.0;
	}
	double Area = 0.0;
	for (uint32 Corner = 0; Corner + 2 < IndexCount; Corner += 3)
	{
		const uint32 A = Indices[Corner];
		const uint32 B = Indices[Corner + 1];
		const uint32 C = Indices[Corner + 2];
		if (A >= VertexCount || B >= VertexCount || C >= VertexCount)
		{
			continue;
		}
		const double ABx = Vertices[B].x - Vertices[A].x;
		const double ABy = Vertices[B].y - Vertices[A].y;
		const double ACx = Vertices[C].x - Vertices[A].x;
		const double ACy = Vertices[C].y - Vertices[A].y;
		Area += 0.5 * FMath::Abs(ABx * ACy - ABy * ACx);
	}
	return FMath::Min(1.0, Area / (Width * Height));
}

void SandboxVisibilityMask::FullView(XrVector2f* OutVertices, uint32* OutIndices)
{
	OutVertices[0] = { -FullViewTangent, -FullViewTangent };
	OutVertices[1] = { FullViewTangent, -FullViewTangent };
	OutVertices[2] = { FullViewTangent, FullViewTangent };
	OutVertices[3] = { -FullViewTangent, FullViewTangent };
	const uint32 Triangles[FullViewIndexCount] = { 0, 1, 2, 0, 2, 3 };
	for (uint32 Index = 0; Index < FullViewIndexCount; ++Index)
	{
		OutIndices[Index] = Triangles[Index];
	}
}

namespace
{
	FSandboxVisibilityMaskLayer& ProcessLayer()
	{
		static FSandboxVisibilityMaskLayer Layer;
		return Layer;
	}

	std::atomic<FSandboxVisibilityMaskLayer*> ActiveLayer{ nullptr };

	// The eyes a mask's bits can hold; a view past them is answered as the runtime answers and never asked about again.
	constexpr uint32 MaxViews = 32;
}

FSandboxVisibilityMaskLayer& FSandboxVisibilityMaskLayer::Get()
{
	FSandboxVisibilityMaskLayer* Active = ActiveLayer.load();
	return Active ? *Active : ProcessLayer();
}

FSandboxVisibilityMaskLayer* FSandboxVisibilityMaskLayer::SetActive(FSandboxVisibilityMaskLayer* Layer)
{
	return ActiveLayer.exchange(Layer);
}

bool FSandboxVisibilityMaskLayer::HasSession() const
{
	FScopeLock Scope(&Lock);
	return LastSession != XR_NULL_HANDLE;
}

void FSandboxVisibilityMaskLayer::SetNext(PFN_xrGetInstanceProcAddr InNext)
{
	FScopeLock Scope(&Lock);
	Next = InNext;
}

void FSandboxVisibilityMaskLayer::SetMode(int32 InMode)
{
	FScopeLock Scope(&Lock);
	Mode = InMode;
}

bool FSandboxVisibilityMaskLayer::IsOn() const
{
	return Mode >= 0 ? Mode != 0 : CVarVisibilityMask.GetValueOnAnyThread() != 0;
}

void FSandboxVisibilityMaskLayer::Reset()
{
	FScopeLock Scope(&Lock);
	Next = nullptr;
	NextGetVisibilityMask = nullptr;
	NextPollEvent = nullptr;
	NextLocateViews = nullptr;
	NextCreateSession = nullptr;
	NextDestroySession = nullptr;
	Mode = -1;
	Answers.Reset();
	Told.Reset();
	ForgetSession();
}

void FSandboxVisibilityMaskLayer::ForgetSession()
{
	LastSession = XR_NULL_HANDLE;
	LastViewConfiguration = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
	Fovs.Reset();
	EmptyViews = 0;
	PollsSinceAsk = 0;
	EventsSent = 0;
}

TArray<FSandboxVisibilityMaskLayer::FViewAnswer> FSandboxVisibilityMaskLayer::GetAnswers() const
{
	FScopeLock Scope(&Lock);
	return Answers;
}

int32 FSandboxVisibilityMaskLayer::GetEventsSent() const
{
	FScopeLock Scope(&Lock);
	return EventsSent;
}

XrResult FSandboxVisibilityMaskLayer::GetInstanceProcAddr(XrInstance Instance, const char* Name, PFN_xrVoidFunction* Function)
{
	FSandboxVisibilityMaskLayer& Layer = Get();
	PFN_xrGetInstanceProcAddr Chained = nullptr;
	{
		FScopeLock Scope(&Layer.Lock);
		Chained = Layer.Next;
	}
	if (!Chained)
	{
		return XR_ERROR_INITIALIZATION_FAILED;
	}
	const XrResult Result = Chained(Instance, Name, Function);
	if (XR_FAILED(Result) || !Name || !Function || !*Function)
	{
		return Result;
	}
	using SandboxVisibilityMask::CastFunction;
	FScopeLock Scope(&Layer.Lock);
	if (FCStringAnsi::Strcmp(Name, "xrGetInstanceProcAddr") == 0)
	{
		// whoever looks the lookup itself up keeps going through the layer
		*Function = CastFunction<PFN_xrVoidFunction>(&FSandboxVisibilityMaskLayer::GetInstanceProcAddr);
	}
	else if (FCStringAnsi::Strcmp(Name, "xrGetVisibilityMaskKHR") == 0)
	{
		Layer.NextGetVisibilityMask = CastFunction<PFN_xrGetVisibilityMaskKHR>(*Function);
		*Function = CastFunction<PFN_xrVoidFunction>(&FSandboxVisibilityMaskLayer::GetVisibilityMask);
	}
	else if (FCStringAnsi::Strcmp(Name, "xrPollEvent") == 0)
	{
		Layer.NextPollEvent = CastFunction<PFN_xrPollEvent>(*Function);
		*Function = CastFunction<PFN_xrVoidFunction>(&FSandboxVisibilityMaskLayer::PollEvent);
	}
	else if (FCStringAnsi::Strcmp(Name, "xrLocateViews") == 0)
	{
		Layer.NextLocateViews = CastFunction<PFN_xrLocateViews>(*Function);
		*Function = CastFunction<PFN_xrVoidFunction>(&FSandboxVisibilityMaskLayer::LocateViews);
	}
	else if (FCStringAnsi::Strcmp(Name, "xrCreateSession") == 0)
	{
		Layer.NextCreateSession = CastFunction<PFN_xrCreateSession>(*Function);
		*Function = CastFunction<PFN_xrVoidFunction>(&FSandboxVisibilityMaskLayer::CreateSession);
	}
	else if (FCStringAnsi::Strcmp(Name, "xrDestroySession") == 0)
	{
		Layer.NextDestroySession = CastFunction<PFN_xrDestroySession>(*Function);
		*Function = CastFunction<PFN_xrVoidFunction>(&FSandboxVisibilityMaskLayer::DestroySession);
	}
	return Result;
}

XrResult FSandboxVisibilityMaskLayer::GetVisibilityMask(XrSession Session, XrViewConfigurationType ViewConfigurationType,
	uint32_t ViewIndex, XrVisibilityMaskTypeKHR VisibilityMaskType, XrVisibilityMaskKHR* VisibilityMask)
{
	return Get().OnGetVisibilityMask(Session, ViewConfigurationType, ViewIndex, VisibilityMaskType, VisibilityMask);
}

XrResult FSandboxVisibilityMaskLayer::PollEvent(XrInstance Instance, XrEventDataBuffer* EventData)
{
	return Get().OnPollEvent(Instance, EventData);
}

XrResult FSandboxVisibilityMaskLayer::LocateViews(XrSession Session, const XrViewLocateInfo* ViewLocateInfo, XrViewState* ViewState,
	uint32_t ViewCapacityInput, uint32_t* ViewCountOutput, XrView* Views)
{
	return Get().OnLocateViews(Session, ViewLocateInfo, ViewState, ViewCapacityInput, ViewCountOutput, Views);
}

XrResult FSandboxVisibilityMaskLayer::CreateSession(XrInstance Instance, const XrSessionCreateInfo* CreateInfo, XrSession* Session)
{
	FSandboxVisibilityMaskLayer& Layer = Get();
	PFN_xrCreateSession Chained = nullptr;
	{
		FScopeLock Scope(&Layer.Lock);
		Chained = Layer.NextCreateSession;
		// a new session starts with nothing heard: its mask is asked for again by the engine
		Layer.ForgetSession();
	}
	return Chained ? Chained(Instance, CreateInfo, Session) : XR_ERROR_FUNCTION_UNSUPPORTED;
}

XrResult FSandboxVisibilityMaskLayer::DestroySession(XrSession Session)
{
	FSandboxVisibilityMaskLayer& Layer = Get();
	PFN_xrDestroySession Chained = nullptr;
	{
		FScopeLock Scope(&Layer.Lock);
		Chained = Layer.NextDestroySession;
		// nothing is asked of a session once it is going, nor is the engine told of one
		if (Session == Layer.LastSession)
		{
			Layer.ForgetSession();
		}
	}
	return Chained ? Chained(Session) : XR_ERROR_FUNCTION_UNSUPPORTED;
}

XrResult FSandboxVisibilityMaskLayer::OnLocateViews(XrSession Session, const XrViewLocateInfo* ViewLocateInfo, XrViewState* ViewState,
	uint32_t ViewCapacityInput, uint32_t* ViewCountOutput, XrView* Views)
{
	// The runtime is called outside the lock (AQ-7): the render thread locates the views every frame, and the lock is only for
	// what the layer keeps.
	PFN_xrLocateViews Chained = nullptr;
	{
		FScopeLock Scope(&Lock);
		Chained = NextLocateViews;
	}
	if (!Chained)
	{
		return XR_ERROR_FUNCTION_UNSUPPORTED;
	}
	const XrResult Result = Chained(Session, ViewLocateInfo, ViewState, ViewCapacityInput, ViewCountOutput, Views);
	FScopeLock Scope(&Lock);
	if (XR_FAILED(Result) || !Views || !ViewCountOutput || ViewCapacityInput == 0 || !ViewLocateInfo
		|| ViewLocateInfo->viewConfigurationType != LastViewConfiguration)
	{
		return Result;
	}
	// Each eye's field of view, for the share its hidden area takes; asked of the runtime again once it is known for an eye whose
	// hidden area came before it.
	const uint32 Count = FMath::Min(*ViewCountOutput, ViewCapacityInput);
	if (Fovs.Num() < static_cast<int32>(Count))
	{
		Fovs.SetNum(Count);
	}
	for (uint32 View = 0; View < Count; ++View)
	{
		Fovs[View] = Views[View].fov;
		if (Session == LastSession && Answers.IsValidIndex(View) && Answers[View].HiddenTriangles > 0 && Answers[View].HiddenShare < 0.0)
		{
			Answers[View].HiddenShare = AskHiddenShare(Session, LastViewConfiguration, View);
			Tell(View, TEXT("its share of the view"));
		}
	}
	return Result;
}

FSandboxVisibilityMaskLayer::FViewAnswer& FSandboxVisibilityMaskLayer::Answer(uint32 ViewIndex)
{
	if (Answers.Num() <= static_cast<int32>(ViewIndex))
	{
		Answers.SetNum(ViewIndex + 1);
	}
	return Answers[ViewIndex];
}

void FSandboxVisibilityMaskLayer::MarkEmpty(uint32 ViewIndex, bool bEmpty)
{
	if (ViewIndex >= MaxViews)
	{
		return;
	}
	if (bEmpty)
	{
		EmptyViews |= 1u << ViewIndex;
	}
	else
	{
		EmptyViews &= ~(1u << ViewIndex);
	}
}

void FSandboxVisibilityMaskLayer::Tell(uint32 ViewIndex, const TCHAR* What)
{
	if (Told.Num() <= static_cast<int32>(ViewIndex))
	{
		Told.SetNum(ViewIndex + 1);
	}
	const FViewAnswer& Now = Answers[ViewIndex];
	FViewAnswer& Before = Told[ViewIndex];
	if (Now.VisibleTriangles == Before.VisibleTriangles && Now.HiddenTriangles == Before.HiddenTriangles
		&& Now.HiddenShare == Before.HiddenShare && Now.bVisibleMade == Before.bVisibleMade && Now.LastFailure == Before.LastFailure)
	{
		return;
	}
	Before = Now;
	const FString Share = Now.HiddenShare >= 0.0 ? FString::Printf(TEXT("%.1f%% of the view"), 100.0 * Now.HiddenShare) : FString(TEXT("share not yet known"));
	const FString Failure = Now.LastFailure != XR_SUCCESS ? FString::Printf(TEXT("; the runtime's last answer an error, %d"), static_cast<int32>(Now.LastFailure)) : FString();
	UE_LOG(LogSandboxXR, Display, TEXT("The lenses' mask, eye %u (%s): the runtime's visible area %d triangles, its hidden area %d triangles (%s)%s%s"),
		ViewIndex, What, Now.VisibleTriangles, Now.HiddenTriangles, *Share,
		Now.bVisibleMade ? TEXT("; the visible area given to the engine is the whole view") : TEXT(""), *Failure);
}

int32 FSandboxVisibilityMaskLayer::AskHiddenTriangles(XrSession Session, XrViewConfigurationType ViewConfigurationType, uint32 ViewIndex) const
{
	if (!NextGetVisibilityMask || Session == XR_NULL_HANDLE)
	{
		return 0;
	}
	XrVisibilityMaskKHR Mask = { XR_TYPE_VISIBILITY_MASK_KHR };
	if (XR_FAILED(NextGetVisibilityMask(Session, ViewConfigurationType, ViewIndex, XR_VISIBILITY_MASK_TYPE_HIDDEN_TRIANGLE_MESH_KHR, &Mask)))
	{
		return 0;
	}
	return static_cast<int32>(Mask.indexCountOutput / 3);
}

double FSandboxVisibilityMaskLayer::AskHiddenShare(XrSession Session, XrViewConfigurationType ViewConfigurationType, uint32 ViewIndex) const
{
	if (!NextGetVisibilityMask || Session == XR_NULL_HANDLE || !Fovs.IsValidIndex(ViewIndex))
	{
		return -1.0;
	}
	XrVisibilityMaskKHR Mask = { XR_TYPE_VISIBILITY_MASK_KHR };
	if (XR_FAILED(NextGetVisibilityMask(Session, ViewConfigurationType, ViewIndex, XR_VISIBILITY_MASK_TYPE_HIDDEN_TRIANGLE_MESH_KHR, &Mask))
		|| Mask.indexCountOutput == 0)
	{
		return -1.0;
	}
	TArray<XrVector2f> Vertices;
	TArray<uint32> Indices;
	Vertices.SetNumZeroed(Mask.vertexCountOutput);
	Indices.SetNumZeroed(Mask.indexCountOutput);
	Mask.vertexCapacityInput = Mask.vertexCountOutput;
	Mask.indexCapacityInput = Mask.indexCountOutput;
	Mask.vertices = Vertices.GetData();
	Mask.indices = Indices.GetData();
	if (XR_FAILED(NextGetVisibilityMask(Session, ViewConfigurationType, ViewIndex, XR_VISIBILITY_MASK_TYPE_HIDDEN_TRIANGLE_MESH_KHR, &Mask)))
	{
		return -1.0;
	}
	return SandboxVisibilityMask::CoveredShare(Mask.vertices, FMath::Min(Mask.vertexCountOutput, Mask.vertexCapacityInput), Mask.indices,
		FMath::Min(Mask.indexCountOutput, Mask.indexCapacityInput), Fovs[ViewIndex]);
}

XrResult FSandboxVisibilityMaskLayer::OnGetVisibilityMask(XrSession Session, XrViewConfigurationType ViewConfigurationType, uint32_t ViewIndex,
	XrVisibilityMaskTypeKHR VisibilityMaskType, XrVisibilityMaskKHR* VisibilityMask)
{
	// The runtime is called outside the lock, as in OnLocateViews (AQ-7); a count of the hidden area asked below, once a session, is
	// still asked under it.
	PFN_xrGetVisibilityMaskKHR Chained = nullptr;
	{
		FScopeLock Scope(&Lock);
		Chained = NextGetVisibilityMask;
	}
	if (!Chained)
	{
		return XR_ERROR_FUNCTION_UNSUPPORTED;
	}
	XrResult Result = Chained(Session, ViewConfigurationType, ViewIndex, VisibilityMaskType, VisibilityMask);
	FScopeLock Scope(&Lock);
	if (!VisibilityMask || Session == XR_NULL_HANDLE)
	{
		return Result;
	}
	if (Session != LastSession || ViewConfigurationType != LastViewConfiguration)
	{
		if (ViewConfigurationType != LastViewConfiguration)
		{
			Fovs.Reset();
		}
		LastSession = Session;
		LastViewConfiguration = ViewConfigurationType;
	}
	FViewAnswer& Now = Answer(ViewIndex);
	const bool bHiddenAsked = VisibilityMaskType == XR_VISIBILITY_MASK_TYPE_HIDDEN_TRIANGLE_MESH_KHR;
	const bool bVisibleAsked = VisibilityMaskType == XR_VISIBILITY_MASK_TYPE_VISIBLE_TRIANGLE_MESH_KHR;
	if (XR_FAILED(Result))
	{
		// told as it is, and the eye counted as without a mask; the answer goes to the engine unchanged
		Now.LastFailure = Result;
		if (bHiddenAsked || bVisibleAsked)
		{
			MarkEmpty(ViewIndex, true);
		}
		Tell(ViewIndex, bHiddenAsked ? TEXT("hidden area asked") : TEXT("visible area asked"));
		return Result;
	}
	Now.LastFailure = XR_SUCCESS;
	const bool bCountOnly = VisibilityMask->vertexCapacityInput == 0 && VisibilityMask->indexCapacityInput == 0;
	const int32 Triangles = static_cast<int32>(VisibilityMask->indexCountOutput / 3);

	if (bHiddenAsked)
	{
		Now.HiddenTriangles = Triangles;
		if (Triangles == 0)
		{
			MarkEmpty(ViewIndex, true);
		}
		else if (!bCountOnly)
		{
			MarkEmpty(ViewIndex, false);
			if (Fovs.IsValidIndex(ViewIndex))
			{
				Now.HiddenShare = SandboxVisibilityMask::CoveredShare(VisibilityMask->vertices, FMath::Min(VisibilityMask->vertexCountOutput,
					VisibilityMask->vertexCapacityInput), VisibilityMask->indices, FMath::Min(VisibilityMask->indexCountOutput,
					VisibilityMask->indexCapacityInput), Fovs[ViewIndex]);
			}
		}
		Tell(ViewIndex, TEXT("hidden area asked"));
		return Result;
	}

	if (bVisibleAsked)
	{
		Now.VisibleTriangles = Triangles;
		Now.bVisibleMade = false;
		if (Triangles == 0)
		{
			// Asked whether the switch is on or off: the log says what the runtime has either way, and the plugin, given no visible
			// area, would never ask for the hidden one.
			const int32 Hidden = AskHiddenTriangles(Session, ViewConfigurationType, ViewIndex);
			Now.HiddenTriangles = Hidden;
			if (Hidden > 0 && IsOn())
			{
				// The runtime has what the lenses hide and nothing of what they show: the whole view stands for the latter.
				Now.bVisibleMade = true;
				VisibilityMask->vertexCountOutput = SandboxVisibilityMask::FullViewVertexCount;
				VisibilityMask->indexCountOutput = SandboxVisibilityMask::FullViewIndexCount;
				if (!bCountOnly)
				{
					if (VisibilityMask->vertexCapacityInput < SandboxVisibilityMask::FullViewVertexCount
						|| VisibilityMask->indexCapacityInput < SandboxVisibilityMask::FullViewIndexCount
						|| !VisibilityMask->vertices || !VisibilityMask->indices)
					{
						return XR_ERROR_SIZE_INSUFFICIENT;
					}
					SandboxVisibilityMask::FullView(VisibilityMask->vertices, VisibilityMask->indices);
				}
				Result = XR_SUCCESS;
			}
			else
			{
				MarkEmpty(ViewIndex, true);
			}
		}
		Tell(ViewIndex, TEXT("visible area asked"));
	}
	return Result;
}

XrResult FSandboxVisibilityMaskLayer::OnPollEvent(XrInstance Instance, XrEventDataBuffer* EventData)
{
	PFN_xrPollEvent Chained = nullptr;
	{
		FScopeLock Scope(&Lock);
		Chained = NextPollEvent;
	}
	if (!Chained)
	{
		return XR_ERROR_FUNCTION_UNSUPPORTED;
	}
	const XrResult Result = Chained(Instance, EventData);
	if (Result != XR_EVENT_UNAVAILABLE || !EventData)
	{
		return Result;
	}
	FScopeLock Scope(&Lock);
	if (!IsOn() || EmptyViews == 0 || LastSession == XR_NULL_HANDLE || EventsSent >= MaxEvents)
	{
		return Result;
	}
	if (++PollsSinceAsk < PollsBetweenAsks)
	{
		return Result;
	}
	PollsSinceAsk = 0;
	// Only the eyes the engine got nothing for: an eye whose mask the runtime still lacks says nothing, however the other went.
	int32 Came = -1;
	for (uint32 View = 0; View < MaxViews && Came < 0; ++View)
	{
		if ((EmptyViews & (1u << View)) != 0 && AskHiddenTriangles(LastSession, LastViewConfiguration, View) > 0)
		{
			Came = static_cast<int32>(View);
		}
	}
	if (Came < 0)
	{
		return Result;
	}
	// The runtime has a mask now that it had none when the engine asked: the event it would send itself makes the engine ask again,
	// for every eye; what it still gets nothing for is marked again then.
	XrEventDataVisibilityMaskChangedKHR* Changed = reinterpret_cast<XrEventDataVisibilityMaskChangedKHR*>(EventData);
	Changed->type = XR_TYPE_EVENT_DATA_VISIBILITY_MASK_CHANGED_KHR;
	Changed->next = nullptr;
	Changed->session = LastSession;
	Changed->viewConfigurationType = LastViewConfiguration;
	Changed->viewIndex = static_cast<uint32>(Came);
	EmptyViews = 0;
	++EventsSent;
	UE_LOG(LogSandboxXR, Display, TEXT("The lenses' mask: the runtime has a hidden area for eye %d now that it gave none; the engine is told to ask again (%d of %d)"),
		Came, EventsSent, MaxEvents);
	return XR_SUCCESS;
}
