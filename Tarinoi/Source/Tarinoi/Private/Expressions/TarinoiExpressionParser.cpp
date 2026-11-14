// Copyright (c) 2026 Tarinoi Works Oy. MIT licensed; see LICENSE.md.

#include "Expressions/TarinoiExpression.h"

#include "Dom/JsonValue.h"

namespace
{
	enum class ETokenKind : uint8
	{
		Path,
		Number,
		String,
		Operator,
		Not,
		LParen,
		RParen,
		Comma,
	};

	struct FToken
	{
		ETokenKind Kind = ETokenKind::Operator;
		FString Text;
		double Number = 0.0;
		FString StringValue;
		int32 From = 0;
		int32 To = 0;
	};

	/** Operator tokens, longest first so <= is never read as < then =. */
	const TCHAR* const Operators[] = {
		TEXT("??"), TEXT("||"), TEXT("&&"), TEXT("=="), TEXT("!="), TEXT("<="), TEXT(">="),
		TEXT("<"), TEXT(">"), TEXT("+"), TEXT("-"), TEXT("*"), TEXT("/"), TEXT("%"),
	};

	int32 Precedence(const FString& Op)
	{
		if (Op == TEXT("??") || Op == TEXT("||")) return 1;
		if (Op == TEXT("&&")) return 2;
		if (Op == TEXT("==") || Op == TEXT("!=")) return 3;
		if (Op == TEXT("<") || Op == TEXT("<=") || Op == TEXT(">") || Op == TEXT(">=")) return 4;
		if (Op == TEXT("+") || Op == TEXT("-")) return 5;
		return 6;
	}

	bool IsDigit(TCHAR C) { return C >= TEXT('0') && C <= TEXT('9'); }

	bool IsWordStart(TCHAR C)
	{
		return C == TEXT('_') || C == TEXT('$') || (C >= TEXT('a') && C <= TEXT('z')) || (C >= TEXT('A') && C <= TEXT('Z'));
	}

	bool IsWord(TCHAR C) { return IsWordStart(C) || IsDigit(C); }

	bool At(const FString& Text, int32 I, const TCHAR* What)
	{
		const int32 Len = FCString::Strlen(What);
		return I + Len <= Text.Len() && FCString::Strncmp(*Text + I, What, Len) == 0;
	}

	/** Tokenizes an expression; returns the first error, or empty. */
	FString Tokenize(const FString& Expr, TArray<FToken>& Out)
	{
		int32 I = 0;
		while (I < Expr.Len())
		{
			const TCHAR C = Expr[I];
			if (FChar::IsWhitespace(C))
			{
				++I;
				continue;
			}

			if (C == TEXT('(') || C == TEXT(')') || C == TEXT(','))
			{
				FToken T;
				T.Kind = C == TEXT('(') ? ETokenKind::LParen : C == TEXT(')') ? ETokenKind::RParen : ETokenKind::Comma;
				T.Text = FString(1, &C);
				T.From = I;
				T.To = I + 1;
				Out.Add(T);
				++I;
				continue;
			}

			const TCHAR* Op = nullptr;
			for (const TCHAR* Candidate : Operators)
			{
				if (At(Expr, I, Candidate))
				{
					Op = Candidate;
					break;
				}
			}
			if (Op)
			{
				FToken T;
				T.Kind = ETokenKind::Operator;
				T.Text = Op;
				T.From = I;
				T.To = I + T.Text.Len();
				Out.Add(T);
				I = T.To;
				continue;
			}

			if (C == TEXT('!'))
			{
				FToken T;
				T.Kind = ETokenKind::Not;
				T.Text = TEXT("!");
				T.From = I;
				T.To = I + 1;
				Out.Add(T);
				++I;
				continue;
			}

			if (C == TEXT('"') || C == TEXT('\''))
			{
				FString Value;
				int32 J = I + 1;
				bool bTerminated = false;
				while (J < Expr.Len())
				{
					const TCHAR D = Expr[J];
					if (D == C)
					{
						bTerminated = true;
						break;
					}
					if (D == TEXT('\\') && J + 1 < Expr.Len())
					{
						const TCHAR Next = Expr[J + 1];
						Value.AppendChar(Next == TEXT('n') ? TEXT('\n') : Next == TEXT('t') ? TEXT('\t') : Next);
						J += 2;
						continue;
					}
					Value.AppendChar(D);
					++J;
				}
				if (!bTerminated)
				{
					return TEXT("unterminated string");
				}
				FToken T;
				T.Kind = ETokenKind::String;
				T.Text = Expr.Mid(I, J + 1 - I);
				T.StringValue = Value;
				T.From = I;
				T.To = J + 1;
				Out.Add(T);
				I = J + 1;
				continue;
			}

			if (IsDigit(C))
			{
				int32 J = I;
				while (J < Expr.Len() && IsDigit(Expr[J]))
				{
					++J;
				}
				if (J + 1 < Expr.Len() && Expr[J] == TEXT('.') && IsDigit(Expr[J + 1]))
				{
					++J;
					while (J < Expr.Len() && IsDigit(Expr[J]))
					{
						++J;
					}
				}
				FToken T;
				T.Kind = ETokenKind::Number;
				T.Text = Expr.Mid(I, J - I);
				T.Number = FCString::Atod(*T.Text);
				T.From = I;
				T.To = J;
				Out.Add(T);
				I = J;
				continue;
			}

			if (At(Expr, I, TEXT("Card.")))
			{
				// A card is named by its document id, which may contain "-".
				int32 J = I + 5;
				while (J < Expr.Len() && (IsWord(Expr[J]) || Expr[J] == TEXT('-')))
				{
					++J;
				}
				FToken T;
				T.Kind = ETokenKind::Path;
				T.Text = Expr.Mid(I, J - I);
				T.From = I;
				T.To = J;
				Out.Add(T);
				I = J;
				continue;
			}

			if (IsWordStart(C))
			{
				int32 J = I;
				while (J < Expr.Len() && (IsWord(Expr[J]) || Expr[J] == TEXT('.')))
				{
					++J;
				}
				FToken T;
				T.Kind = ETokenKind::Path;
				T.Text = Expr.Mid(I, J - I);
				T.From = I;
				T.To = J;
				Out.Add(T);
				I = J;
				continue;
			}

			return FString::Printf(TEXT("unexpected character '%c'"), C);
		}
		return FString();
	}

