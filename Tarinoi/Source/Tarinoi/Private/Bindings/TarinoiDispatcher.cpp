// Copyright (c) 2026 Tarinoi Works Oy. MIT licensed; see LICENSE.md.

#include "Bindings/TarinoiDispatcher.h"

#include "Bindings/TarinoiBindings.h"
#include "Dom/JsonValue.h"
#include "Tarinoi.h"
#include "TarinoiJson.h"

#include <cstdio>

namespace
{
	const TCHAR* TypeOf(const FTarinoiValue& Value)
	{
		switch (Value.Type)
		{
		case ETarinoiValueType::None: return TEXT("unset");
		case ETarinoiValueType::Bool: return TEXT("boolean");
		case ETarinoiValueType::Number: return TEXT("number");
		case ETarinoiValueType::String: return TEXT("string");
		default: return TEXT("object");
		}
	}

	bool TypeError(const FString& Op, const TCHAR* Expected, const FTarinoiValue& Value, FString& Error)
	{
		Error = FString::Printf(TEXT("%s needs %s, not %s"), *Op, Expected, TypeOf(Value));
		return false;
	}

	/** Truthiness for the || fallback: "", 0, false and null are falsy. */
	bool IsTruthy(const FTarinoiValue& Value)
	{
		switch (Value.Type)
		{
		case ETarinoiValueType::None: return false;
		case ETarinoiValueType::Bool: return Value.BoolValue;
		case ETarinoiValueType::Number: return Value.NumberValue != 0.0;
		case ETarinoiValueType::String: return !Value.StringValue.IsEmpty();
		case ETarinoiValueType::Object: return Value.ObjectValue != nullptr;
		default: return true;
		}
	}

	bool SameValue(const FTarinoiValue& A, const FTarinoiValue& B)
	{
		switch (A.Type)
		{
		case ETarinoiValueType::None: return true;
		case ETarinoiValueType::Bool: return A.BoolValue == B.BoolValue;
		case ETarinoiValueType::Number: return A.NumberValue == B.NumberValue;
		case ETarinoiValueType::String: return A.StringValue.Equals(B.StringValue, ESearchCase::CaseSensitive);
		case ETarinoiValueType::Json: return A.JsonValue == B.JsonValue;
		default: return A.ObjectValue == B.ObjectValue;
		}
	}

	FTarinoiValue UnsetValue(const FString& DataType)
	{
		if (DataType == TEXT("string")) return FTarinoiValue::MakeString(FString());
		if (DataType == TEXT("number")) return FTarinoiValue::MakeNumber(0.0);
		if (DataType == TEXT("boolean")) return FTarinoiValue::MakeBool(false);
		return FTarinoiValue::None();
	}
}

FTarinoiDispatcher::FTarinoiDispatcher(UTarinoiBindings* InBindings)
	: Bindings(InBindings)
	, ContextCard(MakeShared<FJsonObject>())
{
}

// ---------------------------------------------------------------------------------------------
// Public evaluation
// ---------------------------------------------------------------------------------------------

bool FTarinoiDispatcher::EvalCondition(const FString& Expression)
{
	if (Expression.TrimStartAndEnd().IsEmpty())
	{
		return true;
	}

	const FTarinoiExprPtr Node = Ast(Expression);
	if (!Node.IsValid())
	{
		return false;
	}

	FTarinoiValue Value;
	FString Error;
	if (!Eval(*Node, false, Value, Error))
	{
		Report(Expression, FString::Printf(TEXT("condition '%s' failed: %s; treated as false"), *Expression, *Error));
		return false;
	}
	if (Value.Type != ETarinoiValueType::Bool)
	{
		Report(Expression, FString::Printf(TEXT("condition '%s' is %s, not true or false; treated as false"),
			*Expression, *Value.Describe()));
		return false;
	}
	return Value.BoolValue;
}

