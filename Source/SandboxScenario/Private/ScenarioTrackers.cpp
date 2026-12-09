#include "ScenarioTrackers.h"

#include "Components/SkeletalMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "PhysicsEngine/BodyInstance.h"
#include "SandboxBodyController.h"

void FGetUpStartTracker::OnFrame(const FScenarioFrame& Frame)
{
	const USkeletalMeshComponent* Mesh = Frame.Mesh;
	const int32 FrameIndex = Frame.FrameIndex;
	const double FixedDt = Frame.FixedDt;
	// C49: the first second of each get-up, the fastest hand and foot in it and a hand's travel in its first 0.3 s (read only).
	{
		static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
		static const FName Feet[2] = { FName(TEXT("foot_l")), FName(TEXT("foot_r")) };
		const USandboxBodyController* Rising = Frame.Controller;
		const bool bGettingUp = Rising && Rising->GetState() == ESandboxBodyState::GetUp;
		if (bGettingUp && !bWasGettingUp)
		{
			FGetUpStart& Start = GetUpStarts.AddDefaulted_GetRef();
			Start.TimeS = (FrameIndex + 1) * FixedDt;
			Start.Frame = FrameIndex;
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const FBodyInstance* Hand = Mesh->GetBodyInstance(Hands[Side]);
				Start.HandFromCm[Side] = Hand && Hand->IsValidBodyInstance() ? Hand->GetCOMPosition() : FVector::ZeroVector;
			}
		}
		// Decision 459: a clip begun after a roll is a start of its own (the roll's first second was the roll).
		if (Rising)
		{
			int32 Ended = 0;
			for (const FSandboxGetUpRoll& Roll : Rising->GetGetUpView().Rolls)
			{
				Ended += Roll.bDone && Roll.DurationS >= 0.0 ? 1 : 0;
			}
			if (Ended > GetUpRollsEnded && bGettingUp && bWasGettingUp)
			{
				FGetUpStart& Start = GetUpStarts.AddDefaulted_GetRef();
				Start.TimeS = (FrameIndex + 1) * FixedDt;
				Start.Frame = FrameIndex;
				Start.bAfterRoll = true;
				for (int32 Side = 0; Side < 2; ++Side)
				{
					const FBodyInstance* Hand = Mesh->GetBodyInstance(Hands[Side]);
					Start.HandFromCm[Side] = Hand && Hand->IsValidBodyInstance() ? Hand->GetCOMPosition() : FVector::ZeroVector;
				}
			}
			GetUpRollsEnded = Ended;
		}
		bWasGettingUp = bGettingUp;
		if (GetUpStarts.Num() > 0 && bGettingUp)
		{
			FGetUpStart& Start = GetUpStarts.Last();
			// (Counted in frames, as C47's window is: at another frame rate a time compared as a number can lose its last frame.)
			const int32 Since = FrameIndex - Start.Frame;
			const bool bInSecond = Since <= FMath::RoundToInt32(1.0 / FixedDt);
			const bool bInStart = Since <= FMath::RoundToInt32(0.3 / FixedDt);
			const bool bInGather = Since <= FMath::RoundToInt32(0.6 / FixedDt);
			const bool bInLong = Since <= FMath::RoundToInt32(1.2 / FixedDt);
			const bool bInThree = Since <= FMath::RoundToInt32(3.0 / FixedDt);
			for (int32 Side = 0; Side < 2 && bInThree; ++Side)
			{
				const FBodyInstance* Hand = Mesh->GetBodyInstance(Hands[Side]);
				const FBodyInstance* Foot = Mesh->GetBodyInstance(Feet[Side]);
				if (Hand && Hand->IsValidBodyInstance())
				{
					const double Mps = Hand->GetUnrealWorldVelocity().Size() * 0.01;
					if (Mps > Start.HandMps30)
					{
						Start.HandMps30 = Mps;
						Start.HandMps30AtS = Since * FixedDt;
						Start.HandMps30Hand = Hands[Side];
					}
				}
				if (Foot && Foot->IsValidBodyInstance())
				{
					Start.FootMps30 = FMath::Max(Start.FootMps30, Foot->GetUnrealWorldVelocity().Size() * 0.01);
				}
			}
			Start.Frames = bInSecond ? Since : Start.Frames;
			Start.Frames12 = bInLong ? Since : Start.Frames12;
			for (int32 Side = 0; Side < 2 && bInLong; ++Side)
			{
				const FBodyInstance* Hand = Mesh->GetBodyInstance(Hands[Side]);
				const FBodyInstance* Foot = Mesh->GetBodyInstance(Feet[Side]);
				if (Hand && Hand->IsValidBodyInstance() && Foot && Foot->IsValidBodyInstance())
				{
					// The start itself: the speeds, and the change of each velocity from the frame before (from the second frame on),
					// over the first 0.6 s and over the first 1.2 s.
					const FVector HandNow = Hand->GetUnrealWorldVelocity();
					const FVector FootNow = Foot->GetUnrealWorldVelocity();
					const double HandAccel = Start.bVelocitySeen ? (HandNow - Start.HandVelocityCmS[Side]).Size() * 0.01 / FixedDt : 0.0;
					const double FootAccel = Start.bVelocitySeen ? (FootNow - Start.FootVelocityCmS[Side]).Size() * 0.01 / FixedDt : 0.0;
					Start.HandMps12 = FMath::Max(Start.HandMps12, HandNow.Size() * 0.01);
					Start.FootMps12 = FMath::Max(Start.FootMps12, FootNow.Size() * 0.01);
					Start.HandAccel12Mps2 = FMath::Max(Start.HandAccel12Mps2, HandAccel);
					Start.FootAccel12Mps2 = FMath::Max(Start.FootAccel12Mps2, FootAccel);
					if (bInGather)
					{
						Start.HandMps06 = FMath::Max(Start.HandMps06, HandNow.Size() * 0.01);
						Start.FootMps06 = FMath::Max(Start.FootMps06, FootNow.Size() * 0.01);
						if (HandAccel > Start.HandAccelMps2)
						{
							Start.HandAccelAtS = Since * FixedDt;
							Start.HandAccelHand = Hands[Side];
							Start.HandAccelHeightCm = Hand->GetUnrealWorldTransform().GetLocation().Z;
						}
						Start.HandAccelMps2 = FMath::Max(Start.HandAccelMps2, HandAccel);
						Start.FootAccelMps2 = FMath::Max(Start.FootAccelMps2, FootAccel);
					}
					Start.HandVelocityCmS[Side] = HandNow;
					Start.FootVelocityCmS[Side] = FootNow;
				}
			}
			Start.bVelocitySeen = Start.bVelocitySeen || bInLong;
			for (int32 Side = 0; Side < 2 && bInSecond; ++Side)
			{
				const FBodyInstance* Hand = Mesh->GetBodyInstance(Hands[Side]);
				const FBodyInstance* Foot = Mesh->GetBodyInstance(Feet[Side]);
				if (Hand && Hand->IsValidBodyInstance())
				{
					const double Mps = Hand->GetUnrealWorldVelocity().Size() * 0.01;
					if (Mps > Start.HandMps)
					{
						Start.HandMps = Mps;
						Start.Hand = Hands[Side];
					}
					if (bInStart)
					{
						Start.HandTravelCm = FMath::Max(Start.HandTravelCm, FVector::Dist(Hand->GetCOMPosition(), Start.HandFromCm[Side]));
					}
				}
				if (Foot && Foot->IsValidBodyInstance())
				{
					const double Mps = Foot->GetUnrealWorldVelocity().Size() * 0.01;
					if (Mps > Start.FootMps)
					{
						Start.FootMps = Mps;
						Start.Foot = Feet[Side];
					}
				}
			}

		}
	}
}