	/** Recursive descent over the tokens, by precedence climbing. Keeps the first error only. */
	class FParser
	{
	public:
		explicit FParser(const TArray<FToken>& InTokens) : Tokens(InTokens) {}

		FString Error;

		bool AtEnd() const { return Pos >= Tokens.Num(); }

		FString PeekText() const { return AtEnd() ? FString(TEXT("end of expression")) : Tokens[Pos].Text; }

		void Fail(const FString& Message)
		{
			if (Error.IsEmpty())
			{
				Error = Message;
			}
		}

		TSharedRef<FTarinoiExpr> Expression(int32 MinPrecedence)
		{
			TSharedRef<FTarinoiExpr> Left = Unary();
			while (Error.IsEmpty() && Is(ETokenKind::Operator))
			{
				const FString Op = Tokens[Pos].Text;
				const int32 P = Precedence(Op);
				if (P < MinPrecedence)
				{
					break;
				}
				++Pos;
				TSharedRef<FTarinoiExpr> Right = Expression(P + 1);
				TSharedRef<FTarinoiExpr> Node = MakeShared<FTarinoiExpr>();
				Node->Kind = ETarinoiExprKind::Binary;
				Node->Op = Op;
				Node->Children = {Left, Right};
				Left = Node;
			}
			return Left;
		}

	private:
		const TArray<FToken>& Tokens;
		int32 Pos = 0;

		bool Is(ETokenKind Kind) const { return !AtEnd() && Tokens[Pos].Kind == Kind; }

		static TSharedRef<FTarinoiExpr> Literal(const FTarinoiValue& Value)
		{
			TSharedRef<FTarinoiExpr> Node = MakeShared<FTarinoiExpr>();
			Node->Kind = ETarinoiExprKind::Literal;
			Node->Value = Value;
			return Node;
		}

		TSharedRef<FTarinoiExpr> Unary()
		{
			const bool bNot = Is(ETokenKind::Not);
			const bool bMinus = Is(ETokenKind::Operator) && Tokens[Pos].Text == TEXT("-");
			if (bNot || bMinus)
			{
				const FToken& Token = Tokens[Pos++];
				if (bMinus && Is(ETokenKind::Number) && Tokens[Pos].From == Token.To)
				{
					// -1 is a number, not the negation of one.
					return Literal(FTarinoiValue::MakeNumber(-Tokens[Pos++].Number));
				}
				TSharedRef<FTarinoiExpr> Node = MakeShared<FTarinoiExpr>();
				Node->Kind = ETarinoiExprKind::Unary;
				Node->Op = bNot ? TEXT("!") : TEXT("-");
				Node->Children = {Unary()};
				return Node;
			}
			return Primary();
		}

