// Copyright (c) 2026 Tarinoi Works Oy. MIT licensed; see LICENSE.md.

// Evaluation (§5.1), line values (§5.6) and entity fields (§5.7). Cases follow
// evaluateExpression.spec.js, evaluateInterpolation.spec.js and entityFields.spec.js in the Tarinoi
// app, and the worked examples in §5.6.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Bindings/TarinoiDispatcher.h"
#include "TarinoiExpressionTestBindings.h"
#include "TarinoiJson.h"
#include "TarinoiTestBindings.h"
#include "UObject/StrongObjectPtr.h"

namespace TarinoiExpressionTests
{
	const TCHAR* Template = TEXT(R"({ "props": [
		{ "name": "rank", "data_type": "number" },
		{ "name": "title", "data_type": "string" },
		{ "name": "brave", "data_type": "boolean" },
		{ "name": "faction", "data_type": "string", "sub_type": "list-reference", "ref_data_type": "string" },
		{ "name": "mood", "data_type": "string", "sub_type": "variable-reference", "ref_data_type": "number" },
		{ "name": "aliases", "data_type": "array", "props": [] },
		{ "name": "stats", "data_type": "dictionary", "props": [ { "name": "score", "data_type": "number" } ] }
	] })");

	const TCHAR* Ferryman = TEXT(R"({ "identifier": "ferryman", "payload": {
		"label": "The Ferryman", "is_player_character": false,
		"data": { "rank": 3, "title": "", "faction": "Ls.global.factions.guild",
		          "stats": [ { "key": "strong", "value": { "score": 7 } } ] } } })");

	TArray<FString> Split(const TCHAR* Path)
	{
		TArray<FString> Out;
		FString(Path).ParseIntoArray(Out, TEXT("."), false);
		return Out;
	}
}

