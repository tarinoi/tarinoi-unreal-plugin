// Tarinoi core functions 0.2.0: reference implementation.
// Scaffolded by Tarinoi from the synced content of project 'fixture'.
//
// This file is yours: edit it freely, regenerating never overwrites it. Delete it (and
// its header or source) to get a fresh copy the next time you regenerate bindings.
//
// These are the Fn.tarinoi.* functions in-app playback evaluates for real. Keep the same
// semantics, in particular the defaults for unset variables, so what an author verified
// in playback holds in the game.

#include "TarinoiFixtureCoreFunctions.h"

#include "Bindings/TarinoiDispatcher.h"
#include "Internationalization/Regex.h"
#include "Math/RandomStream.h"
#include "Tarinoi.h"
#include "TarinoiRuntime.h"

#include <cstdio>

void UTarinoiFixtureCoreFunctions::SetFlag_Implementation(const FTarinoiValue& FlagRef)
{
	Write(FlagRef, FTarinoiValue::MakeBool(true));
}

void UTarinoiFixtureCoreFunctions::ClearFlag_Implementation(const FTarinoiValue& FlagRef)
{
	Write(FlagRef, FTarinoiValue::MakeBool(false));
}

void UTarinoiFixtureCoreFunctions::ToggleFlag_Implementation(const FTarinoiValue& FlagRef)
{
	Write(FlagRef, FTarinoiValue::MakeBool(!Flag(FlagRef)));
}

void UTarinoiFixtureCoreFunctions::SetFlagTo_Implementation(const FTarinoiValue& FlagRef, const FTarinoiValue& Value)
{
	Write(FlagRef, FTarinoiValue::MakeBool(Flag(Value)));
}

void UTarinoiFixtureCoreFunctions::SetCounter_Implementation(const FTarinoiValue& CounterRef, const FTarinoiValue& Value)
{
	Write(CounterRef, FTarinoiValue::MakeNumber(Number(Value)));
}

void UTarinoiFixtureCoreFunctions::IncrementCounter_Implementation(const FTarinoiValue& CounterRef, const FTarinoiValue& Delta)
{
	Write(CounterRef, FTarinoiValue::MakeNumber(Number(CounterRef) + Number(Delta)));
}

void UTarinoiFixtureCoreFunctions::SetText_Implementation(const FTarinoiValue& TextRef, const FTarinoiValue& Value)
{
	Write(TextRef, FTarinoiValue::MakeString(Text(Value)));
}

bool UTarinoiFixtureCoreFunctions::FlagIsSet_Implementation(const FTarinoiValue& FlagRef)
{
	return Flag(FlagRef);
}

bool UTarinoiFixtureCoreFunctions::NumberEquals_Implementation(const FTarinoiValue& A, const FTarinoiValue& B)
{
	return Number(A) == Number(B);
}

bool UTarinoiFixtureCoreFunctions::NumberAtLeast_Implementation(const FTarinoiValue& A, const FTarinoiValue& B)
{
	return Number(A) >= Number(B);
}

bool UTarinoiFixtureCoreFunctions::NumberGreaterThan_Implementation(const FTarinoiValue& A, const FTarinoiValue& B)
{
	return Number(A) > Number(B);
}

bool UTarinoiFixtureCoreFunctions::NumberAtMost_Implementation(const FTarinoiValue& A, const FTarinoiValue& B)
{
	return Number(A) <= Number(B);
}

bool UTarinoiFixtureCoreFunctions::NumberLessThan_Implementation(const FTarinoiValue& A, const FTarinoiValue& B)
{
	return Number(A) < Number(B);
}

bool UTarinoiFixtureCoreFunctions::StringEquals_Implementation(const FTarinoiValue& A, const FTarinoiValue& B)
{
	return Text(A).Equals(Text(B), ESearchCase::CaseSensitive);
}

double UTarinoiFixtureCoreFunctions::Min_Implementation(const FTarinoiValue& A, const FTarinoiValue& B)
{
	return FMath::Min(Number(A), Number(B));
}