FTarinoiValue FTarinoiDispatcher::EvalCall(const FString& Expression)
{
	const FTarinoiExprPtr Node = Ast(Expression);
	if (!Node.IsValid())
	{
		return FTarinoiValue::None();
	}
	if (!TarinoiExpressionParser::IsCall(Node))
	{
		Report(Expression, FString::Printf(TEXT("'%s' is not a single function call; skipped"), *Expression));
		return FTarinoiValue::None();
	}

	FTarinoiValue Value;
	FString Error;
	if (!Eval(*Node, false, Value, Error))
	{
		Report(Expression, FString::Printf(TEXT("call '%s' failed: %s"), *Expression, *Error));
		return FTarinoiValue::None();
	}
	return Value;
}

FTarinoiValue FTarinoiDispatcher::EvalValue(const FString& Expression)
{
	if (Expression.TrimStartAndEnd().IsEmpty())
	{
		return FTarinoiValue::None();
	}

	const FTarinoiExprPtr Node = Ast(Expression);
	if (!Node.IsValid())
	{
		return FTarinoiValue::None();
	}

	FTarinoiValue Value;
	FString Error;
	if (!Eval(*Node, false, Value, Error))
	{
		Report(Expression, FString::Printf(TEXT("expression '%s' failed: %s"), *Expression, *Error));
		return FTarinoiValue::None();
	}
	return Value;
}

FTarinoiValue FTarinoiDispatcher::EvalSelector(const FString& Expression)
{
	const FTarinoiExprPtr Node = Ast(Expression);
	if (!Node.IsValid())
	{
		return FTarinoiValue::None();
	}
	if (TarinoiExpressionParser::IsCall(Node))
	{
		return EvalCall(Expression);
	}

	FTarinoiValue Value;
	FString Error;
	if (!Eval(*Node, false, Value, Error))
	{
		Report(Expression, FString::Printf(TEXT("output selector '%s' failed: %s"), *Expression, *Error));
		return FTarinoiValue::None();
	}
	if (Value.Type != ETarinoiValueType::Bool)
	{
		Report(Expression, FString::Printf(TEXT("output selector '%s' is %s, not true or false"),
			*Expression, *Value.Describe()));
		return FTarinoiValue::None();
	}
	return Value;
}

bool FTarinoiDispatcher::SelectorBound(const FString& Expression)
{
	const FTarinoiParseResult& Result = Parsed(Expression);
	return !Result.IsOk() || !Result.Ast.IsValid() || CallsBound(*Result.Ast);
}

bool FTarinoiDispatcher::CallsBound(const FTarinoiExpr& Node) const
{
	if (Node.Kind == ETarinoiExprKind::Call)
	{
		const UTarinoiFunctionCollection* Functions = Bindings.IsValid() ? Bindings->GetFunctions(Node.Collection) : nullptr;
		if (!Functions || !Functions->HasFunction(FName(*Node.Name)))
		{
			return false;
		}
	}
	for (const TSharedRef<const FTarinoiExpr>& Child : Node.Children)
	{
		if (!CallsBound(*Child))
		{
			return false;
		}
	}
	return true;
}

bool FTarinoiDispatcher::HasCall(const FString& Expression)
{
	if (Expression.IsEmpty() || !Bindings.IsValid())
	{
		return false;
	}

	const FTarinoiExprPtr& Node = Parsed(Expression).Ast;
	if (!TarinoiExpressionParser::IsCall(Node))
	{
		return false;
	}

	const UTarinoiFunctionCollection* Functions = Bindings->GetFunctions(Node->Collection);
	return Functions && Functions->HasFunction(FName(*Node->Name));
}

bool FTarinoiDispatcher::IsCallExpression(const FString& Expression)
{
	if (!Expression.TrimStart().StartsWith(TEXT("Fn."), ESearchCase::CaseSensitive))
	{
		return false;
	}
	const FTarinoiParseResult& Result = Parsed(Expression);
	return Result.IsOk() && TarinoiExpressionParser::IsCall(Result.Ast);
}

