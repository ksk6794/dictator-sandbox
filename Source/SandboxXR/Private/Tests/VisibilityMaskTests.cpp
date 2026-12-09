#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "SandboxVisibilityMask.h"

// The lenses' mask layer against a made-up runtime (decision 538): what the engine's OpenXR plugin gets back for each answer a
// runtime may give. The plugin's own calls are written here as it makes them (OpenXRHMD.cpp, BuildOcclusionMesh): a call for the
// counts, then one with room for them.
namespace
{
	const EAutomationTestFlags MaskTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	struct FFakeRuntime
	{
		TArray<XrVector2f> Visible;
		TArray<uint32> VisibleIndices;
		TArray<XrVector2f> Hidden;
		TArray<uint32> HiddenIndices;
		// the eyes past this one have no hidden area (the one-eyed runtime)
		uint32 HiddenViews = 2;
		XrResult Failure = XR_SUCCESS;
		int32 Polls = 0;
		int32 Asks = 0;
		XrSession Destroyed = XR_NULL_HANDLE;
	};
	FFakeRuntime* Runtime = nullptr;

	XrResult FillMask(const TArray<XrVector2f>& Vertices, const TArray<uint32>& Indices, XrVisibilityMaskKHR* Mask)
	{
		Mask->vertexCountOutput = Vertices.Num();
		Mask->indexCountOutput = Indices.Num();
		if (Mask->vertexCapacityInput == 0 && Mask->indexCapacityInput == 0)
		{
			return XR_SUCCESS;
		}
		if (Mask->vertexCapacityInput < static_cast<uint32>(Vertices.Num()) || Mask->indexCapacityInput < static_cast<uint32>(Indices.Num()))
		{
			return XR_ERROR_SIZE_INSUFFICIENT;
		}
		for (int32 Index = 0; Index < Vertices.Num(); ++Index)
		{
			Mask->vertices[Index] = Vertices[Index];
		}
		for (int32 Index = 0; Index < Indices.Num(); ++Index)
		{
			Mask->indices[Index] = Indices[Index];
		}
		return XR_SUCCESS;
	}

	XRAPI_ATTR XrResult XRAPI_CALL FakeGetVisibilityMask(XrSession Session, XrViewConfigurationType, uint32_t View, XrVisibilityMaskTypeKHR Type, XrVisibilityMaskKHR* Mask)
	{
		++Runtime->Asks;
		if (Session == Runtime->Destroyed)
		{
			return XR_ERROR_HANDLE_INVALID;
		}
		if (Runtime->Failure != XR_SUCCESS)
		{
			return Runtime->Failure;
		}
		static const TArray<XrVector2f> NoVertices;
		static const TArray<uint32> NoIndices;
		if (Type == XR_VISIBILITY_MASK_TYPE_VISIBLE_TRIANGLE_MESH_KHR)
		{
			return FillMask(Runtime->Visible, Runtime->VisibleIndices, Mask);
		}
		return View < Runtime->HiddenViews ? FillMask(Runtime->Hidden, Runtime->HiddenIndices, Mask) : FillMask(NoVertices, NoIndices, Mask);
	}

	XRAPI_ATTR XrResult XRAPI_CALL FakeCreateSession(XrInstance, const XrSessionCreateInfo*, XrSession* Session)
	{
		*Session = reinterpret_cast<XrSession>(2);
		return XR_SUCCESS;
	}

	XRAPI_ATTR XrResult XRAPI_CALL FakeDestroySession(XrSession Session)
	{
		Runtime->Destroyed = Session;
		return XR_SUCCESS;
	}

	XRAPI_ATTR XrResult XRAPI_CALL FakePollEvent(XrInstance, XrEventDataBuffer*)
	{
		++Runtime->Polls;
		return XR_EVENT_UNAVAILABLE;
	}

	XRAPI_ATTR XrResult XRAPI_CALL FakeLocateViews(XrSession, const XrViewLocateInfo*, XrViewState*, uint32_t Capacity, uint32_t* Count, XrView* Views)
	{
		*Count = 2;
		for (uint32 View = 0; View < FMath::Min(Capacity, 2u); ++View)
		{
			// 45 degrees every way: the view is the square of side 2 in the tangent plane
			Views[View].fov = { -PI / 4.0f, PI / 4.0f, PI / 4.0f, -PI / 4.0f };
		}
		return XR_SUCCESS;
	}

