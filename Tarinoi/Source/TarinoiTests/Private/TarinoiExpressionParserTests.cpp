// Copyright (c) 2026 Tarinoi Works Oy. MIT licensed; see LICENSE.md.

// The expression grammar ("Writing your own integration" §5.1) and the line segmentation of §5.6.
// Trees are compared as text: ToString parenthesises every binary operator, so precedence shows.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Expressions/TarinoiExpression.h"

namespace TarinoiExpressionParserTests
{
	FString Tree(const TCHAR* Expr)
	{
		const FTarinoiParseResult Result = TarinoiExpressionParser::Parse(Expr);
		return Result.IsOk() ? Result.Ast->ToString() : FString(TEXT("<error: ")) + Result.Error + TEXT(">");
	}

	FString ErrorOf(const TCHAR* Expr)
	{
		return TarinoiExpressionParser::Parse(Expr).Error;
	}
}

BEGIN_DEFINE_SPEC(FTarinoiExpressionParserSpec, "Tarinoi.Expressions.Parser",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FTarinoiExpressionParserSpec)

void FTarinoiExpressionParserSpec::Define()
{
	using namespace TarinoiExpressionParserTests;

	It("refuses an empty expression", [this]()
	{
		for (const TCHAR* Expr : {TEXT(""), TEXT("   "), TEXT("\t\n")})
		{
			TestEqualSensitive(Expr, ErrorOf(Expr), FString(TEXT("empty expression")));
		}
	});

	It("parses literals", [this]()
	{
		TestEqualSensitive("true", Tree(TEXT("true")), FString(TEXT("true")));
		TestEqualSensitive("null", Tree(TEXT("null")), FString(TEXT("null")));
		TestEqualSensitive("number", Tree(TEXT("1.5")), FString(TEXT("1.5")));
		TestEqualSensitive("negative number", Tree(TEXT("-1")), FString(TEXT("-1")));
		TestEqualSensitive("negation", Tree(TEXT("- 1")), FString(TEXT("-1")));
		const FTarinoiParseResult Spaced = TarinoiExpressionParser::Parse(TEXT("- 1"));
		TestTrue("with a space it is a negation", Spaced.Ast->Kind == ETarinoiExprKind::Unary);
		TestEqualSensitive("single quotes", TarinoiExpressionParser::Parse(TEXT("'it\\'s'")).Ast->Value.StringValue, FString(TEXT("it's")));
		TestEqualSensitive("double quotes", TarinoiExpressionParser::Parse(TEXT("\"a || b, c\"")).Ast->Value.StringValue, FString(TEXT("a || b, c")));
		TestEqualSensitive("unterminated", ErrorOf(TEXT("'abc")), FString(TEXT("unterminated string")));
	});

	It("parses references of any length, and cards by document id", [this]()
	{
		const FTarinoiParseResult Field = TarinoiExpressionParser::Parse(TEXT("Ent.character.npcs.ferryman.payload.data.stats.strong.score"));
		TestEqual("segments", Field.Ast->Segments.Num(), 9);
		const FTarinoiParseResult Card = TarinoiExpressionParser::Parse(TEXT("Card.DwlD3-K_OeTgSg7UZ8X4I"));
		TestEqualSensitive("card id keeps its dash", Card.Ast->Segments[1], FString(TEXT("DwlD3-K_OeTgSg7UZ8X4I")));
		TestTrue("incomplete", ErrorOf(TEXT("Var.p.")).Contains(TEXT("incomplete reference")));
		TestTrue("wildcard", ErrorOf(TEXT("Ent.boss.$name.x")).Contains(TEXT("incomplete reference")));
	});

	It("parses calls whose arguments are expressions", [this]()
	{
		TestEqualSensitive("nested", Tree(TEXT("Fn.a.f(Var.c.d + 1, 'x', Fn.a.g(true))")),
			FString(TEXT("Fn.a.f((Var.c.d + 1), \"x\", Fn.a.g(true))")));
		TestTrue("only Fn calls", ErrorOf(TEXT("Var.a.b()")).Contains(TEXT("not a function")));
		TestTrue("unclosed", ErrorOf(TEXT("Fn.a.f(1")).Contains(TEXT("unclosed call")));
		TestTrue("missing comma", ErrorOf(TEXT("Fn.a.f(1 2)")).Contains(TEXT("unexpected")));
		TestTrue("is a call", TarinoiExpressionParser::IsCall(TarinoiExpressionParser::Parse(TEXT("Fn.a.f(1)")).Ast));
		TestFalse("not a single call", TarinoiExpressionParser::IsCall(TarinoiExpressionParser::Parse(TEXT("Fn.a.f(1) && true")).Ast));
	});

	It("binds operators by precedence, left to right", [this]()
	{
		TestEqualSensitive("* over +", Tree(TEXT("1 + 2 * 3")), FString(TEXT("(1 + (2 * 3))")));
		TestEqualSensitive("left-assoc", Tree(TEXT("1 - 2 - 3")), FString(TEXT("((1 - 2) - 3)")));
		TestEqualSensitive("?? with ||", Tree(TEXT("a.b ?? c.d || e.f")), FString(TEXT("((a.b ?? c.d) || e.f)")));
		TestEqualSensitive("&& over ||", Tree(TEXT("true || false && true")), FString(TEXT("(true || (false && true))")));
		TestEqualSensitive("ladder", Tree(TEXT("Var.g.t + 2 >= 4 == true && x.y")),
			FString(TEXT("((((Var.g.t + 2) >= 4) == true) && x.y)")));
		TestEqualSensitive("two-char ops", Tree(TEXT("1 <= 2 != 3 >= 4")), FString(TEXT("((1 <= 2) != (3 >= 4))")));
		TestEqualSensitive("unary tightest", Tree(TEXT("!a.b && c.d")), FString(TEXT("(!a.b && c.d)")));
		TestEqualSensitive("minus minus", Tree(TEXT("-Var.g.t - -1")), FString(TEXT("(-Var.g.t - -1)")));
		TestEqualSensitive("groups", Tree(TEXT("a.b && !(c.d || e.f)")), FString(TEXT("(a.b && !(c.d || e.f))")));
		TestEqualSensitive("spacing", Tree(TEXT(" Fn.a.f( 1 , 2 )  &&  ! x.y ")), Tree(TEXT("Fn.a.f(1,2)&&!x.y")));
	});

	It("reports syntax errors", [this]()
	{
		TestTrue("trailing", ErrorOf(TEXT("true true")).Contains(TEXT("unexpected")));
		TestTrue("unclosed group", ErrorOf(TEXT("(true")).Contains(TEXT("unclosed '('")));
		TestTrue("missing operand", ErrorOf(TEXT("1 +")).Contains(TEXT("expected a value")));
		TestTrue("stray character", ErrorOf(TEXT("a.b # c")).Contains(TEXT("unexpected character")));
	});

	It("splits a line into text and values", [this]()
	{
		const TArray<FTarinoiLineSegment> Plain = TarinoiExpressionParser::ParseLine(TEXT("Hello."));
		TestEqual("one text segment", Plain.Num(), 1);
		TestFalse("no values", TarinoiExpressionParser::HasInterpolation(TEXT("Hello.")));

		const TArray<FTarinoiLineSegment> Segs = TarinoiExpressionParser::ParseLine(TEXT("Hi {{ Var.p.name }}!"));
		TestEqual("three segments", Segs.Num(), 3);
		TestEqualSensitive("text", Segs[0].Text, FString(TEXT("Hi ")));
		TestEqualSensitive("source", Segs[1].Text, FString(TEXT("{{ Var.p.name }}")));
		TestEqualSensitive("value", Segs[1].Expression->ToString(), FString(TEXT("Var.p.name")));
		TestEqualSensitive("tail", Segs[2].Text, FString(TEXT("!")));
	});

	It("treats \\{{ as text, closes at the first }}, and reports an unclosed {{", [this]()
	{
		const TArray<FTarinoiLineSegment> Escaped = TarinoiExpressionParser::ParseLine(TEXT("\\{{ not a value }}"));
		TestEqual("one segment", Escaped.Num(), 1);
		TestEqualSensitive("escaped", Escaped[0].Text, FString(TEXT("{{ not a value }}")));

		const TArray<FTarinoiLineSegment> InString = TarinoiExpressionParser::ParseLine(TEXT("{{ 'a}}b' }}"));
		TestEqualSensitive("closes early", InString[0].Text, FString(TEXT("{{ 'a}}")));
		TestEqualSensitive("so the string is unterminated", InString[0].Error, FString(TEXT("unterminated string")));

		const TArray<FTarinoiLineSegment> Unclosed = TarinoiExpressionParser::ParseLine(TEXT("a {{ Var.p.x and {{ Var.p.y }}"));
		TestEqualSensitive("unclosed source", Unclosed[1].Text, FString(TEXT("{{ Var.p.x and ")));
		TestEqualSensitive("unclosed error", Unclosed[1].Error, FString(TEXT("unclosed {{")));
		TestEqualSensitive("the later one parses", Unclosed[2].Expression->ToString(), FString(TEXT("Var.p.y")));
	});
}

#endif