FString FTarinoiDispatcher::RenderLine(const FString& Line)
{
	if (!Line.Contains(TEXT("{{"), ESearchCase::CaseSensitive))
	{
		return Line;
	}

	if (!LineCache.Contains(Line))
	{
		LineCache.Add(Line, TarinoiExpressionParser::ParseLine(Line));
	}

	FString Out;
	for (const FTarinoiLineSegment& Segment : LineCache[Line])
	{
		if (!Segment.bIsValue)
		{
			Out += Segment.Text;
			continue;
		}
		if (!Segment.Error.IsEmpty())
		{
			Report(TEXT("line:") + Segment.Text,
				FString::Printf(TEXT("line value %s: %s; shown as written"), *Segment.Text, *Segment.Error));
			Out += Segment.Text;
			continue;
		}

		FTarinoiValue Value;
		FString Error;
		if (!Eval(*Segment.Expression, true, Value, Error))
		{
			Report(TEXT("line:") + Segment.Text,
				FString::Printf(TEXT("line value %s did not resolve: %s"), *Segment.Text, *Error));
			continue;
		}
		Out += ToText(Value);
	}
	return Out;
}

FString FTarinoiDispatcher::ToText(const FTarinoiValue& Value)
{
	const FTarinoiValue Resolved = Value.Resolve();
	switch (Resolved.Type)
	{
	case ETarinoiValueType::String: return Resolved.StringValue;
	case ETarinoiValueType::Bool: return Resolved.BoolValue ? TEXT("true") : TEXT("false");
	case ETarinoiValueType::Number: return FormatNumber(Resolved.NumberValue);
	default: return FString();
	}
}

FString FTarinoiDispatcher::FormatNumber(double Number)
{
	if (FMath::IsNaN(Number))
	{
		return TEXT("NaN");
	}
	if (!FMath::IsFinite(Number))
	{
		return Number > 0 ? TEXT("Infinity") : TEXT("-Infinity");
	}
	if (Number == 0.0)
	{
		return TEXT("0");
	}

	// The fewest significant digits that read back as the same number. %g finds them, but
	// writes 10 as 1e+01, so the digits are then written out in fixed notation: as many
	// decimals as the digits reach below the point. FString::Printf wants a literal format, so
	// the precision goes through the C library; a locale's decimal comma is put right.
	ANSICHAR Buffer[400];
	int32 Digits = 17;
	for (int32 Precision = 1; Precision <= 17; ++Precision)
	{
		snprintf(Buffer, sizeof(Buffer), "%.*g", Precision, Number);
		FString Text(ANSI_TO_TCHAR(Buffer));
		Text.ReplaceCharInline(TEXT(','), TEXT('.'));
		if (FCString::Atod(*Text) == Number)
		{
			Digits = Precision;
			break;
		}
	}
	const int32 Exponent = FMath::FloorToInt32(FMath::LogX(10.0, FMath::Abs(Number)));
	const int32 Decimals = FMath::Clamp(Digits - 1 - Exponent, 0, 340);
	snprintf(Buffer, sizeof(Buffer), "%.*f", Decimals, Number);
	FString Text(ANSI_TO_TCHAR(Buffer));
	Text.ReplaceCharInline(TEXT(','), TEXT('.'));
	if (Text.Contains(TEXT(".")))
	{
		// log10 can land a hair under a power of ten and ask for one decimal too many.
		while (Text.EndsWith(TEXT("0")))
		{
			Text.LeftChopInline(1);
		}
		Text.RemoveFromEnd(TEXT("."));
	}
	return Text;
}

// ---------------------------------------------------------------------------------------------
// Parsing and reporting
// ---------------------------------------------------------------------------------------------

const FTarinoiParseResult& FTarinoiDispatcher::Parsed(const FString& Expression)
{
	if (const FTarinoiParseResult* Cached = Cache.Find(Expression))
	{
		return *Cached;
	}
	return Cache.Add(Expression, TarinoiExpressionParser::Parse(Expression));
}

FTarinoiExprPtr FTarinoiDispatcher::Ast(const FString& Expression)
{
	const FTarinoiParseResult& Result = Parsed(Expression);
	if (!Result.IsOk())
	{
		Report(Expression, FString::Printf(TEXT("can't parse '%s': %s"), *Expression, *Result.Error));
		return nullptr;
	}
	return Result.Ast;
}

void FTarinoiDispatcher::Report(const FString& Key, const FString& Message)
{
	bool bAlreadyReported = false;
	Reported.Add(Key, &bAlreadyReported);
	if (!bAlreadyReported)
	{
		UE_LOG(LogTarinoi, Error, TEXT("Dispatcher: %s"), *Message);
	}
}

