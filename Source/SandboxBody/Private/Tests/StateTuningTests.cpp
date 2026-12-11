#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "SandboxBodyTuning.h"
#include "SandboxParamStore.h"

namespace
{
	const EAutomationTestFlags StateTuningTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	/** FromParamsOver against FromParams for every state of the body: every number, every text and the rig the same. */
	void CompareEveryState(FAutomationTestBase& Test, const FSandboxParamStore& Store, const FString& Label)
	{
		FSandboxBodyTuning Base;
		FString Error;
		if (!Test.TestTrue(Label + TEXT(": the values without a state read"), FSandboxBodyTuning::FromParams(Store, FString(), Base, Error)))
		{
			Test.AddError(Error);
			return;
		}
		for (int32 Index = 0; Index <= static_cast<int32>(ESandboxBodyState::GetUp); ++Index)
		{
			const FString State = FSandboxBodyTuning::StateName(static_cast<ESandboxBodyState>(Index));
			FSandboxBodyTuning ByName;
			FSandboxBodyTuning Over;
			FString ByNameError;
			FString OverError;
			const bool bByName = FSandboxBodyTuning::FromParams(Store, State, ByName, ByNameError);
			const bool bOver = FSandboxBodyTuning::FromParamsOver(Store, State, Base, Over, OverError);
			const FString What = FString::Printf(TEXT("%s, %s"), *Label, *State);
			Test.TestEqual(What + TEXT(": both read"), bOver, bByName);
			Test.TestEqual(What + TEXT(": the same error"), OverError, ByNameError);
			if (!bByName || !bOver)
			{
				continue;
			}
			TArray<TPair<FString, double>> Mine;
			TArray<TPair<FString, double>> Theirs;
			Over.ListValues(Mine);
			ByName.ListValues(Theirs);
			Test.TestEqual(What + TEXT(": as many values"), Mine.Num(), Theirs.Num());
			for (int32 Value = 0; Value < FMath::Min(Mine.Num(), Theirs.Num()); ++Value)
			{
				if (Mine[Value].Key != Theirs[Value].Key || FMemory::Memcmp(&Mine[Value].Value, &Theirs[Value].Value, sizeof(double)) != 0)
				{
					Test.AddError(FString::Printf(TEXT("%s: %s is %.17g laid over and %.17g by name"), *What, *Theirs[Value].Key, Mine[Value].Value, Theirs[Value].Value));
				}
			}
			Test.TestTrue(What + TEXT(": the same texts"), Over.HasSameTexts(ByName));
			Test.TestTrue(What + TEXT(": the same rig"), Over.Rig == ByName.Rig);
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStateTuningOverTest, "DictatorSandbox.Body.Tuning.StateLaidOverIsStateByName", StateTuningTestFlags)
bool FStateTuningOverTest::RunTest(const FString& Parameters)
{
	// AQ-3: a state's tuning made from the values without a state, its own laid over by place, is what FromParams reads by name.
	TestTrue(TEXT("every value of the body's tuning lies in the struct"), FSandboxBodyTuning::ValuesHavePlaces());
	FSandboxParamStore Store = FSandboxParamStore::Get().CloneSchema();
	Store.SetDirectory(FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("Tuning")));
	FString Error;
	if (!TestTrue(TEXT("the repo's tuning loads"), Store.Load(Error)))
	{
		AddError(Error);
		return false;
	}
	CompareEveryState(*this, Store, TEXT("the files"));

	// Overrides: a state's own over the files', a value without a state the state also sets, and one no state sets.
	const uint32 Before = Store.GetRevision();
	if (!TestTrue(TEXT("overrides taken"), Store.SetOverrides(TEXT("states.flinch.muscles.legs.damping_s=0.071,muscles.arms.damping_s=0.052,")
		TEXT("states.lying.muscles.spine.stiffness_nm_per_rad=123.5,balance.lean_hips_level=1"), Error)))
	{
		AddError(Error);
		return false;
	}
	TestNotEqual(TEXT("the revision moved"), Store.GetRevision(), Before);
	CompareEveryState(*this, Store, TEXT("with overrides"));
	return true;
}

#endif
