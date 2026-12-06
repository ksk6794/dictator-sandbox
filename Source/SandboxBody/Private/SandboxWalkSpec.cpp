#include "SandboxWalkSpec.h"

#include "Misc/FileHelper.h"
#include "SandboxJson.h"

namespace
{
	/** Every field of an object is one of the names given (a misspelt field is an error, not a default). */
	bool WalkSpecKnownFields(const TSharedPtr<FJsonObject>& Object, std::initializer_list<const TCHAR*> Names, const FString& Where, FString& OutError)
	{
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Field : Object->Values)
		{
			bool bKnown = false;
			for (const TCHAR* Name : Names)
			{
				bKnown = bKnown || Field.Key == Name;
			}
			if (!bKnown)
			{
				OutError = FString::Printf(TEXT("%s has an unknown field '%s'"), *Where, *Field.Key);
				return false;
			}
		}
		return true;
	}
}

bool FSandboxWalkSpec::Parse(const FString& Text, FSandboxWalkSpec& Out, FString& OutError)
{
	Out = FSandboxWalkSpec();
	OutError.Reset();
	TSharedPtr<FJsonObject> Root;
	if (!SandboxJson::ParseObject(Text, Root, OutError))
	{
		return false;
	}
	const TArray<TSharedPtr<FJsonValue>>* Ways = nullptr;
	if (!WalkSpecKnownFields(Root, { TEXT("comment"), TEXT("folder"), TEXT("ways") }, TEXT("the list"), OutError))
	{
		return false;
	}
	if (!Root->TryGetStringField(TEXT("folder"), Out.Folder) || Out.Folder.IsEmpty() || !Root->TryGetArrayField(TEXT("ways"), Ways) || Ways->Num() == 0)
	{
		OutError = TEXT("the list needs \"folder\" and a non-empty \"ways\"");
		return false;
	}
	for (int32 Index = 0; Index < Ways->Num(); ++Index)
	{
		const TSharedPtr<FJsonObject>* Entry = nullptr;
		const FString Where = FString::Printf(TEXT("ways[%d]"), Index);
		if (!(*Ways)[Index]->TryGetObject(Entry))
		{
			OutError = FString::Printf(TEXT("%s is not an object"), *Where);
			return false;
		}
		if (!WalkSpecKnownFields(*Entry, { TEXT("name"), TEXT("angle_deg"), TEXT("start"), TEXT("speed_mps"), TEXT("joins"), TEXT("turn") }, Where, OutError))
		{
			return false;
		}
		FSandboxWalkWay Way;
		const TArray<TSharedPtr<FJsonValue>>* Joins = nullptr;
		if (!(*Entry)->TryGetStringField(TEXT("name"), Way.Name) || Way.Name.IsEmpty() || !(*Entry)->TryGetNumberField(TEXT("angle_deg"), Way.AngleDeg) ||
			!(*Entry)->TryGetStringField(TEXT("start"), Way.Start) || Way.Start.IsEmpty() || !(*Entry)->TryGetNumberField(TEXT("speed_mps"), Way.SpeedMps) ||
			!(*Entry)->TryGetArrayField(TEXT("joins"), Joins) || Joins->Num() == 0)
		{
			OutError = FString::Printf(TEXT("%s needs \"name\", \"angle_deg\", \"start\", \"speed_mps\" and a non-empty \"joins\""), *Where);
			return false;
		}
		// (Of the kind boolean itself: the reader would take a number for true.)
		const TSharedPtr<FJsonValue> Turn = (*Entry)->TryGetField(TEXT("turn"));
		if (Turn.IsValid() && (Turn->Type != EJson::Boolean || !Turn->TryGetBool(Way.bTurn)))
		{
			OutError = FString::Printf(TEXT("%s: \"turn\" is true or false"), *Where);
			return false;
		}
		if (Way.AngleDeg < -180.0 || Way.AngleDeg > 180.0 || Way.SpeedMps <= 0.0 || Way.SpeedMps > 10.0)
		{
			OutError = FString::Printf(TEXT("%s: angle_deg is within -180..180 and speed_mps within 0..10"), *Where);
			return false;
		}
		for (int32 Each = 0; Each < Joins->Num(); ++Each)
		{
			const TSharedPtr<FJsonObject>* JoinEntry = nullptr;
			const FString JoinWhere = FString::Printf(TEXT("%s.joins[%d]"), *Where, Each);
			FSandboxWalkJoin Join;
			if (!(*Joins)[Each]->TryGetObject(JoinEntry) || !WalkSpecKnownFields(*JoinEntry, { TEXT("leave_s"), TEXT("stop"), TEXT("from_s"), TEXT("stands_s") }, JoinWhere, OutError))
			{
				OutError = OutError.IsEmpty() ? FString::Printf(TEXT("%s is not an object"), *JoinWhere) : OutError;
				return false;
			}
			if (!(*JoinEntry)->TryGetNumberField(TEXT("leave_s"), Join.LeaveS) || !(*JoinEntry)->TryGetStringField(TEXT("stop"), Join.Stop) || Join.Stop.IsEmpty() ||
				!(*JoinEntry)->TryGetNumberField(TEXT("from_s"), Join.FromS) || !(*JoinEntry)->TryGetNumberField(TEXT("stands_s"), Join.StandsS) ||
				Join.LeaveS < 0.0 || Join.FromS < 0.0 || Join.StandsS < Join.FromS)
			{
				OutError = FString::Printf(TEXT("%s needs \"leave_s\", \"stop\", \"from_s\" and \"stands_s\", the times not below 0 and stands_s not before from_s"), *JoinWhere);
				return false;
			}
			if (Way.Joins.Num() > 0 && Join.LeaveS <= Way.Joins.Last().LeaveS)
			{
				OutError = FString::Printf(TEXT("%s: the joins are in the order of their leave_s"), *JoinWhere);
				return false;
			}
			Way.Joins.Add(MoveTemp(Join));
		}
		Out.Ways.Add(MoveTemp(Way));
	}
	return true;
}