// ---------------------------------------------------------------------------------------------
// Evaluation
// ---------------------------------------------------------------------------------------------

bool FTarinoiDispatcher::Eval(const FTarinoiExpr& Node, bool bLine, FTarinoiValue& Out, FString& Error)
{
	switch (Node.Kind)
	{
	case ETarinoiExprKind::Literal:
		Out = Node.Value;
		return true;
	case ETarinoiExprKind::Ref:
		return ReadRef(Node, bLine, Out, Error);
	case ETarinoiExprKind::Call:
		return Call(Node, bLine, Out, Error);
	case ETarinoiExprKind::Unary:
		return Unary(Node, bLine, Out, Error);
	case ETarinoiExprKind::Binary:
		return Binary(Node, bLine, Out, Error);
	}
	Error = TEXT("malformed expression");
	return false;
}

bool FTarinoiDispatcher::Unary(const FTarinoiExpr& Node, bool bLine, FTarinoiValue& Out, FString& Error)
{
	FTarinoiValue Value;
	if (!Eval(*Node.Children[0], bLine, Value, Error))
	{
		return false;
	}
	if (Node.Op == TEXT("!"))
	{
		if (Value.Type != ETarinoiValueType::Bool)
		{
			return TypeError(Node.Op, TEXT("a boolean"), Value, Error);
		}
		Out = FTarinoiValue::MakeBool(!Value.BoolValue);
		return true;
	}
	if (Value.Type != ETarinoiValueType::Number)
	{
		return TypeError(Node.Op, TEXT("a number"), Value, Error);
	}
	Out = FTarinoiValue::MakeNumber(-Value.NumberValue);
	return true;
}

bool FTarinoiDispatcher::Binary(const FTarinoiExpr& Node, bool bLine, FTarinoiValue& Out, FString& Error)
{
	const FString& Op = Node.Op;
	if (Op == TEXT("||") || Op == TEXT("??"))
	{
		FTarinoiValue Left;
		if (!Eval(*Node.Children[0], bLine, Left, Error))
		{
			// In a line, a left side that can't be resolved falls back too.
			return bLine && Eval(*Node.Children[1], bLine, Out, Error);
		}
		const bool bUseRight = Op == TEXT("??") ? Left.IsNone() : !IsTruthy(Left);
		if (bUseRight)
		{
			return Eval(*Node.Children[1], bLine, Out, Error);
		}
		Out = Left;
		return true;
	}

	if (Op == TEXT("&&"))
	{
		FTarinoiValue Left;
		if (!Eval(*Node.Children[0], bLine, Left, Error))
		{
			return false;
		}
		if (Left.Type != ETarinoiValueType::Bool)
		{
			return TypeError(Op, TEXT("a boolean"), Left, Error);
		}
		if (!Left.BoolValue)
		{
			Out = FTarinoiValue::MakeBool(false);
			return true;
		}
		FTarinoiValue Right;
		if (!Eval(*Node.Children[1], bLine, Right, Error))
		{
			return false;
		}
		if (Right.Type != ETarinoiValueType::Bool)
		{
			return TypeError(Op, TEXT("a boolean"), Right, Error);
		}
		Out = Right;
		return true;
	}

	FTarinoiValue A;
	FTarinoiValue B;
	if (!Eval(*Node.Children[0], bLine, A, Error) || !Eval(*Node.Children[1], bLine, B, Error))
	{
		return false;
	}

	const bool bSameType = FCString::Strcmp(TypeOf(A), TypeOf(B)) == 0;
	if (Op == TEXT("==") || Op == TEXT("!="))
	{
		if (!bSameType)
		{
			Error = FString::Printf(TEXT("%s needs two values of the same type, not %s and %s"), *Op, TypeOf(A), TypeOf(B));
			return false;
		}
		const bool bSame = SameValue(A, B);
		Out = FTarinoiValue::MakeBool(Op == TEXT("==") ? bSame : !bSame);
		return true;
	}

	if (Op == TEXT("+") && (A.Type == ETarinoiValueType::String || B.Type == ETarinoiValueType::String))
	{
		if (!bSameType)
		{
			Error = FString::Printf(TEXT("+ needs two values of the same type, not %s and %s"), TypeOf(A), TypeOf(B));
			return false;
		}
		Out = FTarinoiValue::MakeString(A.StringValue + B.StringValue);
		return true;
	}

	if (A.Type != ETarinoiValueType::Number)
	{
		return TypeError(Op, TEXT("a number"), A, Error);
	}
	if (B.Type != ETarinoiValueType::Number)
	{
		return TypeError(Op, TEXT("a number"), B, Error);
	}

	const double X = A.NumberValue;
	const double Y = B.NumberValue;
	if (Op == TEXT("+")) { Out = FTarinoiValue::MakeNumber(X + Y); return true; }
	if (Op == TEXT("-")) { Out = FTarinoiValue::MakeNumber(X - Y); return true; }
	if (Op == TEXT("*")) { Out = FTarinoiValue::MakeNumber(X * Y); return true; }
	if (Op == TEXT("/") || Op == TEXT("%"))
	{
		if (Y == 0.0)
		{
			Error = FString::Printf(TEXT("division by zero: %s"), *Op);
			return false;
		}
		// fmod takes the sign of the dividend, as Tarinoi's % does.
		Out = FTarinoiValue::MakeNumber(Op == TEXT("/") ? X / Y : FMath::Fmod(X, Y));
		return true;
	}
	if (Op == TEXT("<")) { Out = FTarinoiValue::MakeBool(X < Y); return true; }
	if (Op == TEXT("<=")) { Out = FTarinoiValue::MakeBool(X <= Y); return true; }
	if (Op == TEXT(">")) { Out = FTarinoiValue::MakeBool(X > Y); return true; }
	if (Op == TEXT(">=")) { Out = FTarinoiValue::MakeBool(X >= Y); return true; }

	Error = FString::Printf(TEXT("unsupported operator %s"), *Op);
	return false;
}

