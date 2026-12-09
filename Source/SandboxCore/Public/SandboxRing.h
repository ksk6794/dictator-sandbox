#pragma once

#include "CoreMinimal.h"

/**
 * The last Capacity items of a series, oldest first (AQ-7): a window that rolls without moving what it holds. Once full, each
 * Add takes the oldest slot over, as it is (an array in it keeps its allocation; the caller sets what the slot holds). Read in
 * the order the items came, so a sum over it adds in the same order as over an array that drops its first item.
 */
template <typename T>
class TSandboxRing
{
public:
	/** The window's length; a new length starts it empty. At least 1. */
	void SetCapacity(int32 InCapacity)
	{
		InCapacity = FMath::Max(InCapacity, 1);
		if (InCapacity != Capacity)
		{
			Capacity = InCapacity;
			Items.Reset(Capacity);
			Start = 0;
		}
	}

	/** The slot of a new item, the newest: a new one while there is room, else the oldest, which is no longer in the window. */
	T& Add()
	{
		check(Capacity > 0);
		if (Items.Num() < Capacity)
		{
			return Items.AddDefaulted_GetRef();
		}
		T& Slot = Items[Start];
		Start = (Start + 1) % Capacity;
		return Slot;
	}

	void Add(const T& Item)
	{
		Add() = Item;
	}

	int32 Num() const
	{
		return Items.Num();
	}

	bool IsFull() const
	{
		return Capacity > 0 && Items.Num() == Capacity;
	}

	/** The Index-th item from the oldest. */
	const T& operator[](int32 Index) const
	{
		check(Index >= 0 && Index < Items.Num());
		return Items[(Start + Index) % Items.Num()];
	}

	void Reset()
	{
		Items.Reset();
		Start = 0;
	}

private:
	TArray<T> Items;
	int32 Start = 0;
	int32 Capacity = 0;
};
