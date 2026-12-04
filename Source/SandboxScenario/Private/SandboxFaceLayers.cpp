#include "SandboxFaceLayers.h"

void FSandboxFaceLayers::Reset(const TArray<FString>& InLayers, int32 InNumControls)
{
	Layers.Reset();
	Expressions.Reset();
	NumControls = InNumControls;
	for (const FString& Name : InLayers)
	{
		Layers.AddDefaulted_GetRef().Name = Name.ToLower();
	}
}

bool FSandboxFaceLayers::Add(const FString& Name, const FString& Layer, const TArray<float>& Values, FString& OutError)
{
	const FString Key = Name.ToLower();
	const int32 LayerIndex = Layers.IndexOfByPredicate([&Layer](const FLayer& Each) { return Each.Name == Layer.ToLower(); });
	if (LayerIndex == INDEX_NONE)
	{
		OutError = FString::Printf(TEXT("expression '%s': '%s' is not a layer of the face"), *Name, *Layer);
		return false;
	}
	if (Key.IsEmpty() || Key == TEXT("none") || Expressions.Contains(Key) ||
		Layers.ContainsByPredicate([&Key](const FLayer& Each) { return Each.Name == Key; }))
	{
		OutError = FString::Printf(TEXT("expression '%s': the name is empty, taken, a layer's or the word 'none'"), *Name);
		return false;
	}
	if (Values.Num() != NumControls)
	{
		OutError = FString::Printf(TEXT("expression '%s': %d values for %d controls"), *Name, Values.Num(), NumControls);
		return false;
	}
	FExpression& Expression = Expressions.Add(Key);
	Expression.Layer = LayerIndex;
	Expression.Values = Values;
	return true;
}

void FSandboxFaceLayers::Show(const FLayer& Layer, double TimeS, TArray<float>& OutValues) const
{
	OutValues.Reset();
	if (Layer.From.IsEmpty() && Layer.To.IsEmpty())
	{
		return;
	}
	// Slow, fast, slow: the share of the way gone at this time.
	const double Linear = Layer.BlendS > 0.0 ? FMath::Clamp((TimeS - Layer.StartS) / Layer.BlendS, 0.0, 1.0) : 1.0;
	const float Gone = static_cast<float>(Linear * Linear * (3.0 - 2.0 * Linear));
	OutValues.SetNumZeroed(NumControls);
	for (int32 Index = 0; Index < NumControls; ++Index)
	{
		const float From = Layer.From.IsEmpty() ? 0.0f : Layer.From[Index];
		const float To = Layer.To.IsEmpty() ? 0.0f : Layer.To[Index];
		OutValues[Index] = From + (To - From) * Gone;
	}
}

void FSandboxFaceLayers::Turn(FLayer& Layer, const FString& Asked, const TArray<float>& To, double NowS, double BlendS) const
{
	TArray<float> Shown;
	Show(Layer, NowS, Shown);
	Layer.From = MoveTemp(Shown);
	Layer.To = To;
	Layer.StartS = NowS;
	Layer.BlendS = FMath::Max(BlendS, 0.0);
	Layer.Asked = Asked;
}

bool FSandboxFaceLayers::Ask(const FString& Name, const FString& Layer, double NowS, double BlendS, FString& OutError, double Share)
{
	const FString Key = Name.ToLower();
	const FString LayerKey = Layer.ToLower();
	const int32 LayerIndex = Layers.IndexOfByPredicate([&LayerKey](const FLayer& Each) { return Each.Name == LayerKey; });
	if (!LayerKey.IsEmpty() && LayerIndex == INDEX_NONE)
	{
		OutError = FString::Printf(TEXT("'%s' is not a layer of the face"), *Layer);
		return false;
	}
	if (Key == TEXT("none"))
	{
		for (int32 Index = 0; Index < Layers.Num(); ++Index)
		{
			if (LayerIndex == INDEX_NONE || LayerIndex == Index)
			{
				Turn(Layers[Index], TEXT("none"), TArray<float>(), NowS, BlendS);
			}
		}
		return true;
	}
	const FExpression* Expression = Expressions.Find(Key);
	if (!Expression)
	{
		OutError = FString::Printf(TEXT("'%s' is not an expression of the face (%s)"), *Name, *FString::Join(GetNames(), TEXT(", ")));
		return false;
	}
	if (LayerIndex != INDEX_NONE && LayerIndex != Expression->Layer)
	{
		OutError = FString::Printf(TEXT("'%s' is an expression of the layer '%s', not of '%s'"), *Name, *Layers[Expression->Layer].Name, *Layer);
		return false;
	}
	if (Share >= 1.0)
	{
		Turn(Layers[Expression->Layer], Key, Expression->Values, NowS, BlendS);
		return true;
	}
	TArray<float> Part = Expression->Values;
	for (float& Value : Part)
	{
		Value *= static_cast<float>(FMath::Max(Share, 0.0));
	}
	Turn(Layers[Expression->Layer], Key, Part, NowS, BlendS);
	return true;
}

bool FSandboxFaceLayers::Shows(const FString& Layer) const
{
	const FString Key = Layer.ToLower();
	const FLayer* Found = Layers.FindByPredicate([&Key](const FLayer& Each) { return Each.Name == Key; });
	return Found && Found->Asked != TEXT("none");
}

void FSandboxFaceLayers::AddTo(double TimeS, TArray<float>& InOutValues) const
{
	TArray<float> Shown;
	for (const FLayer& Layer : Layers)
	{
		Show(Layer, TimeS, Shown);
		for (int32 Index = 0; Index < Shown.Num() && Index < InOutValues.Num(); ++Index)
		{
			InOutValues[Index] = FMath::Clamp(InOutValues[Index] + Shown[Index], 0.0f, 1.0f);
		}
	}
}

void FSandboxFaceLayers::GetAsked(TArray<TPair<FString, FString>>& OutAsked) const
{
	OutAsked.Reset();
	for (const FLayer& Layer : Layers)
	{
		OutAsked.Emplace(Layer.Name, Layer.Asked);
	}
}

TArray<FString> FSandboxFaceLayers::GetNames() const
{
	TArray<FString> Names;
	Expressions.GetKeys(Names);
	Names.Sort();
	return Names;
}