bool FTarinoiDispatcher::ReadRef(const FTarinoiExpr& Node, bool bLine, FTarinoiValue& Out, FString& Error)
{
	const TArray<FString>& Seg = Node.Segments;
	if (Seg[0] == TEXT("Var"))
	{
		FTarinoiValue Reference;
		if (!VariableRef(Node, Reference, Error))
		{
			return false;
		}
		Out = Reference.Resolve();
		if (Out.IsNone())
		{
			if (const FString* Type = VariableTypes.Find(Seg[1] + TEXT(".") + Seg[2]))
			{
				Out = UnsetValue(*Type);
			}
		}
		return true;
	}

	if (Seg[0] == TEXT("Ls"))
	{
		if (Seg.Num() != 4)
		{
			Error = TEXT("malformed list reference ") + Node.Path;
			return false;
		}
		return ListOption(Seg[1], Seg[2], Seg[3], Out, Error);
	}

	if (Seg[0] == TEXT("Ent"))
	{
		if (Seg.Num() < TarinoiEntityFields::EntitySegments)
		{
			Error = TEXT("malformed entity reference ") + Node.Path;
			return false;
		}
		if (Seg.Num() > TarinoiEntityFields::EntitySegments)
		{
			return EntityField(Node, Out, Error);
		}
		if (bLine)
		{
			const FTarinoiEntityEntry* Entry = Entity(Node, Error);
			if (!Entry)
			{
				return false;
			}
			const TSharedPtr<FJsonObject> Payload = TarinoiJson::Obj(Entry->Document, TEXT("payload"));
			Out = FTarinoiValue::FromJson(Payload.IsValid() ? Payload->TryGetField(TEXT("label")) : nullptr);
			return true;
		}
		return EntityValue(Node, Out, Error);
	}

	if (Seg[0] == TEXT("Card"))
	{
		if (bLine)
		{
			Error = TEXT("a card is not a value to show: ") + Node.Path;
			return false;
		}
		return CardValue(Node, Out, Error);
	}

	Error = TEXT("unknown reference ") + Node.Path;
	return false;
}

