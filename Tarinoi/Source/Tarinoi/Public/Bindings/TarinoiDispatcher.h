// Copyright (c) 2026 Tarinoi Works Oy. MIT licensed; see LICENSE.md.

#pragma once

#include "Bindings/TarinoiValue.h"
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Expressions/TarinoiExpression.h"
#include "TarinoiTypes.h"
#include "UObject/WeakObjectPtr.h"

class UTarinoiBindings;

/** Authored option lists, keyed "collectionName/listIdentifier" as Ls.* expressions name them. */
using FTarinoiLists = TTarinoiMap<TArray<TSharedPtr<FJsonObject>>>;

/** An entity and its template, for Ent.* references. */
struct FTarinoiEntityEntry
{
	/** The entity document: { "identifier", "payload" }. */
	TSharedPtr<FJsonObject> Document;

	/** The entity template's payload. */
	TSharedPtr<FJsonObject> Template;
};

/** Entities keyed "template/group/identifier". */
using FTarinoiEntities = TTarinoiMap<FTarinoiEntityEntry>;

/**
 * Evaluates authored expressions against the game's bindings: conditions, output selectors,
 * function-call fields, and the values in a line's {{ … }}.
 *
 * The evaluation rules are "Writing your own integration" §5.1 and §5.6:
 * - Numbers are floating point; / and % by zero are errors; % takes the sign of the dividend.
 *   + adds numbers or joins two strings. Nothing converts between types.
 * - && and || short-circuit. a || b is a when it is truthy, else b; a ?? b is b only when a is
 *   null. In a line both also fall back when a can't be resolved.
 * - Nothing fails hard. An error is an authoring mistake: it is logged once per expression and
 *   the dialogue carries on — a condition is false, a call is skipped, a line's value renders
 *   empty.
 *
 * Function arguments: a bare Var.* reference passes as a variable reference, so the function can
 * write through it; Card.CurrentContextCard passes the card being evaluated (JSON);
 * Card.<document id> passes the id; anything else passes as its value.
 */
class TARINOI_API FTarinoiDispatcher
{
public:
	explicit FTarinoiDispatcher(UTarinoiBindings* InBindings);

	/** Replaces the list data behind Ls.*. Called after configuration and after every sync. */
	void SetLists(const FTarinoiLists& InLists) { Lists = InLists; }

	/** Declared variable types, "collection.name" -> data type, so unset variables read "", 0 or false. */
	void SetVariableTypes(const TTarinoiMap<FString>& InTypes) { VariableTypes = InTypes; }

	/** Declared function effects, "collection.name" -> effect. A line calls only pure functions. */
	void SetFunctionEffects(const TTarinoiMap<FString>& InEffects) { FunctionEffects = InEffects; }

	/** Entities for Ent.*, keyed "template/group/identifier". */
	void SetEntities(const FTarinoiEntities& InEntities) { Entities = InEntities; }

	/** Sets the card being evaluated: what Card.CurrentContextCard names. */
	void SetContextCard(const TSharedPtr<FJsonObject>& Card, const FString& CardId = FString())
	{
		ContextCard = Card.IsValid() ? Card : MakeShared<FJsonObject>();
		ContextCardId = CardId;
	}

	/** The document id of the card being evaluated. */
	const FString& GetContextCardId() const { return ContextCardId; }

	/**
	 * Evaluates a condition. Empty is true. A condition that fails to parse or to evaluate, or that
	 * isn't true or false, is logged once and is false.
	 */
	bool EvalCondition(const FString& Expression);

	/** Evaluates a single function call. None when it can't be made (logged once). */
	FTarinoiValue EvalCall(const FString& Expression);

	/** Evaluates any expression and returns its value; None when it fails. */
	FTarinoiValue EvalValue(const FString& Expression);

	/**
	 * Evaluates an output selector (§5.5). A single call gives the call's result; any other
	 * expression is a condition, so true or false. None when it can't be evaluated, or when a
	 * condition isn't true or false (logged once).
	 */
	FTarinoiValue EvalSelector(const FString& Expression);

	/**
	 * Whether every function an expression calls is bound: whether an output selector can route
	 * at all. Text that doesn't parse counts as bound, so that evaluating it reports the error.
	 */
	bool SelectorBound(const FString& Expression);

	/** Whether a call names a function that is bound and exists, without calling it. */
	bool HasCall(const FString& Expression);

	/**
	 * Whether the whole string is one Fn.* call: what makes a card data value a side effect
	 * (§5.4). Never logs; a line that merely mentions Fn. is text.
	 */
	bool IsCallExpression(const FString& Expression);

	/**
	 * Renders a line's {{ … }} values (§5.6). A value with a syntax error shows as written; one
	 * that resolves to nothing renders empty. Each problem is logged once.
	 */
	FString RenderLine(const FString& Line);

	/** How a value renders in a line: numbers in their shortest round-trip form, booleans as true/false. */
	static FString ToText(const FTarinoiValue& Value);

	/** The shortest decimal that reads back as the same number, "." for the point, no ".0". */
	static FString FormatNumber(double Number);

private:
	const FTarinoiParseResult& Parsed(const FString& Expression);
	FTarinoiExprPtr Ast(const FString& Expression);
	void Report(const FString& Key, const FString& Message);

	bool Eval(const FTarinoiExpr& Node, bool bLine, FTarinoiValue& Out, FString& Error);
	bool CallsBound(const FTarinoiExpr& Node) const;
	bool Unary(const FTarinoiExpr& Node, bool bLine, FTarinoiValue& Out, FString& Error);
	bool Binary(const FTarinoiExpr& Node, bool bLine, FTarinoiValue& Out, FString& Error);
	bool ReadRef(const FTarinoiExpr& Node, bool bLine, FTarinoiValue& Out, FString& Error);
	bool VariableRef(const FTarinoiExpr& Node, FTarinoiValue& Out, FString& Error);
	bool CardValue(const FTarinoiExpr& Node, FTarinoiValue& Out, FString& Error);
	bool Call(const FTarinoiExpr& Node, bool bLine, FTarinoiValue& Out, FString& Error);
	bool ListOption(const FString& Collection, const FString& List, const FString& Key, FTarinoiValue& Out, FString& Error);
	const FTarinoiEntityEntry* Entity(const FTarinoiExpr& Node, FString& Error) const;
	bool EntityValue(const FTarinoiExpr& Node, FTarinoiValue& Out, FString& Error);
	bool EntityField(const FTarinoiExpr& Node, FTarinoiValue& Out, FString& Error);

	TWeakObjectPtr<UTarinoiBindings> Bindings;
	TTarinoiMap<FTarinoiParseResult> Cache;
	TTarinoiMap<TArray<FTarinoiLineSegment>> LineCache;
	TSet<FString> Reported;
	FTarinoiLists Lists;
	TTarinoiMap<FString> VariableTypes;
	TTarinoiMap<FString> FunctionEffects;
	FTarinoiEntities Entities;
	TSharedPtr<FJsonObject> ContextCard;
	FString ContextCardId;
};
