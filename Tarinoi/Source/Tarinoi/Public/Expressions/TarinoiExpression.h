// Copyright (c) 2026 Tarinoi Works Oy. MIT licensed; see LICENSE.md.

#pragma once

#include "Bindings/TarinoiValue.h"
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"

/** What an expression node is. */
enum class ETarinoiExprKind : uint8
{
	/** true, false, null, a number or a string. */
	Literal,
	/** Var.group.name, Ls.group.list.key, Ent.template.group.entity[.field path], Card.<name or id> */
	Ref,
	/** Fn.collection.Name(args) */
	Call,
	/** ! or - */
	Unary,
	/** * / % + - < <= > >= == != && || ?? */
	Binary,
};

/**
 * A node of a parsed Tarinoi expression. One tagged struct rather than a class hierarchy: the
 * grammar is small and fixed, and evaluation is a single switch on Kind.
 */
struct TARINOI_API FTarinoiExpr
{
	ETarinoiExprKind Kind = ETarinoiExprKind::Literal;

	/** For Literal: Bool, Number, String, or None for null. */
	FTarinoiValue Value;

	/** For Ref, the reference as written; for Call, Fn.collection.Name. */
	FString Path;

	/**
	 * For Ref, the dot-separated segments. A card reference has two, Card and the name or
	 * document id, which may contain "-".
	 */
	TArray<FString> Segments;

	/** For Call. */
	FString Collection;
	FString Name;

	/** For Unary and Binary. */
	FString Op;

	/** A call's arguments, a unary operand, or a binary operator's left and right. */
	TArray<TSharedRef<const FTarinoiExpr>> Children;

	/** The expression written back out, every binary operator parenthesised: for logs and tests. */
	FString ToString() const;
};

using FTarinoiExprPtr = TSharedPtr<const FTarinoiExpr>;

/** The outcome of parsing: a tree, or the first error. */
struct TARINOI_API FTarinoiParseResult
{
	FTarinoiExprPtr Ast;
	FString Error;

	bool IsOk() const { return Error.IsEmpty(); }
};

/** A piece of a line: literal text, or a {{ … }} value. */
struct TARINOI_API FTarinoiLineSegment
{
	/** True for a {{ … }} value, false for literal text. */
	bool bIsValue = false;

	/** Text with \{{ escapes resolved; for a value, the interpolation as written, braces included. */
	FString Text;

	/** The parsed value, when there is no Error. */
	FTarinoiExprPtr Expression;

	/** The syntax error in a value, or empty. */
	FString Error;
};

/**
 * Parses Tarinoi expressions: conditions, output selectors, function-call fields, and the values
 * inside a line's {{ … }}. One grammar serves them all ("Writing your own integration" §5.1):
 *
 *   expression := unary ( binary-operator unary )*     by precedence, left-associative
 *   unary      := ( "!" | "-" ) unary | primary
 *   primary    := literal | reference | reference "(" [ expression ( "," expression )* ] ")"
 *               | "(" expression ")"
 *   reference  := segment ( "." segment )*             segment: [A-Za-z0-9_$]+
 *               | "Card." document-id                  the id may contain "-"
 *   literal    := "text" | 'text' | number | true | false | null     -1 is a number
 *
 * Precedence, loosest first: || ??, &&, == !=, < <= > >=, + -, * / %.
 *
 * Nothing here logs: the first error comes back as text, and the caller decides how, and how
 * often, to report it.
 */
namespace TarinoiExpressionParser
{
	/** Parses an expression. An empty one is an error. */
	TARINOI_API FTarinoiParseResult Parse(const FString& Expression);

	/** Whether a node is a single call: what a function-call field or an output selector must be. */
	TARINOI_API bool IsCall(const FTarinoiExprPtr& Node);

	/**
	 * Splits a line into text and {{ … }} values (§5.6). \{{ is a literal {{. The first }} closes
	 * a value, even inside a quoted string; a {{ before it means the earlier one was never closed.
	 */
	TARINOI_API TArray<FTarinoiLineSegment> ParseLine(const FString& Line);

	/** Whether a line has any {{ … }} value, escaped ones aside. */
	TARINOI_API bool HasInterpolation(const FString& Line);
}

/**
 * Entity field references: Ent.{template}.{group}.{entity}.{field path} (§5.7).
 *
 * The field path spells the stored entity document — payload.data.rank, payload.label — except
 * that a dictionary field, stored as a list of { key, value } entries, names an entry by its key:
 * payload.data.stats.strong.score. Only scalars are reachable: a plain string, number or boolean
 * template field, a list-reference field (which reads as its option's value), and the built-ins.
 */
namespace TarinoiEntityFields
{
	/** Segments in a reference to the entity itself: Ent.template.group.entity. */
	constexpr int32 EntitySegments = 4;

	/** What a field path reads as, or why it reads as nothing. */
	struct FFieldType
	{
		FString DataType;
		bool bListRef = false;
		/** "unknown field" or "unsupported field", or empty. */
		FString Issue;
	};

	/** What a field path reads as on entities of a template (the template's payload). */
	TARINOI_API FFieldType Type(const TSharedPtr<FJsonObject>& Template, const TArray<FString>& Field);

	/**
	 * Reads a field from an entity document ({ identifier, payload }). False, with the reason, when
	 * the path names nothing on this entity — a dictionary key it does not have, say.
	 */
	TARINOI_API bool Read(const TSharedPtr<FJsonObject>& Entity, const TArray<FString>& Field,
		TSharedPtr<FJsonValue>& OutValue, FString& OutError);
}