bool FTarinoiDispatcher::VariableRef(const FTarinoiExpr& Node, FTarinoiValue& Out, FString& Error)
{
	const TArray<FString>& Seg = Node.Segments;
	if (Seg.Num() != 3)
	{
		Error = TEXT("malformed variable reference ") + Node.Path;
		return false;
	}
	UTarinoiVariableCollection* Variables = Bindings.IsValid() ? Bindings->GetVariables(Seg[1]) : nullptr;
	if (!Variables)
	{
		Error = FString::Printf(TEXT("no bindings registered for variable collection '%s'"), *Seg[1]);
		return false;
	}
	Out = FTarinoiValue::MakeVariable(Variables, Seg[1], FName(*Seg[2]));
	return true;
}

bool FTarinoiDispatcher::CardValue(const FTarinoiExpr& Node, FTarinoiValue& Out, FString& Error)
{
	if (Node.Segments[1] == TEXT("CurrentContextCard"))
	{
		Out = FTarinoiValue::MakeJson(ContextCard);
		return true;
	}
	if (Node.Segments[1].IsEmpty())
	{
		Error = TEXT("malformed card reference");
		return false;
	}
	Out = FTarinoiValue::MakeString(Node.Segments[1]);
	return true;
}

bool FTarinoiDispatcher::Call(const FTarinoiExpr& Node, bool bLine, FTarinoiValue& Out, FString& Error)
{
	UTarinoiFunctionCollection* Functions = Bindings.IsValid() ? Bindings->GetFunctions(Node.Collection) : nullptr;
	if (!Functions)
	{
		Error = FString::Printf(TEXT("no bindings registered for function collection '%s'"), *Node.Collection);
		return false;
	}

	const FName Name(*Node.Name);
	if (!Functions->HasFunction(Name))
	{
		Error = FString::Printf(TEXT("function '%s' is not implemented; regenerate your bindings if it was added recently"), *Node.Path);
		return false;
	}

	if (bLine)
	{
		const FString* Effect = FunctionEffects.Find(Node.Collection + TEXT(".") + Node.Name);
		if (!Effect || *Effect != TEXT("pure"))
		{
			Error = FString::Printf(TEXT("%s is not declared pure, so a line doesn't call it"), *Node.Path);
			return false;
		}
	}

	TArray<FTarinoiValue> Args;
	Args.Reserve(Node.Children.Num());
	for (const TSharedRef<const FTarinoiExpr>& Arg : Node.Children)
	{
		FTarinoiValue Value;
		bool bOk;
		if (Arg->Kind == ETarinoiExprKind::Ref && Arg->Segments[0] == TEXT("Var"))
		{
			bOk = VariableRef(*Arg, Value, Error);
		}
		else if (Arg->Kind == ETarinoiExprKind::Ref && Arg->Segments[0] == TEXT("Card"))
		{
			bOk = CardValue(*Arg, Value, Error);
		}
		else if (Arg->Kind == ETarinoiExprKind::Ref && Arg->Segments[0] == TEXT("Ent")
			&& Arg->Segments.Num() == TarinoiEntityFields::EntitySegments)
		{
			bOk = EntityValue(*Arg, Value, Error);
		}
		else
		{
			bOk = Eval(*Arg, bLine, Value, Error);
		}
		if (!bOk)
		{
			return false;
		}
		Args.Add(Value);
	}

	if (UE_LOG_ACTIVE(LogTarinoi, Verbose))
	{
		TArray<FString> Described;
		for (const FTarinoiValue& Arg : Args)
		{
			Described.Add(Arg.Describe());
		}
		UE_LOG(LogTarinoi, Verbose, TEXT("-> %s(%s)"), *Node.Path, *FString::Join(Described, TEXT(", ")));
	}

	FTarinoiValue Result;
	if (!Functions->TryInvoke(Name, Args, Result))
	{
		Error = FString::Printf(TEXT("could not call '%s'"), *Node.Path);
		return false;
	}

	UE_LOG(LogTarinoi, Verbose, TEXT("   <- %s"), *Result.Describe());
	Out = Result.Resolve();
	return true;
}

