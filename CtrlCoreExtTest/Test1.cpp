#include "Test1.h"

using namespace Upp;
using namespace lz;

namespace lz::pdf417 {
int LeftCW(int row, int rowcnt, int colcnt, int eclevel);
int RightCW(int row, int rowcnt, int colcnt, int eclevel);
}

struct TestPDF417 : PDF417 {
	using PDF417::ActualEC;
	using PDF417::ActualDataRectangleSize;
	using PDF417::MaximumCodeWordCount;
	using PDF417::codewords;
};

struct TestCode128 : Code128 {
	explicit TestCode128(const char* s) : Code128(s) {}
	using Code128::GetData;
};

TEST(CtrlCoreExt, BarcodeCode128OptimalEncodingAndLatin)
{
	// Pure digits should pick Code C (START_C = 105), shorter than Code A/B!
	TestCode128 digits("1234567890");
	ASSERT_FALSE(digits.GetData().IsEmpty());
	EXPECT_EQ(digits.GetData()[0], 105); // START_C
	EXPECT_EQ(digits.GetData().GetCount(), 8); // START_C + 5 digit pairs + check + STOP

	// Extended ASCII byte 0xFF must not trip ASSERT or overflow!
	const char ext[] = {'A', '\xFF', 'B', '\0'};
	TestCode128 latin(ext);
	EXPECT_FALSE(latin.GetData().IsEmpty());
}

TEST(CtrlCoreExt, BarcodeEANValidationAndTypes)
{
	EAN ean;
	EXPECT_EQ(ean.Type(), EAN::EAN13);
	ean.SetText("400638133393");
	EXPECT_FALSE(ean.IsEmpty());

	// UPCA rejects 12-digit input (max 11 payload digits + 1 check digit).
	EAN upca;
	upca.Type(EAN::UPCA);
	upca.SetText("123456789012");
	EXPECT_TRUE(upca.IsEmpty());
	upca.SetText("03600029145");
	EXPECT_FALSE(upca.IsEmpty());
	EXPECT_EQ(upca.Type(), EAN::UPCA);

	// Length parameter must be respected on non-null-terminated slice.
	EAN slice;
	slice.SetText("400638133393EXTRA", 12);
	EXPECT_FALSE(slice.IsEmpty());
}

TEST(CtrlCoreExt, BarcodeITFCheckSumAndInitializedBitfield)
{
	ITF itf("123456");
	// Default truncated bitfield must be initialized to false (wide width = 2).
	EXPECT_EQ(itf.WideBarWidth(), 2);
	itf.AddCheckSum();
	// Rendering after AddCheckSum must not read out-of-bounds stroke_map!
	EXPECT_FALSE(itf.IsEmpty());
	EXPECT_GT(itf.GetSize().cx, 10);
}

TEST(CtrlCoreExt, BarcodePDF417RowIndicatorsAndPunctuation)
{
	TestPDF417 code;
	code.FixedAspectRatio(3, 1);
	EXPECT_EQ(code.MaximumCodeWordCount(), 927);
	code.FixedRowColCount(3, 2).ErrorCorrectionLevel(8);
	code.codewords.SetCount(3);
	EXPECT_EQ(code.ActualEC(), 0);
	EXPECT_EQ(code.ActualDataRectangleSize(), Size(2, 3));
	code.codewords.SetCount(4);
	EXPECT_EQ(code.ActualEC(), -1);
	EXPECT_TRUE(IsNull(code.ActualDataRectangleSize()));

	// Verify >3 row indicator cycling (row % 3).
	EXPECT_EQ(pdf417::LeftCW(0, 6, 4, 2), 0 * 30 + (5 / 3));
	EXPECT_EQ(pdf417::LeftCW(3, 6, 4, 2), 1 * 30 + (5 / 3));
	EXPECT_EQ(pdf417::LeftCW(4, 6, 4, 2), 1 * 30 + (2 * 3 + 5 % 3));
	EXPECT_EQ(pdf417::LeftCW(5, 6, 4, 2), 1 * 30 + 3);
	EXPECT_EQ(pdf417::RightCW(3, 6, 4, 2), 1 * 30 + 3);
	EXPECT_EQ(pdf417::RightCW(4, 6, 4, 2), 1 * 30 + (5 / 3));
	EXPECT_EQ(pdf417::RightCW(5, 6, 4, 2), 1 * 30 + (2 * 3 + 5 % 3));

	// Punctuation including backtick, apostrophe, and exclamation must encode cleanly.
	PDF417 punc("Hello! `test' ;<>@[]_~?$");
	EXPECT_FALSE(punc.IsEmpty());

	// Null / empty text clears cleanly.
	punc.SetText("");
	EXPECT_TRUE(punc.IsEmpty());
	punc.SetText(nullptr);
	EXPECT_TRUE(punc.IsEmpty());

	// Invalid shaping throws Upp::Exc instead of raw const char*.
	EXPECT_THROW(punc.FixedColumnCount(0), Upp::Exc);
	EXPECT_THROW(punc.FixedRowCount(2), Upp::Exc);
}
