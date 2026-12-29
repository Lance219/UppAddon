#include "CoreExtTest.h"

#include <Core/Core.h>
#include <CoreExt/CoreExt.h>

TEST(CoreExt, Tribool)
{
	EXPECT_TRUE(Upp::IsNull(lz::tribool::Null));
	EXPECT_FALSE(Upp::IsNull(lz::tribool::True));
	EXPECT_FALSE(Upp::IsNull(lz::tribool::False));
	EXPECT_EQ(lz::AsString(lz::tribool::True), "True");
	EXPECT_EQ(lz::AsString(lz::tribool::False), "False");
	EXPECT_EQ(lz::AsString(lz::tribool::Null), "Null");
}

TEST(CoreExt, StrLiteral)
{
	using lz::operator""_z;
	constexpr lz::StrLiteral s = "hello"_z;
	EXPECT_STREQ(s.get(), "hello");
	EXPECT_STREQ(static_cast<const char*>(s), "hello");
}

TEST(CoreExt, IntOfSizeAndTrimIntegral)
{
	EXPECT_EQ(sizeof(lz::IntOfSize<1>), 1u);
	EXPECT_EQ(sizeof(lz::IntOfSize<2>), 2u);
	EXPECT_EQ(sizeof(lz::IntOfSize<4>), 4u);
	EXPECT_EQ(sizeof(lz::IntOfSize<8>), 8u);
	EXPECT_EQ(sizeof(lz::UIntOfSize<8>), 8u);
	static_assert(std::is_same_v<lz::TrimIntegral<bool>, bool>);
	if constexpr (sizeof(int) == sizeof(long)) {
		EXPECT_TRUE((std::is_same_v<lz::TrimIntegral<int>, lz::TrimIntegral<long>>));
	} else if constexpr (sizeof(long) == sizeof(long long)) {
		EXPECT_TRUE((std::is_same_v<lz::TrimIntegral<long>, lz::TrimIntegral<long long>>));
	}
}

TEST(CoreExt, TaggedPtr)
{
	alignas(8) int val = 42;
	lz::TaggedPtr<int> tp(&val, 2);
	EXPECT_EQ(tp.Ptr(), &val);
	EXPECT_EQ(tp.Tag(), 2u);
	tp.SetTag(3);
	EXPECT_EQ(tp.Ptr(), &val);
	EXPECT_EQ(tp.Tag(), 3u);
	EXPECT_EQ(*tp.Ptr(), 42);
}

TEST(CoreExt, UpcCheckDigit)
{
	// EAN-13: 400638133393 -> 1; UPC-A: 03600029145 -> 2; EAN-8: 9638507 -> 4
	EXPECT_EQ(lz::UpcCheckDigit("400638133393"), '1');
	EXPECT_EQ(lz::UpcCheckDigit("03600029145"), '2');
	EXPECT_EQ(lz::UpcCheckDigit("9638507"), '4');
	EXPECT_EQ(lz::UpcCheckDigit(""), '\0');
	EXPECT_EQ(lz::UpcCheckDigit(static_cast<const char*>(nullptr)), '\0');
	EXPECT_EQ(lz::UpcCheckDigit("1234a"), '\0');
}
