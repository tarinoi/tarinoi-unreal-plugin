// Copyright (c) 2026 Tarinoi Works Oy. MIT licensed; see LICENSE.md.

#pragma once

#include "Bindings/TarinoiBindings.h"
#include "CoreMinimal.h"
#include "TarinoiRuntime.h"

#include "TarinoiExpressionTestBindings.generated.h"

/** Functions for the evaluation tests: pure ones a line may call, and one mutation it must not. */
UCLASS(NotBlueprintable)
class UTarinoiExprTestFunctions : public UTarinoiFunctionCollection
{
	GENERATED_BODY()

public:
	TArray<FString> Calls;

	UFUNCTION() bool Check() { Calls.Add(TEXT("Check")); return true; }
	UFUNCTION() double Half(const FTarinoiValue& N) { return N.ToNumber() / 2.0; }
	UFUNCTION() FString Greeting() { return TEXT("Well met"); }
	UFUNCTION() FString Shout(const FTarinoiValue& S) { return S.ToString() + TEXT("!"); }
	UFUNCTION() double Bump() { Calls.Add(TEXT("Bump")); return 1.0; }
	UFUNCTION() FTarinoiValue Echo(const FTarinoiValue& V) { return V; }
};

/** Functions that read and write game state, and see the context card, for the runtime tests. */
UCLASS(NotBlueprintable)
class UTarinoiStateTestFunctions : public UTarinoiFunctionCollection
{
	GENERATED_BODY()

public:
	TArray<FString> Calls;

	UPROPERTY()
	TObjectPtr<UTarinoiRuntime> Runtime;

	UFUNCTION() void AddGold(const FTarinoiValue& Reference)
	{
		Calls.Add(TEXT("AddGold"));
		Reference.Write(FTarinoiValue::MakeNumber(Reference.ToNumber() + 10.0));
	}

	UFUNCTION() double Effect() { Calls.Add(TEXT("Effect")); return 1.0; }
	UFUNCTION() FString Shout(const FTarinoiValue& S) { return S.ToString().ToUpper(); }
	UFUNCTION() bool IsContext(const FTarinoiValue& CardId) { return Runtime && Runtime->GetContextCardId() == CardId.ToString(); }
};