double UTarinoiFixtureCoreFunctions::Max_Implementation(const FTarinoiValue& A, const FTarinoiValue& B)
{
	return FMath::Max(Number(A), Number(B));
}

double UTarinoiFixtureCoreFunctions::Clamp_Implementation(const FTarinoiValue& N, const FTarinoiValue& Low, const FTarinoiValue& High)
{
	return FMath::Min(FMath::Max(Number(N), Number(Low)), Number(High));
}

double UTarinoiFixtureCoreFunctions::Abs_Implementation(const FTarinoiValue& N)
{
	return FMath::Abs(Number(N));
}

double UTarinoiFixtureCoreFunctions::Round_Implementation(const FTarinoiValue& N)
{
	return RoundHalfAwayFromZero(Number(N), 0);
}

double UTarinoiFixtureCoreFunctions::RoundToPlaces_Implementation(const FTarinoiValue& N, const FTarinoiValue& Places)
{
	return RoundTo(Number(N), Places);
}

double UTarinoiFixtureCoreFunctions::Floor_Implementation(const FTarinoiValue& N)
{
	return FMath::FloorToDouble(Number(N));
}

double UTarinoiFixtureCoreFunctions::Ceiling_Implementation(const FTarinoiValue& N)
{
	return NoNegativeZero(FMath::CeilToDouble(Number(N)));
}

double UTarinoiFixtureCoreFunctions::Truncate_Implementation(const FTarinoiValue& N)
{
	return NoNegativeZero(FMath::TruncToDouble(Number(N)));
}

double UTarinoiFixtureCoreFunctions::Random_Implementation()
{
	return Rng().FRand();
}

double UTarinoiFixtureCoreFunctions::RandomInteger_Implementation(const FTarinoiValue& Low, const FTarinoiValue& High)
{
	return RollInteger(Number(Low), Number(High));
}

bool UTarinoiFixtureCoreFunctions::Chance_Implementation(const FTarinoiValue& Probability)
{
	return Rng().FRand() < Number(Probability);
}

FString UTarinoiFixtureCoreFunctions::NumberToString_Implementation(const FTarinoiValue& N)
{
	return FTarinoiDispatcher::FormatNumber(Number(N));
}

double UTarinoiFixtureCoreFunctions::StringToNumber_Implementation(const FTarinoiValue& S)
{
	return ParseNumber(Text(S));
}

bool UTarinoiFixtureCoreFunctions::CardVisited_Implementation(const FTarinoiValue& Card)
{
	return VisitCount(Card) > 0;
}

double UTarinoiFixtureCoreFunctions::CardVisitCount_Implementation(const FTarinoiValue& Card)
{
	return VisitCount(Card);
}

void UTarinoiFixtureCoreFunctions::Write(const FTarinoiValue& Reference, const FTarinoiValue& Value)
{
	if (!Reference.IsVariable())
	{
		UE_LOG(LogTarinoi, Error, TEXT("Core functions: expected a Var.* reference, got %s."), *Reference.Describe());
		return;
	}
	Reference.Write(Value);
}

bool UTarinoiFixtureCoreFunctions::Flag(const FTarinoiValue& Value)
{
	const FTarinoiValue Resolved = Value.Resolve();
	switch (Resolved.Type)
	{
		case ETarinoiValueType::None: return false;
		case ETarinoiValueType::Bool: return Resolved.BoolValue;
		default: break;
	}
	UE_LOG(LogTarinoi, Error, TEXT("Core functions: expected a boolean, got %s."), *Value.Describe());
	return false;
}

double UTarinoiFixtureCoreFunctions::Number(const FTarinoiValue& Value)
{
	const FTarinoiValue Resolved = Value.Resolve();
	switch (Resolved.Type)
	{
		case ETarinoiValueType::None: return 0.0;
		case ETarinoiValueType::Number: return Resolved.NumberValue;
		default: break;
	}
	UE_LOG(LogTarinoi, Error, TEXT("Core functions: expected a number, got %s."), *Value.Describe());
	return 0.0;
}