		TSharedRef<FTarinoiExpr> Primary()
		{
			if (AtEnd())
			{
				Fail(TEXT("expected a value, got end of expression"));
				return Literal(FTarinoiValue::None());
			}

			const FToken& Token = Tokens[Pos];
			switch (Token.Kind)
			{
			case ETokenKind::LParen:
			{
				++Pos;
				TSharedRef<FTarinoiExpr> Inner = Expression(1);
				if (Is(ETokenKind::RParen))
				{
					++Pos;
				}
				else
				{
					Fail(TEXT("unclosed '('"));
				}
				return Inner;
			}
			case ETokenKind::String:
				++Pos;
				return Literal(FTarinoiValue::MakeString(Token.StringValue));
			case ETokenKind::Number:
				++Pos;
				return Literal(FTarinoiValue::MakeNumber(Token.Number));
			case ETokenKind::Path:
				++Pos;
				return Path(Token);
			default:
				Fail(FString::Printf(TEXT("expected a value, got '%s'"), *Token.Text));
				return Literal(FTarinoiValue::None());
			}
		}

		TSharedRef<FTarinoiExpr> Path(const FToken& Token)
		{
			const FString& Raw = Token.Text;
			TArray<FString> Segments;
			if (Raw.StartsWith(TEXT("Card."), ESearchCase::CaseSensitive))
			{
				Segments = {TEXT("Card"), Raw.Mid(5)};
			}
			else
			{
				Raw.ParseIntoArray(Segments, TEXT("."), false);
			}

			if (Segments.Num() == 1)
			{
				if (Raw == TEXT("true")) return Literal(FTarinoiValue::MakeBool(true));
				if (Raw == TEXT("false")) return Literal(FTarinoiValue::MakeBool(false));
				if (Raw == TEXT("null")) return Literal(FTarinoiValue::None());
			}

			for (const FString& Segment : Segments)
			{
				if (Segment.IsEmpty() || Segment[0] == TEXT('$'))
				{
					Fail(FString::Printf(TEXT("incomplete reference '%s'"), *Raw));
					return Literal(FTarinoiValue::None());
				}
			}

			if (!Is(ETokenKind::LParen))
			{
				TSharedRef<FTarinoiExpr> Node = MakeShared<FTarinoiExpr>();
				Node->Kind = ETarinoiExprKind::Ref;
				Node->Path = Raw;
				Node->Segments = Segments;
				return Node;
			}

			++Pos; // (
			TArray<TSharedRef<const FTarinoiExpr>> Args;
			if (Is(ETokenKind::RParen))
			{
				++Pos;
			}
			else
			{
				while (Error.IsEmpty())
				{
					Args.Add(Expression(1));
					if (Is(ETokenKind::Comma))
					{
						++Pos;
						continue;
					}
					if (Is(ETokenKind::RParen))
					{
						++Pos;
						break;
					}
					Fail(AtEnd()
						? FString::Printf(TEXT("unclosed call to %s"), *Raw)
						: FString::Printf(TEXT("unexpected '%s' in call to %s"), *PeekText(), *Raw));
				}
			}

			if (Segments.Num() != 3 || Segments[0] != TEXT("Fn"))
			{
				Fail(FString::Printf(TEXT("%s is not a function"), *Raw));
				return Literal(FTarinoiValue::None());
			}

			TSharedRef<FTarinoiExpr> Node = MakeShared<FTarinoiExpr>();
			Node->Kind = ETarinoiExprKind::Call;
			Node->Path = Raw;
			Node->Collection = Segments[1];
			Node->Name = Segments[2];
			Node->Children = MoveTemp(Args);
			return Node;
		}
	};

	int32 NextOpening(const FString& Text, int32 From)
	{
		int32 At = Text.Find(TEXT("{{"), ESearchCase::CaseSensitive, ESearchDir::FromStart, From);
		while (At > 0 && Text[At - 1] == TEXT('\\'))
		{
			At = Text.Find(TEXT("{{"), ESearchCase::CaseSensitive, ESearchDir::FromStart, At + 1);
		}
		return At;
	}
}

