#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"
#include "SandboxCarry.h"

/**
 * The authority's carry aimed (R2, decisions 14, 17, 20 and 22; getup.carry_*): while the body gets up led, or a lead walks it, the
 * carry (FSandboxCarry, which stays the controller's) is aimed at the clip and its share stepped: what a press or a hold from outside
 * leaves of it (each body's own by decision 14), what the hits took (decision 20, by the struck part with getup.hit_frees_part) and
 * what is left while it holds the whole body in the air (getup.lift_cap_share). The get-up, the table's palms and the cover ask it to
 * take the carry by a hit, for its settings and to count a led attempt. Made always.
 */
class FSandboxCarryAim final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("getup.carry"); }
	virtual bool IsActive() const override { return bCarryAimed; }
	virtual void Tick(double DeltaTime) override {}

	/** Decision 20's arithmetic: a hit of ImpulseNs takes ImpulseNs / carry_yield_ns of the share (HitFree), owed beyond it (decision 34). */
	void TakeByHit(double ImpulseNs, const TCHAR* When, FName StruckBone = NAME_None);

	/** AQ-14, decisions 20 and 34: the world's pull left after a hit, all of it taken at getup.carry_yield_ns and the rest owed, at most ten shares. */
	static double HitFreeAfter(double HitFree, double ImpulseNs, double YieldNs)
	{
		constexpr double MostOwed = -10.0;
		return FMath::Max(HitFree - ImpulseNs / YieldNs, MostOwed);
	}
	/** L4 (getup.hit_frees_part): the pull kept on the struck part, none from getup.hit_frees_full_ns, in proportion below it (0: none kept). */
	static double KeptOfStruck(double ImpulseNs, double FullNs) { return FullNs > 0.0 ? 1.0 - FMath::Clamp(ImpulseNs / FullNs, 0.0, 1.0) : 0.0; }
	/** The struck body and Links steps of the carry's tree from it (parents and children, theirs, ...), of Num bodies. */
	static void SpreadFreed(const TArray<int32>& Parents, int32 Num, int32 Struck, int32 Links, TArray<bool, TInlineAllocator<32>>& OutFreed);
	FSandboxCarrySettings Settings() const;
	/** Decision 17: counts the attempt now going as led or not, once, if it asked for the led get-up. Read only. */
	void CountLed(bool bLed);
	/** The force of the press and the holds together, added as vectors, that slows the clip, N. */
	double HoldPaceForceN() const;
	/** The carry's share now, 0 to 1. */
	double Share() const { return CarryShare; }

private:
	/** Aims the carry at the clip (while getting up, led) and steps its share. After the get-up's tick, before the controls are updated. */
	void Update(double DeltaTime);

	/** The carry's share now, 0 to 1. */
	double CarryShare = 0.0;
	/** How much of the carry a press or a hold from outside leaves, 0 to 1: down at once, back by the release's clock. */
	double CarryFree = 1.0;
	/** Decision 14: what the holds leave of each body's springs, 0 to 1, by the carry's body index; down at once, back by carry_release_s. */
	TArray<double> CarryBodyFree;
	/** L4 (getup.hit_frees_part): what a hit left of each carried body's pull, coming back over getup.hit_back_s; 1 untouched. */
	TArray<double> CarryHitFree;
	/** R7's question (getup.lift_cap_share): what is left of the carry while it holds the whole body in the air. */
	double LiftFree = 1.0;
	/** Whether the last tick aimed the carry at a clip: a get-up that begins makes no velocity from the targets of the one before. */
	bool bCarryAimed = false;
};
