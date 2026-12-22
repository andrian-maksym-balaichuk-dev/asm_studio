#include <asmstudio/support/Diagnostic.h>

#include <gtest/gtest.h>

#include <string>

using namespace asmstudio;

// ---------------------------------------------------------------------------
// Basic bag state
// ---------------------------------------------------------------------------

TEST(DiagnosticBag, StartsEmpty)
{
	// Given
	DiagnosticBag bag;

	// Then
	EXPECT_TRUE(bag.Empty());
	EXPECT_FALSE(bag.HasErrors());
	EXPECT_TRUE(bag.All().empty());
}

TEST(DiagnosticBag, EmitNote)
{
	DiagnosticBag bag;
	bag.Emit(Severity::Note, "just a note");
	EXPECT_FALSE(bag.Empty());
	EXPECT_FALSE(bag.HasErrors());
	EXPECT_EQ(bag.All().size(), 1U);
	EXPECT_EQ(bag.All()[0].message, "just a note");
	EXPECT_EQ(bag.All()[0].severity, Severity::Note);
}

TEST(DiagnosticBag, EmitWarning)
{
	DiagnosticBag bag;
	bag.Emit(Severity::Warning, "watch out");
	EXPECT_FALSE(bag.HasErrors());
	EXPECT_EQ(bag.All()[0].severity, Severity::Warning);
}

TEST(DiagnosticBag, EmitErrorSetsHasErrors)
{
	DiagnosticBag bag;
	bag.Emit(Severity::Error, "something went wrong");
	EXPECT_TRUE(bag.HasErrors());
}

TEST(DiagnosticBag, EmitFatalSetsHasErrors)
{
	DiagnosticBag bag;
	bag.Emit(Severity::Fatal, "unrecoverable");
	EXPECT_TRUE(bag.HasErrors());
}

TEST(DiagnosticBag, MultipleEntries)
{
	// Given
	DiagnosticBag bag;

	// When
	bag.Emit(Severity::Note, "first");
	bag.Emit(Severity::Warning, "second");
	bag.Emit(Severity::Error, "third");

	// Then
	EXPECT_EQ(bag.All().size(), 3U);
	EXPECT_TRUE(bag.HasErrors());
}

TEST(DiagnosticBag, ClearResetsState)
{
	DiagnosticBag bag;
	bag.Emit(Severity::Error, "oops");
	bag.Clear();
	EXPECT_TRUE(bag.Empty());
	EXPECT_FALSE(bag.HasErrors());
}

TEST(DiagnosticBag, PrintOutputContainsMessage)
{
	// Given
	DiagnosticBag bag;
	bag.Emit(Severity::Error, "bad operand");

	// When
	const std::string text{ bag.ToString() };

	// Then
	EXPECT_NE(text.find("bad operand"), std::string::npos);
	EXPECT_NE(text.find("error"), std::string::npos);
}

TEST(DiagnosticBag, PrintIncludesLineColWhenSet)
{
	DiagnosticBag bag;
	bag.Emit(Severity::Warning, "missing newline", SourceRange{ .line = 10, .col = 5, .length = 1 });
	const std::string text{ bag.ToString() };
	EXPECT_NE(text.find("10"), std::string::npos);
	EXPECT_NE(text.find('5'), std::string::npos);
}