void FGetUpStartTracker::Write(FJsonObject& GetUpJson, double FixedDt) const
{
	TArray<TSharedPtr<FJsonValue>> StartsJson;
	for (const FGetUpStart& Start : GetUpStarts)
	{
		const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetNumberField(TEXT("t"), Start.TimeS);
		Entry->SetNumberField(TEXT("hand_mps"), Start.HandMps);
		Entry->SetStringField(TEXT("hand"), Start.Hand.ToString());
		Entry->SetNumberField(TEXT("hand_travel_03_cm"), Start.HandTravelCm);
		Entry->SetNumberField(TEXT("hand_mps_06"), Start.HandMps06);
		Entry->SetNumberField(TEXT("foot_mps_06"), Start.FootMps06);
		Entry->SetNumberField(TEXT("hand_accel_06_mps2"), Start.HandAccelMps2);
		Entry->SetNumberField(TEXT("hand_accel_06_at_s"), Start.HandAccelAtS);
		Entry->SetStringField(TEXT("hand_accel_06_hand"), Start.HandAccelHand.ToString());
		Entry->SetNumberField(TEXT("hand_accel_06_height_cm"), Start.HandAccelHeightCm);
		Entry->SetNumberField(TEXT("foot_accel_06_mps2"), Start.FootAccelMps2);
		Entry->SetNumberField(TEXT("hand_mps_12"), Start.HandMps12);
		Entry->SetNumberField(TEXT("foot_mps_12"), Start.FootMps12);
		Entry->SetNumberField(TEXT("hand_accel_12_mps2"), Start.HandAccel12Mps2);
		Entry->SetNumberField(TEXT("foot_accel_12_mps2"), Start.FootAccel12Mps2);
		Entry->SetNumberField(TEXT("lasted_12_s"), Start.Frames12 * FixedDt);
		Entry->SetNumberField(TEXT("hand_mps_30"), Start.HandMps30);
		Entry->SetNumberField(TEXT("hand_mps_30_at_s"), Start.HandMps30AtS);
		Entry->SetStringField(TEXT("hand_30"), Start.HandMps30Hand.ToString());
		Entry->SetBoolField(TEXT("after_roll"), Start.bAfterRoll);
		Entry->SetNumberField(TEXT("foot_mps_30"), Start.FootMps30);
		Entry->SetNumberField(TEXT("lasted_s"), Start.Frames * FixedDt);
		Entry->SetNumberField(TEXT("foot_mps"), Start.FootMps);
		Entry->SetStringField(TEXT("foot"), Start.Foot.ToString());
		StartsJson.Add(MakeShared<FJsonValueObject>(Entry));
	}
	// ("starts" is the matcher's list of where each attempt began, below.)
	GetUpJson.SetArrayField(TEXT("first_seconds"), StartsJson);
}

