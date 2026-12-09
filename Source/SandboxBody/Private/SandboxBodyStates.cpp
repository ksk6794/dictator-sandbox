#include "SandboxBodyStates.h"

bool FSandboxBodyStateMachine::IsAllowed(ESandboxBodyState From, ESandboxBodyState To)
{
	using S = ESandboxBodyState;
	switch (From)
	{
	case S::Standing:
		return To == S::Standing || To == S::Flinch || To == S::Stagger || To == S::Falling;
	case S::Flinch:
		return To == S::Standing || To == S::Stagger || To == S::Falling;
	case S::Stagger:
		return To == S::Standing || To == S::Falling;
	case S::Falling:
		return To == S::Lying;
	case S::Lying:
		return To == S::GetUp;
	case S::GetUp:
		return To == S::Standing || To == S::Lying || To == S::Falling;
	default:
		return false;
	}
}

void FSandboxBodyStateMachine::Start(double TimeS)
{
	Now = ESandboxBodyState::Standing;
	EnteredS = TimeS;
	Log.Reset();
	Log.Add(FSandboxStateChange{ TimeS, Now, TEXT("started") });
}

FSandboxStateTransition FSandboxBodyStateMachine::Enter(ESandboxBodyState To, double TimeS, const FString& Reason, int32 LogLimit)
{
	FSandboxStateTransition Transition;
	Transition.From = Now;
	Transition.To = To;
	Transition.TimeS = TimeS;
	Transition.bAllowed = IsAllowed(Now, To);
	Now = To;
	EnteredS = TimeS;
	if (LogLimit > 0 && Log.Num() >= 2 * LogLimit)
	{
		Log.RemoveAt(0, Log.Num() - LogLimit, EAllowShrinking::No);
	}
	Log.Add(FSandboxStateChange{ TimeS, To, Reason });
	return Transition;
}

bool FSandboxBodyStateMachine::FlinchRecovered(double NowS, double InEnteredS, double FlinchStartedS, double RecoveryS)
{
	return NowS - FMath::Max(InEnteredS, FlinchStartedS) >= RecoveryS;
}

bool FSandboxBodyStateMachine::StaggerRecoveredNow(const FStaggerRecovery& In)
{
	const bool bFeetDown = In.FootForceN[0] > 0.0 && In.FootForceN[1] > 0.0;
	const bool bSlow = In.SpeedCmS <= In.RecoverSpeedCmS;
	return In.bBalanceValid && In.bSupported && In.CenterOfMassMarginCm > 0.0 && In.DecisionMarginCm >= -In.RecoverableCm && !In.bStepNeeded &&
		!In.bStepUnderWay && bFeetDown && bSlow && !In.bFollowDue && !In.bChosenStepPending;
}

FSandboxBodyStateMachine::EPosture FSandboxBodyStateMachine::JudgePosture(double DropCm, double MaxDropCm, double TiltDeg, double AllowedTiltDeg)
{
	if (DropCm > MaxDropCm)
	{
		return EPosture::Sinks;
	}
	if (TiltDeg > AllowedTiltDeg)
	{
		return EPosture::Tilts;
	}
	return EPosture::Holds;
}

FSandboxBodyStateMachine::ECapture FSandboxBodyStateMachine::JudgeCapture(bool bLost, bool bCanStep, bool bStepNeeded, bool bStaggering, bool bInMechanics)
{
	if (bLost && !bCanStep)
	{
		return ECapture::Falls;
	}
	if (bStepNeeded && !bStaggering && bCanStep && !bInMechanics)
	{
		return ECapture::Staggers;
	}
	return ECapture::Stands;
}

FSandboxBodyStateMachine::ELies FSandboxBodyStateMachine::JudgeLying(bool bAtRest, double RestS, double RestTimeS, bool bLetGo, bool bDragged)
{
	if (bAtRest && RestS >= RestTimeS)
	{
		return ELies::AtRest;
	}
	if (bLetGo)
	{
		return ELies::LetGo;
	}
	if (bDragged)
	{
		return ELies::Dragged;
	}
	return ELies::NotYet;
}
