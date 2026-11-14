// Tarinoi core functions 0.2.0: reference implementation.
// Scaffolded by Tarinoi from the synced content of project 'fixture'.
//
// This file is yours: edit it freely, regenerating never overwrites it. Delete it (and
// its header or source) to get a fresh copy the next time you regenerate bindings.
//
// These are the Fn.tarinoi.* functions in-app playback evaluates for real. Keep the same
// semantics, in particular the defaults for unset variables, so what an author verified
// in playback holds in the game.

#pragma once

#include "CoreMinimal.h"
#include "TarinoiFixtureGeneratedFunctions.h"

#include "TarinoiFixtureCoreFunctions.generated.h"

class UTarinoiRuntime;

/**
 * Tarinoi's core functions, callable as Fn.tarinoi.*
 *
 * Bind an instance under "tarinoi". The quickstart binds this class on its own.
 */
UCLASS(Blueprintable, meta = (TarinoiCoreFunctionsVersion = "0.2.0"))
class TARINOITESTS_API UTarinoiFixtureCoreFunctions : public UTarinoiFixtureTarinoiFunctions
{
	GENERATED_BODY()

public:
	/** Set a flag. */
	virtual void SetFlag_Implementation(const FTarinoiValue& FlagRef) override;

	/** Clear a flag. */
	virtual void ClearFlag_Implementation(const FTarinoiValue& FlagRef) override;

	/** Toggle a flag: clear if set, set if unset. */
	virtual void ToggleFlag_Implementation(const FTarinoiValue& FlagRef) override;

	/** Set a flag to a value, which must be true or false. */
	virtual void SetFlagTo_Implementation(const FTarinoiValue& FlagRef, const FTarinoiValue& Value) override;

	/** Set a counter to a value, which must be a number. */
	virtual void SetCounter_Implementation(const FTarinoiValue& CounterRef, const FTarinoiValue& Value) override;

	/** Increment a counter by delta, which must be a number. Use negative numbers to decrement. An unset counter is treated as a 0. */
	virtual void IncrementCounter_Implementation(const FTarinoiValue& CounterRef, const FTarinoiValue& Delta) override;

	/** Set a text variable to a value, which must be a string. */
	virtual void SetText_Implementation(const FTarinoiValue& TextRef, const FTarinoiValue& Value) override;

	/** Returns true if the flag is set. An unset flag is treated as clear. Use the NOT operator in conditions to negate. */
	virtual bool FlagIsSet_Implementation(const FTarinoiValue& FlagRef) override;

	/** Returns true if a and b equal each other. Both must be numbers. An unset counter is treated as a 0. Use the NOT operator in conditions to negate. */
	virtual bool NumberEquals_Implementation(const FTarinoiValue& A, const FTarinoiValue& B) override;

	/** Returns true if a >= b. Both must be numbers. An unset counter is treated as a 0. */
	virtual bool NumberAtLeast_Implementation(const FTarinoiValue& A, const FTarinoiValue& B) override;

	/** Returns true if a > b. Both must be numbers. An unset counter is treated as a 0. */
	virtual bool NumberGreaterThan_Implementation(const FTarinoiValue& A, const FTarinoiValue& B) override;

	/** Returns true if a <= b. Both must be numbers. An unset counter is treated as a 0. */
	virtual bool NumberAtMost_Implementation(const FTarinoiValue& A, const FTarinoiValue& B) override;

	/** Returns true if a < b. Both must be numbers. An unset counter is treated as a 0. */
	virtual bool NumberLessThan_Implementation(const FTarinoiValue& A, const FTarinoiValue& B) override;

	/** Returns true if a and b equal each other. Both must be strings. An unset text variable is treated as empty. Use the NOT operator in conditions to negate. */
	virtual bool StringEquals_Implementation(const FTarinoiValue& A, const FTarinoiValue& B) override;

	/** Returns the smaller of a and b. */
	virtual double Min_Implementation(const FTarinoiValue& A, const FTarinoiValue& B) override;

	/** Returns the larger of a and b. */
	virtual double Max_Implementation(const FTarinoiValue& A, const FTarinoiValue& B) override;

	/** Returns n, raised to min if it is below it and lowered to max if it is above it. */
	virtual double Clamp_Implementation(const FTarinoiValue& N, const FTarinoiValue& Low, const FTarinoiValue& High) override;