void FBlowTracker::Begin(double TimeS, FName Body, double ImpulseNs, int32 FrameIndex, const FVector& FromCm, const USandboxBodyController* Controller)
{
	FBlowTrack& Blow = Blows.AddDefaulted_GetRef();
	Blow.TimeS = TimeS;
	Blow.Body = Body;
	Blow.ImpulseNs = ImpulseNs;
	Blow.Frame = FrameIndex;
	Blow.FromCm = FromCm;
	Blow.State = Controller ? FSandboxBodyTuning::StateName(Controller->GetState()) : FString();
}

void FBlowTracker::OnFrame(const FScenarioFrame& Frame)
{
	for (FBlowTrack& Blow : Blows)
	{
		if (Blow.TravelCm < 0.0 && Frame.FrameIndex - Blow.Frame >= FMath::RoundToInt32(0.2 / Frame.FixedDt))
		{
			const FBodyInstance* Struck = Frame.Mesh->GetBodyInstance(Blow.Body);
			Blow.TravelCm = Struck && Struck->IsValidBodyInstance() ? FVector::Dist(Struck->GetCOMPosition(), Blow.FromCm) : 0.0;
		}
	}
}

void FBlowTracker::Write(FJsonObject& ControlJson) const
{
	TArray<TSharedPtr<FJsonValue>> BlowsJson;
	for (const FBlowTrack& Blow : Blows)
	{
		const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetNumberField(TEXT("t"), Blow.TimeS);
		Entry->SetStringField(TEXT("body"), Blow.Body.ToString());
		Entry->SetNumberField(TEXT("impulse_ns"), Blow.ImpulseNs);
		Entry->SetStringField(TEXT("state"), Blow.State);
		Entry->SetField(TEXT("travel_cm"), Blow.TravelCm >= 0.0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(Blow.TravelCm)) : TSharedPtr<FJsonValue>(MakeShared<FJsonValueNull>()));
		BlowsJson.Add(MakeShared<FJsonValueObject>(Entry));
	}
	ControlJson.SetArrayField(TEXT("blows"), BlowsJson);
}
