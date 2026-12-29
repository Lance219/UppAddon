#include <Core/Core.h>
#include <DataSet/DataSet.h>
#include <DataSet/sqlite.h>
#include <plugin/gtest/gtest.h>
#include "DataSetTest.h"

using namespace lz;
using namespace Upp;

void DataSetTest::SetUp()
{
	rs.AddField<char>("char")
		.AddField<bool>("bool")
		.AddField<bit>("bit")
		.AddField<int>("int")
		.AddField<unsigned>("unsigned")
		.AddField<double>("double")
		.AddField<float>("float")
		.AddField<uint16>("uint16")
		.AddField<int32>("int32")
		.AddField<uint64>("uint64")
		.AddField<String>("String")
		.AddField<Date>("Date")
		.AddField<Time>("Time")
		.PhysicalLayout();
}

TEST_F(DataSetTest, ReadWrite)
{
	EXPECT_EQ(0, rs.RecordCount());
	rs.Append();
	EXPECT_EQ(1, rs.RecordCount());
	EXPECT_EQ(0, rs.RecordNo());
	rs["char"] = 'A';
	EXPECT_EQ(rs["char"].Get<char>(), 'A');
	rs["bool"] = false;
	EXPECT_EQ(rs["bool"].Get<bool>(), false);
	rs["bool"] = true;
	EXPECT_EQ(rs["bool"].Get<bool>(), true);
	rs["bit"].Set(false);
	EXPECT_EQ(rs["bit"].Get<bit>(), false);
	rs["bit"] = true;
	EXPECT_EQ(rs["bit"].Get<bit>(), true);
	rs["int"] = -13579;
	EXPECT_EQ(rs["int"].Get<int>(), -13579);
	rs["unsigned"] = 7654321u;
	EXPECT_EQ(rs["unsigned"].Get<unsigned>(), 7654321u);
	rs["double"] = 3.1415926;
	EXPECT_DOUBLE_EQ(rs["double"].Get<double>(), 3.1415926);
	rs["float"] = 1.1712f;
	EXPECT_FLOAT_EQ(rs["float"].Get<float>(), 1.1712f);
	rs["uint16"] = 0xF37Eu;
	EXPECT_EQ(rs["uint16"].Get<unsigned short>(), 0xF37E);
	rs["int32"] = -31415629;
	EXPECT_EQ(rs["int32"].Get<int>(), -31415629);
	rs["uint64"] = 0xFEEF'107F'3E48'77EDULL;
	EXPECT_EQ(rs["uint64"].Get<unsigned long long>(), 0xFEEF'107F'3E48'77EDULL);
	rs["uint64"] = 183987365.4897;
	EXPECT_EQ(rs["uint64"].Get<unsigned long long>(), 183987365ULL);
	{
		String s;
		s << "1qweroiquwelasdfnz,mxvcnz;sdjg[oaiwesav;ksadl;gkaopsdg[p';dfskasd'f";
		rs["String"] = s;
		EXPECT_EQ(rs["String"].Get<String>(), s);
	}
	{
		Time t = GetSysTime();
		Date d = t;
		rs["Date"] = d;
		EXPECT_EQ(rs["date"].Get<Date>(), d);
		rs["time"] = t;
		EXPECT_EQ(rs["time"].Get<Time>(), t);
	}
}

TEST_F(DataSetTest, UnsignedConversionsAndNullDefaults)
{
	rs.Append();
	EXPECT_TRUE(IsNull(rs["Date"].Get<Date>()));
	EXPECT_TRUE(IsNull(rs["Time"].Get<Time>()));

	// High-bit uint32 must not sign-extend into negative int64/double/float.
	rs["unsigned"] = 3000000000u;
	int64 i64 = 0;
	double d = 0.0;
	rs["unsigned"].Get(i64);
	rs["unsigned"].Get(d);
	EXPECT_EQ(i64, 3000000000LL);
	EXPECT_DOUBLE_EQ(d, 3000000000.0);

	// Date to String conversion must work.
	rs["Date"] = Date(2026, 12, 28);
	EXPECT_FALSE(rs["Date"].ToString().IsEmpty());
}

TEST_F(DataSetTest, SetNull)
{
	rs.Append();
	EXPECT_EQ(rs["char"].IsNull(), true);
	rs["char"] = 'A';
	EXPECT_EQ(rs["char"].IsNull(), false);
	rs["char"].SetNull();
	EXPECT_EQ(rs["char"].IsNull(), true);
}

TEST_F(DataSetTest, Sort)
{
	rs.Append();
	rs["char"] = 'C';
	rs["unsigned"] = 700;
	rs["string"] = "Hell0";
	rs.Append();
	rs["char"] = 'B';
	rs["unsigned"] = 1700;
	rs["string"] = "World";
	rs.Append();
	rs["char"] = 'F';
	rs["unsigned"] = 900;
	rs["string"] = "DataSet";
	rs.Append();
	rs["char"] = 'Z';
	rs["unsigned"] = 30;
	rs["string"] = "Sorting";
	rs.Sort({1, -5, 11});
	EXPECT_EQ(rs[0]["char"].Get<char>(), 'B');
}

TEST(DataSetUtil, SqlQuoteIdentifierAndLikeAndParseBool)
{
	// Verify previously broken/unsorted/zero-width-space SQL keywords are properly quoted.
	EXPECT_EQ(SqlQuoteIdentifier("select"), "\"select\"");
	EXPECT_EQ(SqlQuoteIdentifier("value_of"), "\"value_of\"");
	EXPECT_EQ(SqlQuoteIdentifier("values"), "\"values\"");
	EXPECT_EQ(SqlQuoteIdentifier("array_max_cardinality"), "\"array_max_cardinality\"");
	EXPECT_EQ(SqlQuoteIdentifier("user_defined_type_catalog"), "\"user_defined_type_catalog\"");
	EXPECT_EQ(SqlQuoteIdentifier("character_length"), "\"character_length\"");
	EXPECT_EQ(SqlQuoteIdentifier("column_name"), "\"column_name\"");
	EXPECT_EQ(SqlQuoteIdentifier("normal_col"), "normal_col");
	EXPECT_EQ(SqlQuoteIdentifier(nullptr), "\"\"");

	EXPECT_EQ(sql_like(nullptr), "");
	EXPECT_EQ(sql_like(""), "");
	EXPECT_EQ(sql_like("100%_O'Brien\\x"), "100\\%\\_O''Brien\\\\x");

	bool b = false;
	EXPECT_TRUE(ParseBool("true ", b) && b);
	EXPECT_TRUE(ParseBool("  false  ", b) && !b);
	EXPECT_TRUE(ParseBool("YES ", b) && b);
	EXPECT_TRUE(ParseBool("no ", b) && !b);
	EXPECT_FALSE(ParseBool("truthy", b));
}

TEST(RecordSet, SortByNameAndEraseMultipleRows)
{
	RecordSet r;
	r.AddField<String>("group").AddField<int>("id").PhysicalLayout();
	r.Reserve(12);
	for(int i = 0; i < 10; ++i) {
		r.Append();
		r(0).Set(i % 2 ? "odd group with long text" : "even group with long text");
		r(1).Set(i);
	}
	r.Sort("group, -id");
	int expected[] = {8, 6, 4, 2, 0, 9, 7, 5, 3, 1};
	for(int i = 0; i < 10; ++i)
		EXPECT_EQ(r(i, 1).Get<int>(), expected[i]);
	EXPECT_THROW(r.Sort("bad"), std::invalid_argument);
	r.Erase(Upp::Vector<int>{8, 0, 0, 2, -1, 10});
	ASSERT_EQ(r.RecordCount(), 7);
	int remaining[] = {6, 2, 0, 9, 7, 5, 1};
	for(int i = 0; i < 7; ++i)
		EXPECT_EQ(r(i, 1).Get<int>(), remaining[i]);
	r.EraseAll();
	EXPECT_TRUE(r.Eof());
	r.Append();
	EXPECT_TRUE(r(0).IsNull());
	r(0).Set("new");
	EXPECT_EQ(r(0).Get<String>(), "new");
	EXPECT_THROW(r(1, 0), std::out_of_range);
	EXPECT_THROW(r[1], std::out_of_range);
	EXPECT_THROW(r[0]["absent"], std::out_of_range);
	DataSet ds;
	EXPECT_THROW(ds["absent"], std::out_of_range);
}

TEST(RecordSet, AllBitFields)
{
	RecordSet r;
	r.AddField<bit>("flag").PhysicalLayout();
	r.Append();
	r(0).SetBit(true);
	r.Append();
	r(0).SetBit(false);
	r.Append();
	r.Sort("flag");
	EXPECT_TRUE(r(0, 0).IsNull());
	EXPECT_FALSE(r(1, 0).Get<bit>());
	EXPECT_TRUE(r(2, 0).Get<bit>());
}

TEST(RecordSet, SqliteValuesSchemaAndChanges)
{
	lz::sqlite::Connection db(":memory:");
	db.ExecSQL("CREATE TABLE items (id INTEGER, cost REAL, data BLOB, descr TEXT)");

	// 0-row query must still preserve declared column schema.
	RecordSet empty = db.Open("SELECT * FROM items");
	EXPECT_EQ(empty.RecordCount(), 0);
	EXPECT_EQ(empty.GetFieldCount(), 4);
	EXPECT_EQ(empty.GetRecordDef().GetFieldDef("id").GetFieldType(), FT_INT64);
	EXPECT_EQ(empty.GetRecordDef().GetFieldDef("cost").GetFieldType(), FT_DOUBLE);

	int inserted = db.ExecSQL(
		"INSERT INTO items VALUES(1, NULL, NULL, NULL),(5000000000, -4.125, X'0100FF', 'text'),(2, NULL, X'', NULL)");
	EXPECT_EQ(inserted, 3);

	// Row 0 has NULL cost/data, yet declared types must preserve REAL/BLOB for row 1.
	RecordSet r = db.Open("SELECT * FROM items ORDER BY id ASC");
	r.Reserve(100);
	ASSERT_EQ(r.RecordCount(), 3);
	EXPECT_TRUE(r(0, 1).IsNull());
	EXPECT_EQ(r(2, 0).Get<int64>(), 5000000000LL);
	EXPECT_DOUBLE_EQ(r(2, 1).Get<double>(), -4.125);
	Blob copy = r(2, 2).Get<Blob>();
	ASSERT_EQ(copy.Length(), 3u);
	EXPECT_EQ(memcmp(copy.Bytes(), "\x01\x00\xff", 3), 0);
	EXPECT_EQ(r(2, 3).Get<String>(), "text");
	EXPECT_TRUE(r(1, 1).IsNull());
	EXPECT_FALSE(r(1, 2).IsNull());
	EXPECT_EQ(r(1, 2).Get<Blob>().Length(), 0u);
	EXPECT_TRUE(r(1, 3).IsNull());
	EXPECT_THROW(db.Open("SELECT * FROM absent"), Upp::Exc);
}

TEST(RecordSet, IteratorIndexAndLongSort)
{
	RecordSet r;
	EXPECT_EQ(r.End() - r.Begin(), 0);
	r.AddField<int>("id").AddField<String>("label").PhysicalLayout();
	for(int i = 0; i < 257; ++i) {
		int id = i * 31 % 257;
		r.Append();
		r(0).Set(id);
		r(1).Set(Upp::AsString(id));
	}
	auto first = r.begin();
	EXPECT_EQ(first[ptrdiff_t(2)][0].Get<int>(), 62);
	EXPECT_EQ(first, r.begin());
	r.Sort("id");
	for(int i = 0; i < r.RecordCount(); ++i) {
		EXPECT_EQ(r(i, 0).Get<int>(), i);
		EXPECT_EQ(r(i, 1).Get<String>(), Upp::AsString(i));
	}
}