FString UTarinoiFixtureCoreFunctions::Text(const FTarinoiValue& Value)
{
	const FTarinoiValue Resolved = Value.Resolve();
	switch (Resolved.Type)
	{
		case ETarinoiValueType::None: return FString();
		case ETarinoiValueType::String: return Resolved.StringValue;
		default: break;
	}
	UE_LOG(LogTarinoi, Error, TEXT("Core functions: expected a string, got %s."), *Value.Describe());
	return FString();
}
double UTarinoiFixtureCoreFunctions::RoundHalfAwayFromZero(double N, int32 Places)
{
	const double Factor = FMath::Pow(10.0, static_cast<double>(Places));
	// 2.345 * 100 is 234.49999999999997: cut to 15 significant digits so the binary form doesn't decide a half.
	ANSICHAR Buffer[64];
	snprintf(Buffer, sizeof(Buffer), "%.15g", FMath::Abs(N) * Factor);
	const double Scaled = FCStringAnsi::Atod(Buffer);
	return NoNegativeZero(FMath::Sign(N) * FMath::RoundHalfFromZero(Scaled) / Factor);
}

double UTarinoiFixtureCoreFunctions::RoundTo(double N, const FTarinoiValue& Places)
{
	const double Count = Number(Places);
	if (Count != FMath::FloorToDouble(Count) || Count < 0.0)
	{
		UE_LOG(LogTarinoi, Error, TEXT("Core functions: RoundToPlaces needs a whole number of places, 0 or more, not %s."), *Places.Describe());
		return 0.0;
	}
	return RoundHalfAwayFromZero(N, static_cast<int32>(Count));
}

FRandomStream& UTarinoiFixtureCoreFunctions::Rng()
{
	static FRandomStream Stream(static_cast<int32>(FPlatformTime::Cycles()));
	return Stream;
}

double UTarinoiFixtureCoreFunctions::RollInteger(double Low, double High)
{
	const double From = FMath::CeilToDouble(FMath::Min(Low, High));
	const double To = FMath::FloorToDouble(FMath::Max(Low, High));
	if (To < From)
	{
		UE_LOG(LogTarinoi, Error, TEXT("Core functions: no whole number lies between %g and %g."), Low, High);
		return 0.0;
	}
	return From + FMath::FloorToDouble(Rng().FRand() * (To - From + 1.0));
}

double UTarinoiFixtureCoreFunctions::ParseNumber(const FString& Text)
{
	const FString Trimmed = Text.TrimStartAndEnd();
	FRegexMatcher Matcher(FRegexPattern(TEXT("^[+-]?(\\d+(\\.\\d*)?|\\.\\d+)([eE][+-]?\\d+)?$")), Trimmed);
	if (!Matcher.FindNext())
	{
		UE_LOG(LogTarinoi, Error, TEXT("Core functions: not a number: \"%s\"."), *Trimmed);
		return 0.0;
	}
	return FCString::Atod(*Trimmed);
}

int32 UTarinoiFixtureCoreFunctions::VisitCount(const FTarinoiValue& Card) const
{
	const UTarinoiRuntime* Runtime = Visits ? Visits.Get() : GetTypedOuter<UTarinoiRuntime>();
	if (!Runtime)
	{
		UE_LOG(LogTarinoi, Error, TEXT("Core functions: no visit counts to read. Bind this collection through a runtime's bindings, or set Visits."));
		return 0;
	}
	FString CardId;
	if (Card.Type == ETarinoiValueType::String)
	{
		CardId = Card.StringValue;
	}
	else if (Card.Type == ETarinoiValueType::Json)
	{
		CardId = Runtime->GetContextCardId();
	}
	if (CardId.IsEmpty())
	{
		UE_LOG(LogTarinoi, Error, TEXT("Core functions: not a card: %s."), *Card.Describe());
		return 0;
	}
	return Runtime->GetVisitCount(CardId);
}