	XRAPI_ATTR XrResult XRAPI_CALL FakeGetInstanceProcAddr(XrInstance, const char* Name, PFN_xrVoidFunction* Function)
	{
		if (FCStringAnsi::Strcmp(Name, "xrGetVisibilityMaskKHR") == 0)
		{
			*Function = SandboxVisibilityMask::CastFunction<PFN_xrVoidFunction>(&FakeGetVisibilityMask);
		}
		else if (FCStringAnsi::Strcmp(Name, "xrPollEvent") == 0)
		{
			*Function = SandboxVisibilityMask::CastFunction<PFN_xrVoidFunction>(&FakePollEvent);
		}
		else if (FCStringAnsi::Strcmp(Name, "xrLocateViews") == 0)
		{
			*Function = SandboxVisibilityMask::CastFunction<PFN_xrVoidFunction>(&FakeLocateViews);
		}
		else if (FCStringAnsi::Strcmp(Name, "xrCreateSession") == 0)
		{
			*Function = SandboxVisibilityMask::CastFunction<PFN_xrVoidFunction>(&FakeCreateSession);
		}
		else if (FCStringAnsi::Strcmp(Name, "xrDestroySession") == 0)
		{
			*Function = SandboxVisibilityMask::CastFunction<PFN_xrVoidFunction>(&FakeDestroySession);
		}
		else
		{
			*Function = nullptr;
			return XR_ERROR_FUNCTION_UNSUPPORTED;
		}
		return XR_SUCCESS;
	}

	// The test's layer takes every OpenXR call of the process while it runs: not in a process whose own layer has a session.
	bool NoSessionHere(FAutomationTestBase& Test)
	{
		if (FSandboxVisibilityMaskLayer::Get().HasSession())
		{
			Test.AddInfo(TEXT("this process has a headset session: the lenses' mask tests are not run in it"));
			return false;
		}
		return true;
	}

	// One triangle with corners at three corners of the 45-degree view: half of it.
	void HalfHidden(FFakeRuntime& Fake)
	{
		Fake.Hidden = { { -1.0f, -1.0f }, { 1.0f, -1.0f }, { 1.0f, 1.0f } };
		Fake.HiddenIndices = { 0, 1, 2 };
	}

	// The test's own layer over the made-up runtime, put back as it was at the end.
	struct FScopedLayer
	{
		FFakeRuntime Fake;
		FSandboxVisibilityMaskLayer Layer;
		FSandboxVisibilityMaskLayer* Before = nullptr;
		PFN_xrGetVisibilityMaskKHR GetMask = nullptr;
		PFN_xrPollEvent Poll = nullptr;
		PFN_xrLocateViews Locate = nullptr;
		PFN_xrCreateSession Create = nullptr;
		PFN_xrDestroySession Destroy = nullptr;
		XrSession Session = reinterpret_cast<XrSession>(1);

		explicit FScopedLayer(int32 Mode = 1)
		{
			Runtime = &Fake;
			Before = FSandboxVisibilityMaskLayer::SetActive(&Layer);
			Layer.SetNext(&FakeGetInstanceProcAddr);
			Layer.SetMode(Mode);
			FSandboxVisibilityMaskLayer::GetInstanceProcAddr(XR_NULL_HANDLE, "xrGetVisibilityMaskKHR", reinterpret_cast<PFN_xrVoidFunction*>(&GetMask));
			FSandboxVisibilityMaskLayer::GetInstanceProcAddr(XR_NULL_HANDLE, "xrPollEvent", reinterpret_cast<PFN_xrVoidFunction*>(&Poll));
			FSandboxVisibilityMaskLayer::GetInstanceProcAddr(XR_NULL_HANDLE, "xrLocateViews", reinterpret_cast<PFN_xrVoidFunction*>(&Locate));
			FSandboxVisibilityMaskLayer::GetInstanceProcAddr(XR_NULL_HANDLE, "xrCreateSession", reinterpret_cast<PFN_xrVoidFunction*>(&Create));
			FSandboxVisibilityMaskLayer::GetInstanceProcAddr(XR_NULL_HANDLE, "xrDestroySession", reinterpret_cast<PFN_xrVoidFunction*>(&Destroy));
		}