FString FTarinoiExpr::ToString() const
{
	switch (Kind)
	{
	case ETarinoiExprKind::Literal:
		switch (Value.Type)
		{
		case ETarinoiValueType::Bool: return Value.BoolValue ? TEXT("true") : TEXT("false");
		case ETarinoiValueType::Number: return FString::SanitizeFloat(Value.NumberValue, 0);
		case ETarinoiValueType::String: return FString::Printf(TEXT("\"%s\""), *Value.StringValue);
		default: return TEXT("null");
		}
	case ETarinoiExprKind::Ref:
		return Path;
	case ETarinoiExprKind::Call:
	{
		TArray<FString> Args;
		for (const TSharedRef<const FTarinoiExpr>& Arg : Children)
		{
			Args.Add(Arg->ToString());
		}
		return FString::Printf(TEXT("%s(%s)"), *Path, *FString::Join(Args, TEXT(", ")));
	}
	case ETarinoiExprKind::Unary:
		return Op + Children[0]->ToString();
	case ETarinoiExprKind::Binary:
		return FString::Printf(TEXT("(%s %s %s)"), *Children[0]->ToString(), *Op, *Children[1]->ToString());
	}
	return FString();
}

namespace TarinoiExpressionParser
{
	FTarinoiParseResult Parse(const FString& Expression)
	{
		FTarinoiParseResult Result;
		TArray<FToken> Tokens;
		Result.Error = Tokenize(Expression, Tokens);
		if (!Result.Error.IsEmpty())
		{
			return Result;
		}
		if (Tokens.Num() == 0)
		{
			Result.Error = TEXT("empty expression");
			return Result;
		}

		FParser Parser(Tokens);
		TSharedRef<FTarinoiExpr> Ast = Parser.Expression(1);
		if (Parser.Error.IsEmpty() && !Parser.AtEnd())
		{
			Parser.Fail(FString::Printf(TEXT("unexpected '%s'"), *Parser.PeekText()));
		}
		Result.Error = Parser.Error;
		if (Result.Error.IsEmpty())
		{
			Result.Ast = Ast;
		}
		return Result;
	}

	bool IsCall(const FTarinoiExprPtr& Node)
	{
		return Node.IsValid() && Node->Kind == ETarinoiExprKind::Call;
	}

	TArray<FTarinoiLineSegment> ParseLine(const FString& Text)
	{
		TArray<FTarinoiLineSegment> Segments;
		FString Buffer;
		int32 I = 0;
		while (I < Text.Len())
		{
			if (At(Text, I, TEXT("\\{{")))
			{
				Buffer += TEXT("{{");
				I += 3;
				continue;
			}
			if (!At(Text, I, TEXT("{{")))
			{
				Buffer.AppendChar(Text[I]);
				++I;
				continue;
			}

			if (!Buffer.IsEmpty())
			{
				FTarinoiLineSegment Literal;
				Literal.Text = MoveTemp(Buffer);
				Segments.Add(MoveTemp(Literal));
				Buffer.Reset();
			}

			const int32 InnerFrom = I + 2;
			const int32 Close = Text.Find(TEXT("}}"), ESearchCase::CaseSensitive, ESearchDir::FromStart, InnerFrom);
			const int32 Reopen = NextOpening(Text, InnerFrom);
			const bool bClosed = Close != INDEX_NONE && (Reopen == INDEX_NONE || Close < Reopen);
			const int32 InnerTo = bClosed ? Close : Reopen == INDEX_NONE ? Text.Len() : Reopen;
			const int32 To = bClosed ? Close + 2 : InnerTo;

			FTarinoiLineSegment Value;
			Value.bIsValue = true;
			Value.Text = Text.Mid(I, To - I);
			if (!bClosed)
			{
				Value.Error = TEXT("unclosed {{");
			}
			else
			{
				FTarinoiParseResult Parsed = Parse(Text.Mid(InnerFrom, InnerTo - InnerFrom));
				Value.Expression = Parsed.Ast;
				Value.Error = Parsed.Error;
			}
			Segments.Add(MoveTemp(Value));
			I = To;
		}

		if (!Buffer.IsEmpty())
		{
			FTarinoiLineSegment Literal;
			Literal.Text = MoveTemp(Buffer);
			Segments.Add(MoveTemp(Literal));
		}
		return Segments;
	}

	bool HasInterpolation(const FString& Line)
	{
		if (!Line.Contains(TEXT("{{"), ESearchCase::CaseSensitive))
		{
			return false;
		}
		for (const FTarinoiLineSegment& Segment : ParseLine(Line))
		{
			if (Segment.bIsValue)
			{
				return true;
			}
		}
		return false;
	}
}

namespace TarinoiEntityFields
{
	namespace
	{
		FFieldType Issue(const TCHAR* What)
		{
			FFieldType T;
			T.Issue = What;
			return T;
		}

		FString Str(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field)
		{
			FString Out;
			return Object.IsValid() && Object->TryGetStringField(Field, Out) ? Out : FString();
		}