bool FTarinoiDispatcher::ListOption(const FString& Collection, const FString& List, const FString& Key,
	FTarinoiValue& Out, FString& Error)
{
	const TArray<TSharedPtr<FJsonObject>>* Options = Lists.Find(Collection + TEXT("/") + List);
	if (!Options)
	{
		Error = FString::Printf(TEXT("no list 'Ls.%s.%s' in the synced content"), *Collection, *List);
		return false;
	}

	for (const TSharedPtr<FJsonObject>& Option : *Options)
	{
		if (TarinoiJson::Str(Option, TEXT("key")).Equals(Key, ESearchCase::CaseSensitive))
		{
			// Newer content uses option_value; older content used value.
			TSharedPtr<FJsonValue> Value = Option->TryGetField(TEXT("option_value"));
			if (!Value.IsValid())
			{
				Value = Option->TryGetField(TEXT("value"));
			}
			Out = FTarinoiValue::FromJson(Value);
			return true;
		}
	}

	Error = FString::Printf(TEXT("list 'Ls.%s.%s' has no option '%s'"), *Collection, *List, *Key);
	return false;
}

const FTarinoiEntityEntry* FTarinoiDispatcher::Entity(const FTarinoiExpr& Node, FString& Error) const
{
	const TArray<FString>& Seg = Node.Segments;
	const FTarinoiEntityEntry* Entry = Entities.Find(Seg[1] + TEXT("/") + Seg[2] + TEXT("/") + Seg[3]);
	if (!Entry)
	{
		Error = FString::Printf(TEXT("no entity Ent.%s.%s.%s"), *Seg[1], *Seg[2], *Seg[3]);
	}
	return Entry;
}

bool FTarinoiDispatcher::EntityValue(const FTarinoiExpr& Node, FTarinoiValue& Out, FString& Error)
{
	// The game's bound entity collection for the group, if it has one; else the synced payload.
	if (UTarinoiEntityCollection* Bound = Bindings.IsValid() ? Bindings->GetEntities(Node.Segments[2]) : nullptr)
	{
		Out = FTarinoiValue::MakeObject(Bound->GetEntity(FName(*Node.Segments[3])));
		return true;
	}

	const FTarinoiEntityEntry* Entry = Entity(Node, Error);
	if (!Entry)
	{
		return false;
	}
	Out = FTarinoiValue::MakeJson(TarinoiJson::Obj(Entry->Document, TEXT("payload")));
	return true;
}

bool FTarinoiDispatcher::EntityField(const FTarinoiExpr& Node, FTarinoiValue& Out, FString& Error)
{
	const FTarinoiEntityEntry* Entry = Entity(Node, Error);
	if (!Entry)
	{
		return false;
	}

	TArray<FString> Field(Node.Segments.GetData() + TarinoiEntityFields::EntitySegments,
		Node.Segments.Num() - TarinoiEntityFields::EntitySegments);
	const TarinoiEntityFields::FFieldType Type = TarinoiEntityFields::Type(Entry->Template, Field);
	if (!Type.Issue.IsEmpty())
	{
		Error = Node.Path + TEXT(": ") + Type.Issue;
		return false;
	}

	TSharedPtr<FJsonValue> Json;
	if (!TarinoiEntityFields::Read(Entry->Document, Field, Json, Error))
	{
		Error = Node.Path + TEXT(": ") + Error;
		return false;
	}

	const FTarinoiValue Value = FTarinoiValue::FromJson(Json);
	if (Value.IsNone() || (Type.bListRef && Value.Type == ETarinoiValueType::String && Value.StringValue.IsEmpty()))
	{
		Out = FTarinoiValue::None();
		return true;
	}
	if (!Type.bListRef)
	{
		Out = Value;
		return true;
	}

	TArray<FString> Ls;
	Value.ToString().ParseIntoArray(Ls, TEXT("."), false);
	if (Ls.Num() != 4 || Ls[0] != TEXT("Ls"))
	{
		Error = FString::Printf(TEXT("%s holds '%s', not a list reference"), *Node.Path, *Value.ToString());
		return false;
	}
	return ListOption(Ls[1], Ls[2], Ls[3], Out, Error);
}