		~FScopedLayer()
		{
			FSandboxVisibilityMaskLayer::SetActive(Before);
			Runtime = nullptr;
		}

		// Polls as the engine makes them, once a frame; how many went by before one brought an event, 0 for none.
		int32 PollUntilEvent(int32 Polls, XrEventDataBuffer& Event)
		{
			for (int32 Count = 0; Count < Polls; ++Count)
			{
				Event = { XR_TYPE_EVENT_DATA_BUFFER };
				if (Poll(XR_NULL_HANDLE, &Event) == XR_SUCCESS)
				{
					return Count + 1;
				}
			}
			return 0;
		}

		void LocateViews()
		{
			XrView Views[2] = { { XR_TYPE_VIEW }, { XR_TYPE_VIEW } };
			uint32_t Count = 0;
			XrViewState State = { XR_TYPE_VIEW_STATE };
			XrViewLocateInfo Info = { XR_TYPE_VIEW_LOCATE_INFO };
			Info.viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
			Locate(Session, &Info, &State, 2, &Count, Views);
		}

		// As the plugin asks: the counts, then the triangles; false where it would give the eye up.
		bool Ask(XrVisibilityMaskTypeKHR Type, uint32 View, TArray<XrVector2f>& OutVertices, TArray<uint32>& OutIndices)
		{
			XrVisibilityMaskKHR Mask = { XR_TYPE_VISIBILITY_MASK_KHR };
			if (XR_FAILED(GetMask(Session, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, View, Type, &Mask)) || Mask.indexCountOutput == 0)
			{
				return false;
			}
			OutVertices.SetNumZeroed(Mask.vertexCountOutput);
			OutIndices.SetNumZeroed(Mask.indexCountOutput);
			Mask.vertexCapacityInput = Mask.vertexCountOutput;
			Mask.indexCapacityInput = Mask.indexCountOutput;
			Mask.vertices = OutVertices.GetData();
			Mask.indices = OutIndices.GetData();
			return XR_SUCCEEDED(GetMask(Session, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, View, Type, &Mask));
		}

