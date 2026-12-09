#include "Misc/AutomationTest.h"
#include "SandboxBodySense.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	const EAutomationTestFlags SenseTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxBodySenseFrameTest, "DictatorSandbox.Body.Sense.FrameIsFilledByHand", SenseTestFlags)
bool FSandboxBodySenseFrameTest::RunTest(const FString& Parameters)
{
	// AQ-9: the frame a tick reads is plain data; a test makes one without a world, as a behaviour's test will.
	FSandboxBodySenseFrame Frame;
	Frame.Bodies.SetNum(3);
	FSandboxSensedBody& Pelvis = Frame.Bodies[1];
	Pelvis.InstanceBodyIndex = 1;
	Pelvis.bValid = true;
	Pelvis.WorldTransform = FTransform(FQuat(FVector::UpVector, 0.5), FVector(10.0, 20.0, 95.0));
	Pelvis.CenterOfMass = FVector(10.0, 21.0, 96.0);
	Pelvis.LinearVelocity = FVector(30.0, 0.0, -5.0);
	Pelvis.AngularVelocityRad = FVector(0.0, 0.0, 1.5);
	Pelvis.MassKg = 11.5f;

	const FSandboxSensedBody* Found = Frame.Find(1);
	TestTrue(TEXT("a body found by its index"), Found == &Frame.Bodies[1]);
	TestTrue(TEXT("read by the engine's names"), Found && Found->IsValidBodyInstance() && Found->GetCOMPosition() == FVector(10.0, 21.0, 96.0)
		&& Found->GetUnrealWorldVelocity() == FVector(30.0, 0.0, -5.0) && Found->GetUnrealWorldAngularVelocityInRadians().Z == 1.5
		&& Found->GetBodyMass() == 11.5f && Found->GetUnrealWorldTransform().GetLocation() == FVector(10.0, 20.0, 95.0));
	TestFalse(TEXT("a slot without a body is not valid"), Frame.Find(0)->IsValidBodyInstance());
	TestNull(TEXT("no slot past the bodies"), Frame.Find(3));
	TestNull(TEXT("no slot for no index"), Frame.Find(INDEX_NONE));
	TestNull(TEXT("no engine body in a frame made by hand"), Found ? Found->Engine : nullptr);
	return true;
}

#endif
