#pragma once

#include "CoreMinimal.h"

class UWorld;

/** R10, step 8: what a session or a run may ask of the body (FR-51, FR-52). The M4b actions (jump, sit) are not built. */
enum class ESandboxCommand : uint8
{
	GetUp,
	Stop,
	/** Step 8's rest (behaviour.give_hand): the lying body offers a hand to the player's open hand, and gets up on it once it is taken. */
	GiveHand
};

namespace SandboxCommand
{
	/** The name as the body, a recording and the console know it: "get_up", "stop", "give_hand". */
	SANDBOXCORE_API const TCHAR* GetName(ESandboxCommand Command);
	/** The command a name gives, whatever case it was typed in; false for a name that is none. */
	SANDBOXCORE_API bool Parse(const FString& Text, ESandboxCommand& OutCommand);
}

/**
 * The command bus (AQ-15): one way to tell the bodies of a world a command, for the player's pawn, the console's
 * `Sandbox.Command` (a thin wrapper of Send) and a scenario's console event alike. The core knows neither the body nor the
 * session: the body's module sets the teller, which tells every body of the world and gives the first one's answer, and a session
 * listens to what was told (to keep it in a recording and tell the player the answer).
 */
class SANDBOXCORE_API FSandboxCommandBus
{
public:
	/** Tells the world's bodies the command and returns how many heard it; OutAnswer: the first body's answer, given in the call. */
	DECLARE_DELEGATE_RetVal_ThreeParams(int32, FTeller, UWorld& /*World*/, ESandboxCommand /*Command*/, FString& /*OutAnswer*/);
	/** After the bodies were told: the world, the command, the first body's answer (empty if none heard it). */
	DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnTold, UWorld& /*World*/, ESandboxCommand /*Command*/, const FString& /*Answer*/);

	/** Tells the bodies, then those who listen; returns how many bodies heard it. */
	static int32 Send(UWorld& World, ESandboxCommand Command);

	static void SetTeller(FTeller InTeller);
	static FOnTold& OnTold();
};
