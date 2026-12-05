#include "SandboxDynamicResolution.h"

#include "DynamicResolutionState.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"
#include "LegacyScreenPercentageDriver.h"
#include "RHI.h"
#include "SandboxCore.h"
#include "SceneView.h"

namespace
{
	// Read when the first body is made (FScenarioStage::SpawnBody): the state is given to the engine once.
	TAutoConsoleVariable<int32> CVarDynamicResolution(TEXT("sandbox.DynamicResolution"), 0,
		TEXT("1: the size a frame is rendered at follows the GPU's time against sandbox.DynamicResolution.BudgetMs (for a headset)."));
	TAutoConsoleVariable<float> CVarBudgetMs(TEXT("sandbox.DynamicResolution.BudgetMs"), 9.0f,
		TEXT("The GPU's time a frame that the rendered size is held under, ms."));
	TAutoConsoleVariable<float> CVarMinPercent(TEXT("sandbox.DynamicResolution.MinPercent"), 75.0f,
		TEXT("The smallest rendered size, per cent of the full size by its side."));
	TAutoConsoleVariable<float> CVarRisePercent(TEXT("sandbox.DynamicResolution.RiseUnderPercent"), 85.0f,
		TEXT("The size goes back up only while the GPU's time is under this share of the budget, per cent."));

	// The GPU's time is the mean of this many frames: one frame's figure jumps with what else the card does.
	constexpr int32 MeanFrames = 6;
	// Frames a new size is kept before the next change: the time measured is of a frame some frames old.
	constexpr int32 HoldFrames = 8;
	// The size moves in steps of this, so that it does not change with every frame's noise.
	constexpr float ResolutionStepFraction = 0.05f;
	// Coming down, the size aims this far under the budget, so that it does not sit on the edge.
	constexpr float AimShare = 0.95f;

	float GCurrentFraction = 1.0f;

	class FSandboxDynamicResolutionState final : public IDynamicResolutionState
	{
	public:
		virtual void ResetHistory() override
		{
			Count = 0;
			SumMs = 0.0f;
		}

		// In stereo too: that is what it is for.
		virtual bool IsSupported() const override { return true; }

		virtual void SetupMainViewFamily(FSceneViewFamily& ViewFamily) override
		{
			if (ViewFamily.EngineShowFlags.ScreenPercentage)
			{
				ViewFamily.SetScreenPercentageInterface(new FLegacyScreenPercentageDriver(ViewFamily, Fraction, /*UpperBound*/ 1.0f));
			}
		}

		virtual void SetTemporalUpscaler(const UE::Renderer::Private::ITemporalUpscaler* InTemporalUpscaler) override {}

	protected:
		virtual DynamicRenderScaling::TMap<float> GetResolutionFractionsApproximation() const override
		{
			DynamicRenderScaling::TMap<float> Fractions;
			Fractions.SetAll(1.0f);
			Fractions[GDynamicPrimaryResolutionFraction] = Fraction;
			return Fractions;
		}

		virtual DynamicRenderScaling::TMap<float> GetResolutionFractionsUpperBound() const override
		{
			DynamicRenderScaling::TMap<float> Fractions;
			Fractions.SetAll(1.0f);
			return Fractions;
		}

		// The engine switches a state on by r.DynamicRes.OperationMode; this one is in only when it was asked for.
		virtual void SetEnabled(bool bEnable) override {}
		virtual bool IsEnabled() const override { return true; }

		virtual void ProcessEvent(EDynamicResolutionStateEvent Event) override
		{
			if (Event != EDynamicResolutionStateEvent::BeginFrame)
			{
				return;
			}
			const float FrameMs = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
			if (FrameMs <= 0.0f)
			{
				return;
			}
			SumMs += FrameMs;
			++Count;
			if (Hold > 0)
			{
				--Hold;
			}
			if (Count < MeanFrames)
			{
				return;
			}
			const float MeanMs = SumMs / Count;
			Count = 0;
			SumMs = 0.0f;
			if (Hold > 0)
			{
				return;
			}
			const float BudgetMs = FMath::Max(1.0f, CVarBudgetMs.GetValueOnGameThread());
			const float MinFraction = FMath::Clamp(CVarMinPercent.GetValueOnGameThread() / 100.0f, 0.5f, 1.0f);
			float Wanted = Fraction;
			if (MeanMs > BudgetMs)
			{
				// The time goes with the number of pixels, the square of the side, or less: this never asks for too little.
				Wanted = Fraction * FMath::Sqrt(BudgetMs * AimShare / MeanMs);
				Wanted = FMath::FloorToFloat(Wanted / ResolutionStepFraction) * ResolutionStepFraction;
			}
			else if (MeanMs < BudgetMs * CVarRisePercent.GetValueOnGameThread() / 100.0f)
			{
				Wanted = Fraction + ResolutionStepFraction;
			}
			Wanted = FMath::Clamp(Wanted, MinFraction, 1.0f);
			if (!FMath::IsNearlyEqual(Wanted, Fraction))
			{
				Fraction = Wanted;
				GCurrentFraction = Wanted;
				Hold = HoldFrames;
			}
		}

	private:
		float Fraction = 1.0f;
		float SumMs = 0.0f;
		int32 Count = 0;
		int32 Hold = 0;
	};
}

void FSandboxDynamicResolution::InstallIfAsked()
{
	static bool bInstalled = false;
	if (bInstalled || !GEngine || CVarDynamicResolution.GetValueOnGameThread() < 1)
	{
		return;
	}
	bInstalled = true;
	GEngine->ChangeDynamicResolutionStateAtNextFrame(MakeShared<FSandboxDynamicResolutionState>());
	UE_LOG(LogSandbox, Display, TEXT("Dynamic resolution: the rendered size follows the GPU's time, budget %.1f ms, no smaller than %.0f%%"),
		CVarBudgetMs.GetValueOnGameThread(), CVarMinPercent.GetValueOnGameThread());
}

float FSandboxDynamicResolution::GetFraction()
{
	return GCurrentFraction;
}