	/** Returns n without its sign: 3 for both 3 and -3. */
	virtual double Abs_Implementation(const FTarinoiValue& N) override;

	/** Returns n rounded to the nearest whole number. Halves round away from zero: 2.5 becomes 3, -2.5 becomes -3. */
	virtual double Round_Implementation(const FTarinoiValue& N) override;

	/** Returns n rounded to the given number of decimal places, halves away from zero: RoundToPlaces(2.345, 2) is 2.35. */
	virtual double RoundToPlaces_Implementation(const FTarinoiValue& N, const FTarinoiValue& Places) override;

	/** Returns n rounded down: 2.7 becomes 2, -2.3 becomes -3. */
	virtual double Floor_Implementation(const FTarinoiValue& N) override;

	/** Returns n rounded up: 2.3 becomes 3, -2.7 becomes -2. */
	virtual double Ceiling_Implementation(const FTarinoiValue& N) override;

	/** Returns the whole-number part of n, dropping the fraction: 2.7 becomes 2, -2.7 becomes -2. */
	virtual double Truncate_Implementation(const FTarinoiValue& N) override;

	/** Returns a random number from 0 up to, but not including, 1. */
	virtual double Random_Implementation() override;

	/** Returns a random whole number from min to max, both included: RandomInteger(1, 6) rolls a die. */
	virtual double RandomInteger_Implementation(const FTarinoiValue& Low, const FTarinoiValue& High) override;

	/** Returns true with the given probability, from 0 (never) to 1 (always): Chance(0.3) is true 30% of the time. */
	virtual bool Chance_Implementation(const FTarinoiValue& Probability) override;

	/** Returns n as text, written the same way in every language: 4.5, never 4,5. Whole numbers have no decimals. */
	virtual FString NumberToString_Implementation(const FTarinoiValue& N) override;

	/** Returns the number written in s, with a point for decimals: "4.5" gives 4.5. Text that is not a number is an error. */
	virtual double StringToNumber_Implementation(const FTarinoiValue& S) override;

	/** Returns true if the flow has passed through the card before, in this playthrough. The current visit counts only once the flow leaves the card. */
	virtual bool CardVisited_Implementation(const FTarinoiValue& Card) override;

	/** Returns how many times the flow has passed through the card, in this playthrough. The current visit counts only once the flow leaves the card. */
	virtual double CardVisitCount_Implementation(const FTarinoiValue& Card) override;

	/** Where CardVisited and CardVisitCount read visit counts: the runtime this collection is bound in when null. */
	UPROPERTY(BlueprintReadWrite, Category = "Tarinoi")
	TObjectPtr<UTarinoiRuntime> Visits;

protected:
	// The dispatcher passes a Var.* argument as a variable reference, so the function can
	// write through it, and anything else as a plain value. Unset variables read as false,
	// 0 and "", as in-app playback has them. A value of the wrong type is an authoring
	// error: it is logged, and the default is used instead.

	/** Writes through a Var.* reference. */
	static void Write(const FTarinoiValue& Reference, const FTarinoiValue& Value);

	/** Reads a boolean: a flag, or a literal. */
	static bool Flag(const FTarinoiValue& Value);

	/** Reads a number: a counter, a list item, or a literal. */
	static double Number(const FTarinoiValue& Value);

	/** Reads a string: a text variable, a list item, or a literal. */
	static FString Text(const FTarinoiValue& Value);

	/** Rounds half away from zero to Places decimals, after cutting the scaled value to 15 significant digits. */
	static double RoundHalfAwayFromZero(double N, int32 Places);

	/** RoundToPlaces: Places must be a whole number, 0 or more. */
	static double RoundTo(double N, const FTarinoiValue& Places);

	static double NoNegativeZero(double X) { return X == 0.0 ? 0.0 : X; }

	/** The random numbers behind Random, RandomInteger and Chance. Reseed it to repeat the rolls. */
	static FRandomStream& Rng();

	/** A whole number from Low to High, both included, whichever order they come in. */
	static double RollInteger(double Low, double High);

	/** StringToNumber: an optional sign, digits with a point for decimals, an optional exponent. */
	static double ParseNumber(const FString& Text);

	/** The visit count of a card argument: Card.<document id> arrives as the id, Card.CurrentContextCard as the card. */
	int32 VisitCount(const FTarinoiValue& Card) const;
};