BEGIN_DEFINE_SPEC(FTarinoiExpressionSpec, "Tarinoi.Expressions.Evaluation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TStrongObjectPtr<UTarinoiBindings> Bindings;
	TStrongObjectPtr<UTarinoiExprTestFunctions> Fn;
	TStrongObjectPtr<UTarinoiMapVariables> G;
	TStrongObjectPtr<UTarinoiMapVariables> P;
	TUniquePtr<FTarinoiDispatcher> D;

	double Num(const TCHAR* Expr) { return D->EvalValue(Expr).NumberValue; }
	FString Str(const TCHAR* Expr) { return D->EvalValue(Expr).StringValue; }
	FString Line(const TCHAR* Text) { return D->RenderLine(Text); }
END_DEFINE_SPEC(FTarinoiExpressionSpec)

void FTarinoiExpressionSpec::Define()
{
	using namespace TarinoiExpressionTests;

	BeforeEach([this]()
	{
		Bindings.Reset(NewObject<UTarinoiBindings>());
		Fn.Reset(NewObject<UTarinoiExprTestFunctions>());
		G.Reset(NewObject<UTarinoiMapVariables>());
		P.Reset(NewObject<UTarinoiMapVariables>());
		Bindings->BindFunctions(TEXT("g"), Fn.Get());
		Bindings->BindVariables(TEXT("g"), G.Get());
		Bindings->BindVariables(TEXT("p"), P.Get());
		D = MakeUnique<FTarinoiDispatcher>(Bindings.Get());

		G->Values.Add(TEXT("trust"), FTarinoiValue::MakeNumber(3));
		G->Values.Add(TEXT("name"), FTarinoiValue::MakeString(TEXT("Ada")));
		G->Values.Add(TEXT("met"), FTarinoiValue::MakeBool(true));
		P->Values.Add(TEXT("name"), FTarinoiValue::MakeString(TEXT("Ada")));
		P->Values.Add(TEXT("level"), FTarinoiValue::MakeNumber(7));
		P->Values.Add(TEXT("brave"), FTarinoiValue::MakeBool(true));
		P->Values.Add(TEXT("title"), FTarinoiValue::MakeString(TEXT("")));

		TTarinoiMap<FString> Types;
		for (const TCHAR* Pair : {TEXT("g.trust=number"), TEXT("g.name=string"), TEXT("g.met=boolean"), TEXT("p.name=string"),
			TEXT("p.level=number"), TEXT("p.gold=number"), TEXT("p.brave=boolean"), TEXT("p.title=string"), TEXT("p.nickname=string")})
		{
			FString Key, Type;
			FString(Pair).Split(TEXT("="), &Key, &Type);
			Types.Add(Key, Type);
		}
		D->SetVariableTypes(Types);

		TTarinoiMap<FString> Effects;
		for (const TCHAR* Name : {TEXT("g.Check"), TEXT("g.Half"), TEXT("g.Greeting"), TEXT("g.Shout"), TEXT("g.Echo")})
		{
			Effects.Add(Name, TEXT("pure"));
		}
		Effects.Add(TEXT("g.Bump"), TEXT("mutation"));
		D->SetFunctionEffects(Effects);

		FTarinoiLists Lists;
		Lists.Add(TEXT("global/tiers"), {TarinoiJson::Parse(TEXT("{\"key\":\"top\",\"option_value\":\"gold\"}"))});
		Lists.Add(TEXT("global/factions"), {TarinoiJson::Parse(TEXT("{\"key\":\"guild\",\"option_value\":\"The Guild\"}"))});
		D->SetLists(Lists);

		FTarinoiEntities Entities;
		Entities.Add(TEXT("character/npcs/ferryman"), {TarinoiJson::Parse(Ferryman), TarinoiJson::Parse(Template)});
		D->SetEntities(Entities);
	});

	AfterEach([this]()
	{
		D.Reset();
		Fn.Reset();
		G.Reset();
		P.Reset();
		Bindings.Reset();
	});

	Describe("operators", [this]()
	{
		It("computes in floating point, by precedence", [this]()
		{
			TestEqual("precedence", Num(TEXT("Var.g.trust + 2 * 3")), 9.0);
			TestEqual("division", Num(TEXT("7 / 2")), 3.5);
			TestEqual("remainder sign", Num(TEXT("-7 % 3")), -1.0);
			TestEqual("fractional remainder", Num(TEXT("7.5 % 2")), 1.5);
			TestEqual("negations", Num(TEXT("-Var.g.trust - -1")), -2.0);
			TestEqual("left group", Num(TEXT("(1 - 2) - 3")), -4.0);
			TestEqual("right group", Num(TEXT("1 - (2 - 3)")), 2.0);
		});

		It("joins strings with +, and refuses to mix types", [this]()
		{
			TestEqualSensitive("join", Str(TEXT("'Sir ' + Var.g.name")), FString(TEXT("Sir Ada")));
			AddExpectedError(TEXT("same type"));
			AddExpectedError(TEXT("needs a number"));
			TestTrue("string + number", D->EvalValue(TEXT("'Level ' + Var.g.trust")).IsNone());
			TestTrue("bool + number", D->EvalValue(TEXT("Var.g.met + 1")).IsNone());
		});

		It("compares, without converting", [this]()
		{
			TestTrue("arith compare", D->EvalCondition(TEXT("Var.g.trust + 2 >= 4")));
			TestFalse("less", D->EvalCondition(TEXT("Var.g.trust < 3")));
			TestTrue("range", D->EvalCondition(TEXT("Var.g.trust <= 3 && Var.g.trust > 2.5")));
			TestTrue("strings", D->EvalCondition(TEXT("Var.g.name == 'Ada' && Var.g.name != 'Bob'")));
			TestTrue("bools", D->EvalCondition(TEXT("Var.g.met == (Var.g.trust > 1)")));
			AddExpectedError(TEXT("same type"));
			AddExpectedError(TEXT("needs a number"));
			TestFalse("number vs string", D->EvalCondition(TEXT("Var.g.trust == '3'")));
			TestFalse("string ordering", D->EvalCondition(TEXT("Var.g.name < 'B'")));
		});

		It("refuses division and remainder by zero", [this]()
		{
			AddExpectedError(TEXT("division by zero"), EAutomationExpectedErrorFlags::Contains, 2);
			TestTrue("divide", D->EvalValue(TEXT("1 / 0")).IsNone());
			TestTrue("remainder", D->EvalValue(TEXT("1 % 0")).IsNone());
		});

		It("short-circuits && and ||", [this]()
		{
			TestFalse("and", D->EvalCondition(TEXT("false && Fn.g.Check()")));
			TestTrue("or", D->EvalCondition(TEXT("Var.g.met || Fn.g.Check()")));
			TestEqual("nothing called", Fn->Calls.Num(), 0);
			TestTrue("reached", D->EvalCondition(TEXT("Var.g.met && Fn.g.Check()")));
			TestEqual("called once", Fn->Calls.Num(), 1);
		});

		It("falls back with || on a falsy value and with ?? on null", [this]()
		{
			TestEqualSensitive("||", Str(TEXT("'' || 'x'")), FString(TEXT("x")));
			TestEqual("?? keeps 0", Num(TEXT("0 ?? 1")), 0.0);
			TestEqualSensitive("?? on null", Str(TEXT("null ?? 'x'")), FString(TEXT("x")));
		});

		It("takes operators in call arguments", [this]()
		{
			TestTrue("half", D->EvalCondition(TEXT("Fn.g.Half(Var.g.trust + 1) == 2")));
		});

		It("fails a condition that is not a boolean", [this]()
		{
			AddExpectedError(TEXT("not true or false"));
			TestFalse("number", D->EvalCondition(TEXT("Var.g.trust + 1")));
		});

		It("treats only a whole call as a side effect", [this]()
		{
			TestTrue("call", D->IsCallExpression(TEXT("Fn.g.Bump()")));
			TestTrue("padded", D->IsCallExpression(TEXT(" Fn.g.Half(Var.g.trust - 1) ")));
			TestFalse("line", D->IsCallExpression(TEXT("Hello {{ Fn.g.Greeting() }}")));
			TestFalse("prose", D->IsCallExpression(TEXT("Fn.g.Bump() is great")));
			TestFalse("condition", D->IsCallExpression(TEXT("Fn.g.Bump() && true")));
		});
	});

	Describe("lines", [this]()
	{
		It("replaces references with values", [this]()
		{
			TestEqualSensitive("var", Line(TEXT("Hello, {{ Var.p.name }}.")), FString(TEXT("Hello, Ada.")));
			TestEqualSensitive("list", Line(TEXT("Tier: {{Ls.global.tiers.top}}")), FString(TEXT("Tier: gold")));
		});

		It("renders numbers, booleans and unset values", [this]()
		{
			TestEqualSensitive("types", Line(TEXT("{{ Var.p.level }}/{{ Var.p.gold }}/{{ Var.p.brave }}")), FString(TEXT("7/0/true")));
			TestEqualSensitive("unset text", Line(TEXT("[{{ Var.p.nickname }}]")), FString(TEXT("[]")));
			TestEqualSensitive("shortest round trip", Line(TEXT("{{ 7 / 2 }} {{ 0.1 + 0.2 }} {{ 1 / 3 }}")),
				FString(TEXT("3.5 0.30000000000000004 0.3333333333333333")));
		});

		It("falls back, past what it cannot resolve too", [this]()
		{
			TestEqualSensitive("|| on empty", Line(TEXT("{{ Var.p.title || 'stranger' }}")), FString(TEXT("stranger")));
			TestEqualSensitive("?? keeps empty", Line(TEXT("{{ Var.p.title ?? 'stranger' }}")), FString());
			TestEqualSensitive("|| on 0", Line(TEXT("{{ Var.p.gold || 'none' }}")), FString(TEXT("none")));
			TestEqualSensitive("?? keeps 0", Line(TEXT("{{ Var.p.gold ?? 'none' }}")), FString(TEXT("0")));
			TestEqualSensitive("unbound", Line(TEXT("{{ Var.nope.x || Var.p.name }}")), FString(TEXT("Ada")));
			TestEqualSensitive("unknown call", Line(TEXT("{{ Fn.g.unknown() ?? 'friend' }}")), FString(TEXT("friend")));
		});

		It("calls pure functions, and only those", [this]()
		{
			TestEqualSensitive("pure", Line(TEXT("{{ Fn.g.Greeting() }}, {{ Fn.g.Shout('hey') }}")), FString(TEXT("Well met, hey!")));
			TestEqualSensitive("refused, fallback", Line(TEXT("{{ Fn.g.Bump() ?? 'refused' }}")), FString(TEXT("refused")));
			AddExpectedError(TEXT("not declared pure"));
			TestEqualSensitive("refused", Line(TEXT("[{{ Fn.g.Bump() }}]")), FString(TEXT("[]")));
			TestEqual("never called for display", Fn->Calls.Num(), 0);
		});

		It("renders what does not resolve as empty, reporting it once", [this]()
		{
			AddExpectedError(TEXT("did not resolve"), EAutomationExpectedErrorFlags::Contains, 1);
			TestEqualSensitive("first", Line(TEXT("a{{ Fn.g.unknown() }}b")), FString(TEXT("ab")));
			TestEqualSensitive("again", Line(TEXT("a{{ Fn.g.unknown() }}b")), FString(TEXT("ab")));
		});

		It("matches the worked examples", [this]()
		{
			P->Values.Reset();
			P->Values.Add(TEXT("name"), FTarinoiValue::MakeString(TEXT("Ada")));
			TestEqualSensitive("1", Line(TEXT("Hi {{ Var.p.name }}!")), FString(TEXT("Hi Ada!")));
			TestEqualSensitive("2", Line(TEXT("{{ Var.p.gold }} gold")), FString(TEXT("0 gold")));
			TestEqualSensitive("3", Line(TEXT("{{ Var.p.gold || 'no' }} gold")), FString(TEXT("no gold")));
			TestEqualSensitive("4", Line(TEXT("{{ Var.p.gold ?? 'no' }} gold")), FString(TEXT("0 gold")));
			TestEqualSensitive("5", Line(TEXT("{{ Fn.x.f() ?? 'a stranger' }}")), FString(TEXT("a stranger")));
			AddExpectedError(TEXT("did not resolve"));
			AddExpectedError(TEXT("shown as written"));
			TestEqualSensitive("6", Line(TEXT("{{ Fn.x.f() }}.")), FString(TEXT(".")));
			TestEqualSensitive("7", Line(TEXT("\\{{ not a value }}")), FString(TEXT("{{ not a value }}")));
			TestEqualSensitive("8", Line(TEXT("{{ Var.p. }}")), FString(TEXT("{{ Var.p. }}")));
		});

		It("computes with operators, and keeps escapes", [this]()
		{
			TestEqualSensitive("ops", Line(TEXT("{{ Var.p.level * 2 }} gold, {{ 'Sir ' + Var.p.name }}")), FString(TEXT("14 gold, Sir Ada")));
			TestEqualSensitive("escape", Line(TEXT("\\{{ not this }} but {{ Var.p.name }}")), FString(TEXT("{{ not this }} but Ada")));
		});

		It("formats numbers invariantly and as short as they go", [this]()
		{
			TestEqualSensitive("whole", FTarinoiDispatcher::FormatNumber(7.0), FString(TEXT("7")));
			TestEqualSensitive("negative", FTarinoiDispatcher::FormatNumber(-2.5), FString(TEXT("-2.5")));
			TestEqualSensitive("negative zero", FTarinoiDispatcher::FormatNumber(-0.0), FString(TEXT("0")));
			TestEqualSensitive("big", FTarinoiDispatcher::FormatNumber(1234567.0), FString(TEXT("1234567")));
			TestEqualSensitive("ten", FTarinoiDispatcher::FormatNumber(10.0), FString(TEXT("10")));
			TestEqualSensitive("hundred", FTarinoiDispatcher::FormatNumber(100.0), FString(TEXT("100")));
			TestEqualSensitive("thousandth", FTarinoiDispatcher::FormatNumber(0.001), FString(TEXT("0.001")));
			TestEqualSensitive("a third", FTarinoiDispatcher::FormatNumber(1.0 / 3.0), FString(TEXT("0.3333333333333333")));
			TestEqualSensitive("tenths", FTarinoiDispatcher::FormatNumber(0.1 + 0.2), FString(TEXT("0.30000000000000004")));
			TestEqualSensitive("negative ten", FTarinoiDispatcher::FormatNumber(-10.0), FString(TEXT("-10")));
		});
	});

	Describe("entities", [this]()
	{
		It("shows an entity in a line as its label", [this]()
		{
			TestEqualSensitive("label", Line(TEXT("{{ Ent.character.npcs.ferryman }}")), FString(TEXT("The Ferryman")));
		});

		It("reads fields off the stored document, dictionary entries by key", [this]()
		{
			TestEqual("rank", Num(TEXT("Ent.character.npcs.ferryman.payload.data.rank")), 3.0);
			TestEqualSensitive("label", Str(TEXT("Ent.character.npcs.ferryman.payload.label")), FString(TEXT("The Ferryman")));
			TestEqualSensitive("identifier", Str(TEXT("Ent.character.npcs.ferryman.identifier")), FString(TEXT("ferryman")));
			TestEqual("dictionary", Num(TEXT("Ent.character.npcs.ferryman.payload.data.stats.strong.score")), 7.0);
			TestEqualSensitive("list reference", Str(TEXT("Ent.character.npcs.ferryman.payload.data.faction")), FString(TEXT("The Guild")));
		});

		It("treats unreachable fields as unresolved", [this]()
		{
			for (const TCHAR* Path : {TEXT("payload.data.aliases"), TEXT("payload.data.stats"), TEXT("payload.data.stats.weak.score"),
				TEXT("payload.data.mood"), TEXT("payload.data.rank.x"), TEXT("payload.data.nope"), TEXT("payload.avatar_refs"),
				TEXT("payload.data.brave")})
			{
				TestEqualSensitive(Path, Line(*FString::Printf(TEXT("{{ Ent.character.npcs.ferryman.%s ?? 'none' }}"), Path)), FString(TEXT("none")));
			}
		});

		It("passes a field's value to a function, and works in conditions", [this]()
		{
			TestTrue("condition", D->EvalCondition(TEXT("Ent.character.npcs.ferryman.payload.data.rank + 2 >= 5")));
			TestEqual("argument", D->EvalCall(TEXT("Fn.g.Echo(Ent.character.npcs.ferryman.payload.data.rank)")).NumberValue, 3.0);
			const FTarinoiValue Whole = D->EvalCall(TEXT("Fn.g.Echo(Ent.character.npcs.ferryman)"));
			TestEqualSensitive("entity", TarinoiJson::Str(Whole.JsonValue, TEXT("label")), FString(TEXT("The Ferryman")));
		});

		It("types fields against the template", [this]()
		{
			const TSharedPtr<FJsonObject> T = TarinoiJson::Parse(Template);
			TestEqualSensitive("number", TarinoiEntityFields::Type(T, Split(TEXT("payload.data.rank"))).DataType, FString(TEXT("number")));
			TestTrue("list ref", TarinoiEntityFields::Type(T, Split(TEXT("payload.data.faction"))).bListRef);
			TestEqualSensitive("any key", TarinoiEntityFields::Type(T, Split(TEXT("payload.data.stats.anything.score"))).DataType, FString(TEXT("number")));
			TestEqualSensitive("bad entry field", TarinoiEntityFields::Type(T, Split(TEXT("payload.data.stats.strong.nope"))).Issue, FString(TEXT("unknown field")));
			TestEqualSensitive("array", TarinoiEntityFields::Type(T, Split(TEXT("payload.data.aliases"))).Issue, FString(TEXT("unsupported field")));
			TestEqualSensitive("entry", TarinoiEntityFields::Type(T, Split(TEXT("payload.data.stats.strong"))).Issue, FString(TEXT("unsupported field")));
			TestEqualSensitive("data", TarinoiEntityFields::Type(T, Split(TEXT("payload.data"))).Issue, FString(TEXT("unknown field")));
		});
	});

	Describe("cards", [this]()
	{
		It("passes the context card, or another card's id, and never shows one", [this]()
		{
			TSharedPtr<FJsonObject> Card = MakeShared<FJsonObject>();
			D->SetContextCard(Card, TEXT("abc-123"));
			TestTrue("context", D->EvalCall(TEXT("Fn.g.Echo(Card.CurrentContextCard)")).JsonValue == Card);
			TestEqualSensitive("by id", D->EvalCall(TEXT("Fn.g.Echo(Card.DwlD3-K_OeTgSg7UZ8X4I)")).StringValue, FString(TEXT("DwlD3-K_OeTgSg7UZ8X4I")));
			AddExpectedError(TEXT("not a value to show"));
			TestEqualSensitive("line", Line(TEXT("[{{ Card.CurrentContextCard }}]")), FString(TEXT("[]")));
		});
	});
}

#endif