bool FSandboxWalkSpec::Read(const FString& File, FSandboxWalkSpec& Out, FString& OutError)
{
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *File))
	{
		OutError = FString::Printf(TEXT("the walks' list '%s' cannot be read"), *File);
		return false;
	}
	if (!Parse(Text, Out, OutError))
	{
		OutError = FString::Printf(TEXT("%s: %s"), *File, *OutError);
		return false;
	}
	return true;
}

FString FSandboxWalkSpec::ClipPath(const FString& Name) const
{
	return Folder / Name;
}

int32 FSandboxWalkSpec::NearestWay(double AngleDeg, double& OutOffDeg) const
{
	int32 Best = INDEX_NONE;
	OutOffDeg = 0.0;
	for (int32 Index = 0; Index < Ways.Num(); ++Index)
	{
		const double Off = FMath::UnwindDegrees(AngleDeg - Ways[Index].AngleDeg);
		if (!Ways[Index].bTurn && (Best == INDEX_NONE || FMath::Abs(Off) < FMath::Abs(OutOffDeg)))
		{
			Best = Index;
			OutOffDeg = Off;
		}
	}
	return Best;
}

int32 FSandboxWalkSpec::NextJoin(const FSandboxWalkWay& Way, double TimeS)
{
	for (int32 Index = 0; Index < Way.Joins.Num(); ++Index)
	{
		if (Way.Joins[Index].LeaveS >= TimeS)
		{
			return Index;
		}
	}
	return Way.Joins.Num() - 1;
}

int32 FSandboxWalkSpec::TurnedWay(int32 WayIndex) const
{
	if (!Ways.IsValidIndex(WayIndex) || Ways[WayIndex].bTurn)
	{
		return INDEX_NONE;
	}
	// (A degree: the list writes its angles whole, a fixed tolerance.)
	constexpr double SameDeg = 1.0;
	for (int32 Index = 0; Index < Ways.Num(); ++Index)
	{
		if (Ways[Index].bTurn && FMath::Abs(FMath::UnwindDegrees(Ways[Index].AngleDeg - Ways[WayIndex].AngleDeg)) <= SameDeg)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}