		TSharedPtr<FJsonObject> FindProp(const TArray<TSharedPtr<FJsonValue>>* Props, const FString& Name)
		{
			if (Props)
			{
				for (const TSharedPtr<FJsonValue>& Prop : *Props)
				{
					const TSharedPtr<FJsonObject>* Object = nullptr;
					if (Prop.IsValid() && Prop->TryGetObject(Object) && Str(*Object, TEXT("name")) == Name)
					{
						return *Object;
					}
				}
			}
			return nullptr;
		}

		bool IsScalar(const FString& Type)
		{
			return Type == TEXT("string") || Type == TEXT("number") || Type == TEXT("boolean");
		}
	}

	FFieldType Type(const TSharedPtr<FJsonObject>& Template, const TArray<FString>& Field)
	{
		const FString Joined = FString::Join(Field, TEXT("."));
		if (Joined == TEXT("identifier") || Joined == TEXT("payload.label") || Joined == TEXT("payload.description"))
		{
			return FFieldType{TEXT("string"), false, FString()};
		}
		if (Joined == TEXT("payload.is_player_character"))
		{
			return FFieldType{TEXT("boolean"), false, FString()};
		}
		if (Field.Num() <= 2 || Field[0] != TEXT("payload") || Field[1] != TEXT("data"))
		{
			return Issue(TEXT("unknown field"));
		}

		const TArray<TSharedPtr<FJsonValue>>* Props = nullptr;
		if (Template.IsValid())
		{
			Template->TryGetArrayField(TEXT("props"), Props);
		}

		for (int32 I = 2; I < Field.Num(); ++I)
		{
			const TSharedPtr<FJsonObject> Prop = FindProp(Props, Field[I]);
			if (!Prop.IsValid())
			{
				return Issue(TEXT("unknown field"));
			}

			const FString DataType = Str(Prop, TEXT("data_type"));
			if (DataType == TEXT("dictionary"))
			{
				// The next segment names an entry by its key, the one after it a property of the entry.
				if (I + 2 >= Field.Num())
				{
					return Issue(TEXT("unsupported field"));
				}
				Props = nullptr;
				Prop->TryGetArrayField(TEXT("props"), Props);
				++I;
				continue;
			}

			if (I != Field.Num() - 1)
			{
				return Issue(IsScalar(DataType) ? TEXT("unknown field") : TEXT("unsupported field"));
			}

			const FString SubType = Str(Prop, TEXT("sub_type"));
			const FString RefType = Str(Prop, TEXT("ref_data_type"));
			if (SubType == TEXT("list-reference") && !RefType.IsEmpty())
			{
				return FFieldType{RefType, true, FString()};
			}
			if (SubType.IsEmpty() && IsScalar(DataType))
			{
				return FFieldType{DataType, false, FString()};
			}
			return Issue(TEXT("unsupported field"));
		}
		return Issue(TEXT("unsupported field"));
	}

	bool Read(const TSharedPtr<FJsonObject>& Entity, const TArray<FString>& Field,
		TSharedPtr<FJsonValue>& OutValue, FString& OutError)
	{
		TSharedPtr<FJsonValue> Current = MakeShared<FJsonValueObject>(Entity);
		for (int32 I = 0; I < Field.Num(); ++I)
		{
			const TArray<TSharedPtr<FJsonValue>>* Entries = nullptr;
			if (Current.IsValid() && Current->TryGetArray(Entries))
			{
				// A dictionary: name the entry by its key.
				TSharedPtr<FJsonValue> Found;
				for (const TSharedPtr<FJsonValue>& Entry : *Entries)
				{
					const TSharedPtr<FJsonObject>* Object = nullptr;
					if (Entry.IsValid() && Entry->TryGetObject(Object) && Str(*Object, TEXT("key")) == Field[I])
					{
						Found = (*Object)->TryGetField(TEXT("value"));
						break;
					}
				}
				if (!Found.IsValid())
				{
					OutError = FString::Printf(TEXT("no entry %s"), *Field[I]);
					return false;
				}
				Current = Found;
				continue;
			}

			const TSharedPtr<FJsonObject>* Object = nullptr;
			TSharedPtr<FJsonValue> Next;
			if (Current.IsValid() && Current->TryGetObject(Object) && (*Object).IsValid())
			{
				Next = (*Object)->TryGetField(Field[I]);
			}
			if (!Next.IsValid())
			{
				TArray<FString> Prefix(Field.GetData(), I + 1);
				OutError = TEXT("no field ") + FString::Join(Prefix, TEXT("."));
				return false;
			}
			Current = Next;
		}
		OutValue = Current;
		return true;
	}
}