		// The plugin's BuildOcclusionMeshes for both eyes: the visible area first, the hidden one only if it came.
		bool Build()
		{
			bool bAny = false;
			for (uint32 View = 0; View < 2; ++View)
			{
				TArray<XrVector2f> Vertices;
				TArray<uint32> Indices;
				if (Ask(XR_VISIBILITY_MASK_TYPE_VISIBLE_TRIANGLE_MESH_KHR, View, Vertices, Indices)
					&& Ask(XR_VISIBILITY_MASK_TYPE_HIDDEN_TRIANGLE_MESH_KHR, View, Vertices, Indices))
				{
					bAny = true;
				}
			}
			return bAny;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxMaskShareTest, "DictatorSandbox.XR.VisibilityMask.ShareOfTheView", MaskTestFlags)
bool FSandboxMaskShareTest::RunTest(const FString& Parameters)
{
	const XrFovf Fov = { -PI / 4.0f, PI / 4.0f, PI / 4.0f, -PI / 4.0f };
	const XrVector2f Vertices[] = { { -1.0f, -1.0f }, { 1.0f, -1.0f }, { 1.0f, 1.0f }, { -1.0f, 1.0f } };
	const uint32 One[] = { 0, 1, 2 };
	const uint32 Two[] = { 0, 1, 2, 0, 2, 3 };
	TestEqual(TEXT("a triangle over half the square"), SandboxVisibilityMask::CoveredShare(Vertices, 4, One, 3, Fov), 0.5, 1e-6);
	TestEqual(TEXT("two over all of it"), SandboxVisibilityMask::CoveredShare(Vertices, 4, Two, 6, Fov), 1.0, 1e-6);
	const uint32 Out[] = { 0, 1, 9 };
	TestEqual(TEXT("a corner past the list is left out"), SandboxVisibilityMask::CoveredShare(Vertices, 4, Out, 3, Fov), 0.0, 1e-9);
	XrVector2f Full[SandboxVisibilityMask::FullViewVertexCount];
	uint32 FullIndices[SandboxVisibilityMask::FullViewIndexCount];
	SandboxVisibilityMask::FullView(Full, FullIndices);
	TestEqual(TEXT("the whole view's rectangle covers the view (the share held at 1)"), SandboxVisibilityMask::CoveredShare(Full, 4, FullIndices, 6, Fov), 1.0, 1e-6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxMaskPassThroughTest, "DictatorSandbox.XR.VisibilityMask.BothGivenPassThrough", MaskTestFlags)
bool FSandboxMaskPassThroughTest::RunTest(const FString& Parameters)
{
	if (!NoSessionHere(*this))
	{
		return true;
	}
	FScopedLayer Scope;
	HalfHidden(Scope.Fake);
	Scope.Fake.Visible = { { -1.0f, 1.0f }, { -1.0f, -1.0f }, { 1.0f, 1.0f } };
	Scope.Fake.VisibleIndices = { 0, 1, 2 };
	Scope.LocateViews();
	TArray<XrVector2f> Vertices;
	TArray<uint32> Indices;
	TestTrue(TEXT("the visible area is the runtime's"), Scope.Ask(XR_VISIBILITY_MASK_TYPE_VISIBLE_TRIANGLE_MESH_KHR, 0, Vertices, Indices));
	TestEqual(TEXT("its three corners"), Vertices.Num(), 3);
	TestEqual(TEXT("as the runtime has them"), Vertices[0].y, 1.0f);
	TestTrue(TEXT("and the hidden one"), Scope.Ask(XR_VISIBILITY_MASK_TYPE_HIDDEN_TRIANGLE_MESH_KHR, 0, Vertices, Indices));
	TestEqual(TEXT("its corner"), Vertices[1].x, 1.0f);
	const TArray<FSandboxVisibilityMaskLayer::FViewAnswer> Answers = Scope.Layer.GetAnswers();
	TestFalse(TEXT("nothing made"), Answers[0].bVisibleMade);
	TestEqual(TEXT("the hidden share measured"), Answers[0].HiddenShare, 0.5, 1e-6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxMaskHiddenOnlyTest, "DictatorSandbox.XR.VisibilityMask.HiddenOnlyGetsTheWholeView", MaskTestFlags)
bool FSandboxMaskHiddenOnlyTest::RunTest(const FString& Parameters)
{
	if (!NoSessionHere(*this))
	{
		return true;
	}
	{
		FScopedLayer Scope;
		HalfHidden(Scope.Fake);
		Scope.LocateViews();
		TestTrue(TEXT("the plugin builds both eyes' masks"), Scope.Build());
		TArray<XrVector2f> Vertices;
		TArray<uint32> Indices;
		TestTrue(TEXT("the visible area answered"), Scope.Ask(XR_VISIBILITY_MASK_TYPE_VISIBLE_TRIANGLE_MESH_KHR, 1, Vertices, Indices));
		TestEqual(TEXT("as the whole view's four corners"), Vertices.Num(), 4);
		TestEqual(TEXT("and two triangles"), Indices.Num(), 6);
		TestTrue(TEXT("far past the field of view"), Vertices[0].x < -2.0f && Vertices[2].y > 2.0f);
		XrVisibilityMaskKHR Small = { XR_TYPE_VISIBILITY_MASK_KHR };
		XrVector2f Two[2];
		uint32 Three[3];
		Small.vertexCapacityInput = 2;
		Small.indexCapacityInput = 3;
		Small.vertices = Two;
		Small.indices = Three;
		TestEqual(TEXT("too little room is said so"), Scope.GetMask(Scope.Session, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 0,
			XR_VISIBILITY_MASK_TYPE_VISIBLE_TRIANGLE_MESH_KHR, &Small), XR_ERROR_SIZE_INSUFFICIENT);
		TestTrue(TEXT("the hidden area is the runtime's"), Scope.Ask(XR_VISIBILITY_MASK_TYPE_HIDDEN_TRIANGLE_MESH_KHR, 1, Vertices, Indices));
		TestEqual(TEXT("its three corners"), Vertices.Num(), 3);
		TestTrue(TEXT("the answer says it was made"), Scope.Layer.GetAnswers()[1].bVisibleMade);
		TestEqual(TEXT("the runtime's visible area had nothing"), Scope.Layer.GetAnswers()[1].VisibleTriangles, 0);
	}
	{
		FScopedLayer Off(0);
		HalfHidden(Off.Fake);
		TestFalse(TEXT("switched off, the plugin gives the mask up as it does without the layer"), Off.Build());
		TestEqual(TEXT("and the log still says the runtime has a hidden area"), Off.Layer.GetAnswers()[0].HiddenTriangles, 1);
		for (int32 Poll = 0; Poll < 3 * FSandboxVisibilityMaskLayer::PollsBetweenAsks; ++Poll)
		{
			XrEventDataBuffer Event = { XR_TYPE_EVENT_DATA_BUFFER };
			TestEqual(TEXT("and is told nothing"), Off.Poll(XR_NULL_HANDLE, &Event), XR_EVENT_UNAVAILABLE);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxMaskLaterTest, "DictatorSandbox.XR.VisibilityMask.LaterMaskIsAskedAgain", MaskTestFlags)
bool FSandboxMaskLaterTest::RunTest(const FString& Parameters)
{
	if (!NoSessionHere(*this))
	{
		return true;
	}
	FScopedLayer Scope;
	TestFalse(TEXT("a runtime with no mask: the plugin gives it up"), Scope.Build());
	auto PollUntilEvent = [&Scope](int32 Polls, XrEventDataBuffer& Event)
	{
		for (int32 Poll = 0; Poll < Polls; ++Poll)
		{
			Event = { XR_TYPE_EVENT_DATA_BUFFER };
			if (Scope.Poll(XR_NULL_HANDLE, &Event) == XR_SUCCESS)
			{
				return Poll + 1;
			}
		}
		return 0;
	};
	XrEventDataBuffer Event = { XR_TYPE_EVENT_DATA_BUFFER };
	TestEqual(TEXT("no word while the runtime has none"), PollUntilEvent(5 * FSandboxVisibilityMaskLayer::PollsBetweenAsks, Event), 0);
	HalfHidden(Scope.Fake);
	const int32 After = PollUntilEvent(2 * FSandboxVisibilityMaskLayer::PollsBetweenAsks, Event);
	TestTrue(TEXT("once it has one, a word within a second of polls"), After > 0 && After <= FSandboxVisibilityMaskLayer::PollsBetweenAsks);
	const XrEventDataVisibilityMaskChangedKHR* Changed = reinterpret_cast<const XrEventDataVisibilityMaskChangedKHR*>(&Event);
	TestEqual(TEXT("the runtime's own event"), Changed->type, XR_TYPE_EVENT_DATA_VISIBILITY_MASK_CHANGED_KHR);
	TestEqual(TEXT("for the session the plugin asked in"), Changed->session, Scope.Session);
	TestEqual(TEXT("one word"), Scope.Layer.GetEventsSent(), 1);
	TestTrue(TEXT("the plugin, asking again, builds the mask"), Scope.Build());
	TestEqual(TEXT("and is told nothing more"), PollUntilEvent(3 * FSandboxVisibilityMaskLayer::PollsBetweenAsks, Event), 0);
	TestTrue(TEXT("the runtime's polls all went through"), Scope.Fake.Polls > 5 * FSandboxVisibilityMaskLayer::PollsBetweenAsks);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxMaskSessionGoneTest, "DictatorSandbox.XR.VisibilityMask.SessionGoneIsAskedNoMore", MaskTestFlags)
bool FSandboxMaskSessionGoneTest::RunTest(const FString& Parameters)
{
	if (!NoSessionHere(*this))
	{
		return true;
	}
	FScopedLayer Scope;
	TestFalse(TEXT("no mask in the first session"), Scope.Build());
	TestEqual(TEXT("the session is destroyed"), Scope.Destroy(Scope.Session), XR_SUCCESS);
	HalfHidden(Scope.Fake);
	const int32 AsksBefore = Scope.Fake.Asks;
	XrEventDataBuffer Event = { XR_TYPE_EVENT_DATA_BUFFER };
	TestEqual(TEXT("no word about a session that is gone"), Scope.PollUntilEvent(5 * FSandboxVisibilityMaskLayer::PollsBetweenAsks, Event), 0);
	TestEqual(TEXT("and nothing asked of it"), Scope.Fake.Asks, AsksBefore);
	TestFalse(TEXT("the layer holds no session"), Scope.Layer.HasSession());
	XrSession Second = XR_NULL_HANDLE;
	TestEqual(TEXT("a new session"), Scope.Create(XR_NULL_HANDLE, nullptr, &Second), XR_SUCCESS);
	Scope.Session = Second;
	TestTrue(TEXT("whose mask the plugin builds"), Scope.Build());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxMaskOneEyeTest, "DictatorSandbox.XR.VisibilityMask.OneEyeWithoutIsNoLoop", MaskTestFlags)
bool FSandboxMaskOneEyeTest::RunTest(const FString& Parameters)
{
	if (!NoSessionHere(*this))
	{
		return true;
	}
	FScopedLayer Scope;
	HalfHidden(Scope.Fake);
	Scope.Fake.HiddenViews = 1;
	TestTrue(TEXT("the plugin builds the eye that has a mask"), Scope.Build());
	XrEventDataBuffer Event = { XR_TYPE_EVENT_DATA_BUFFER };
	TestEqual(TEXT("the other eye's want of one brings no word"), Scope.PollUntilEvent(5 * FSandboxVisibilityMaskLayer::PollsBetweenAsks, Event), 0);
	TestEqual(TEXT("none sent"), Scope.Layer.GetEventsSent(), 0);
	Scope.Fake.HiddenViews = 2;
	TestTrue(TEXT("once it has one, a word"), Scope.PollUntilEvent(2 * FSandboxVisibilityMaskLayer::PollsBetweenAsks, Event) > 0);
	TestEqual(TEXT("about that eye"), reinterpret_cast<const XrEventDataVisibilityMaskChangedKHR*>(&Event)->viewIndex, 1u);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxMaskFailureTest, "DictatorSandbox.XR.VisibilityMask.RuntimeErrorIsTold", MaskTestFlags)
bool FSandboxMaskFailureTest::RunTest(const FString& Parameters)
{
	if (!NoSessionHere(*this))
	{
		return true;
	}
	FScopedLayer Scope;
	HalfHidden(Scope.Fake);
	Scope.Fake.Failure = XR_ERROR_RUNTIME_FAILURE;
	TestFalse(TEXT("a runtime that answers with an error: the plugin gives the mask up"), Scope.Build());
	TestEqual(TEXT("the error is kept for the log"), Scope.Layer.GetAnswers()[0].LastFailure, XR_ERROR_RUNTIME_FAILURE);
	XrEventDataBuffer Event = { XR_TYPE_EVENT_DATA_BUFFER };
	TestEqual(TEXT("no word while it fails"), Scope.PollUntilEvent(3 * FSandboxVisibilityMaskLayer::PollsBetweenAsks, Event), 0);
	Scope.Fake.Failure = XR_SUCCESS;
	TestTrue(TEXT("a word once it answers"), Scope.PollUntilEvent(2 * FSandboxVisibilityMaskLayer::PollsBetweenAsks, Event) > 0);
	TestTrue(TEXT("and the plugin builds"), Scope.Build());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxMaskFovLaterTest, "DictatorSandbox.XR.VisibilityMask.ShareOnceTheViewIsKnown", MaskTestFlags)
bool FSandboxMaskFovLaterTest::RunTest(const FString& Parameters)
{
	if (!NoSessionHere(*this))
	{
		return true;
	}
	FScopedLayer Scope;
	HalfHidden(Scope.Fake);
	TestTrue(TEXT("the mask built before the views are located"), Scope.Build());
	TestTrue(TEXT("its share not yet known"), Scope.Layer.GetAnswers()[1].HiddenShare < 0.0);
	Scope.LocateViews();
	TestEqual(TEXT("known once they are"), Scope.Layer.GetAnswers()[1].HiddenShare, 0.5, 1e-6);
	return true;
}

#endif
