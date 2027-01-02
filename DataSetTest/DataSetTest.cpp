#include <Core/Core.h>
#include <DataSet/DataSet.h>
#include <Sqlite/Sqlite.h>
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

TEST(RecordSet, ChunkedPointerStabilityAndCrossChunkErase)
{
	RecordSet r;
	r.AddField<int>("id").AddField<String>("name").PhysicalLayout();
	r.Append();
	r(0).Set(0);
	r(1).Set("first");
	const char* row0Ptr = r.GetRowBase(0);

	// Append past multiple 256-row chunks; existing row pointer must never move.
	for(int i = 1; i < 600; ++i) {
		r.Append();
		r(0).Set(i);
		r(1).Set(Upp::String("item_") << i);
	}
	EXPECT_EQ(r.GetRowBase(0), row0Ptr);
	EXPECT_GE(r.GetChunkCount(), 3);
	EXPECT_EQ(r(0, 1).Get<String>(), "first");
	EXPECT_EQ(r(255, 0).Get<int>(), 255);
	EXPECT_EQ(r(256, 0).Get<int>(), 256);
	EXPECT_EQ(r(599, 1).Get<String>(), "item_599");

	// Erase across chunk boundary (rows 250..260 inclusive = 11 rows).
	r.Erase(250, 260);
	ASSERT_EQ(r.RecordCount(), 589);
	EXPECT_EQ(r(249, 0).Get<int>(), 249);
	EXPECT_EQ(r(250, 0).Get<int>(), 261);
	EXPECT_EQ(r(588, 0).Get<int>(), 599);
}

TEST(RecordIndexAndView, LookupAndNonDestructiveSortFilter)
{
	RecordSet r;
	r.AddField<int>("id").AddField<String>("group").AddField<String>("name").PhysicalLayout();
	struct Item { int id; const char* grp; const char* name; };
	Item items[] = {
		{10, "B", "Widget"},
		{20, "A", "Bolt"},
		{30, "A", "Nut"},
		{40, "B", "Washer"},
	};
	for(const auto& it : items) {
		r.Append();
		r(0).Set(it.id);
		r(1).Set(it.grp);
		r(2).Set(it.name);
	}

	RecordIndex idx(r, "id");
	EXPECT_EQ(idx.GetCount(), 4);
	EXPECT_EQ(idx.Find(30), 2);
	EXPECT_TRUE(idx.Contains(10));
	EXPECT_FALSE(idx.Contains(999));

	RecordView view(r);
	view.Sort("group, -id");
	ASSERT_EQ(view.GetCount(), 4);
	EXPECT_EQ(view[0][0].Get<int>(), 30);
	EXPECT_EQ(view[1][0].Get<int>(), 20);
	EXPECT_EQ(view[2][0].Get<int>(), 40);
	EXPECT_EQ(view[3][0].Get<int>(), 10);

	// Underlying RecordSet order must remain untouched.
	EXPECT_EQ(r(0, 0).Get<int>(), 10);
	EXPECT_EQ(r(1, 0).Get<int>(), 20);

	// Simulate PopEz prefix/substring filtering.
	view.Filter([](const RecordSet::Record& rec) {
		return rec[2].Get<String>().Find("W") >= 0;
	});
	ASSERT_EQ(view.GetCount(), 2);
	EXPECT_EQ(view[0][2].Get<String>(), "Washer");
	EXPECT_EQ(view[1][2].Get<String>(), "Widget");

	view.ResetAndFilter([](const RecordSet::Record& rec) {
		return rec[1].Get<String>() == "A";
	});
	EXPECT_EQ(view.GetCount(), 2);
}

TEST(TableCache, SlotReuseDeltaSyncAndInvalidateRefresh)
{
	RecordDef def;
	def.Add<int>("id");
	def.Add<String>("code");
	def.Add<bool>("deleted");
	def.PhysicalLayout();

	TableCache cache;
	cache.Init(def, "id", "deleted");

	int s1 = cache.Upsert(1, [](RecordSet::Record r) {
		r[0].Set(1); r[1].Set("A100"); r[2].Set(false);
	});
	int s2 = cache.Upsert(2, [](RecordSet::Record r) {
		r[0].Set(2); r[1].Set("B200"); r[2].Set(false);
	});
	EXPECT_EQ(cache.GetCount(), 2);
	EXPECT_TRUE(cache.Remove(1));
	EXPECT_EQ(cache.GetCount(), 1);
	EXPECT_EQ(cache.GetFreeSlotCount(), 1);
	EXPECT_EQ(cache.FindSlot(2), s2); // slot 2 never shifted

	// Next insert reuses slot s1.
	int s3 = cache.Upsert(3, [](RecordSet::Record r) {
		r[0].Set(3); r[1].Set("C300"); r[2].Set(false);
	});
	EXPECT_EQ(s3, s1);
	EXPECT_EQ(cache.GetFreeSlotCount(), 0);
	EXPECT_EQ(cache.GetSlotCount(), 2);

	// Backend-agnostic loader + Invalidate/Refresh delta sync.
	int loadCalls = 0;
	cache.SetLoader([&](const String&) {
		++loadCalls;
		RecordSet delta(RecordDef{def});
		delta.Append();
		delta(0).Set(2); delta(1).Set("B200-UPDATED"); delta(2).Set(false);
		delta.Append();
		delta(0).Set(3); delta(1).Set("C300"); delta(2).Set(true); // soft-delete
		delta.Append();
		delta(0).Set(4); delta(1).Set("D400"); delta(2).Set(false);
		return delta;
	});

	EXPECT_EQ(cache.Refresh(true), 3);
	EXPECT_EQ(loadCalls, 1);
	EXPECT_EQ(cache.Refresh(), 0); // clean, should not reload
	EXPECT_EQ(loadCalls, 1);

	EXPECT_EQ(cache.GetCount(), 2);
	EXPECT_EQ(cache.GetRow(2)[1].Get<String>(), "B200-UPDATED");
	EXPECT_FALSE(cache.Contains(3));
	EXPECT_EQ(cache.GetRow(4)[1].Get<String>(), "D400");

	RecordView view = cache.MakeView();
	view.Sort("code");
	ASSERT_EQ(view.GetCount(), 2);
	EXPECT_EQ(view[0][0].Get<int>(), 2);
	EXPECT_EQ(view[1][0].Get<int>(), 4);

	cache.Invalidate();
	EXPECT_TRUE(cache.IsDirty());
}

TEST(RecordSetJson, RoundTripAllTypesAndNulls)
{
	RecordSet src;
	src.SetName("all_types");
	src.AddField<bit>("f_bit")
	   .AddField<bool>("f_bool")
	   .AddField<std::int8_t>("f_i8")
	   .AddField<std::int16_t>("f_i16")
	   .AddField<std::int32_t>("f_i32").SetNullable(false)
	   .AddField<std::int64_t>("f_i64")
	   .AddField<std::uint8_t>("f_u8")
	   .AddField<std::uint16_t>("f_u16")
	   .AddField<std::uint32_t>("f_u32")
	   .AddField<std::uint64_t>("f_u64")
	   .AddField<float>("f_float")
	   .AddField<double>("f_double")
	   .AddField<String>("f_string")
	   .AddField<Date>("f_date")
	   .AddField<Time>("f_time")
	   .AddField<Blob>("f_blob")
	   .AddField<Value>("f_value")
	   .PhysicalLayout();

	const char rawBytes[] = { 'A', '\0', 'B', '\x7F', (char)0xFF, '\0' };
	src.Append();
	src["f_bit"].SetBit(true);
	src["f_bool"].Set(false);
	src["f_i8"].Set<std::int8_t>(-42);
	src["f_i16"].Set<std::int16_t>(-12345);
	src["f_i32"].Set<std::int32_t>(-987654321);
	src["f_i64"].Set<std::int64_t>(-900000000000000000LL);
	src["f_u8"].Set<std::uint8_t>(250);
	src["f_u16"].Set<std::uint16_t>(65000);
	src["f_u32"].Set<std::uint32_t>(3000000000u);
	src["f_u64"].Set<std::uint64_t>(0xFEEF'107F'3E48'77EDULL);
	src["f_float"].Set(1.25f);
	src["f_double"].Set(3.141592653589793);
	src["f_string"].Set(String("Hello \"JSON\" \n 世界"));
	src["f_date"].Set(Date(2026, 12, 30));
	src["f_time"].Set(Time(2026, 12, 30, 22, 15, 45));
	src["f_blob"].Set(Blob(rawBytes, sizeof(rawBytes)));
	ValueMap vm;
	vm.Add("k", 42);
	src["f_value"].Set(Value(vm));

	// Second row: all nullable columns NULL, non-nullable set.
	src.Append();
	src["f_i32"].Set<std::int32_t>(7);

	// Third row: empty string (non-null) vs null.
	src.Append();
	src["f_bit"].SetBit(false);
	src["f_i32"].Set<std::int32_t>(8);
	src["f_u64"].Set<std::uint64_t>(123456ULL);
	src["f_string"].Set(String(""));
	src["f_double"].Set(std::numeric_limits<double>::quiet_NaN());

	const String json = src.ToJson();
	RecordSet dst;
	String err;
	ASSERT_TRUE(dst.FromJson(json, &err)) << ~err;
	EXPECT_STREQ(dst.GetName(), "all_types");
	ASSERT_EQ(dst.GetFieldCount(), src.GetFieldCount());
	ASSERT_EQ(dst.RecordCount(), 3);
	EXPECT_FALSE(dst.GetRecordDef().GetFieldDef("f_i32").IsNullable());

	EXPECT_TRUE(dst(0, "f_bit").Get<bit>());
	EXPECT_FALSE(dst(0, "f_bool").Get<bool>());
	EXPECT_EQ(dst(0, "f_i8").Get<std::int8_t>(), -42);
	EXPECT_EQ(dst(0, "f_i16").Get<std::int16_t>(), -12345);
	EXPECT_EQ(dst(0, "f_i32").Get<std::int32_t>(), -987654321);
	EXPECT_EQ(dst(0, "f_i64").Get<std::int64_t>(), -900000000000000000LL);
	EXPECT_EQ(dst(0, "f_u8").Get<std::uint8_t>(), 250);
	EXPECT_EQ(dst(0, "f_u16").Get<std::uint16_t>(), 65000);
	EXPECT_EQ(dst(0, "f_u32").Get<std::uint32_t>(), 3000000000u);
	EXPECT_EQ(dst(0, "f_u64").Get<std::uint64_t>(), 0xFEEF'107F'3E48'77EDULL);
	EXPECT_FLOAT_EQ(dst(0, "f_float").Get<float>(), 1.25f);
	// Upp::AsJSON formats doubles with 15 significant digits (FormatG(d, 15)).
	EXPECT_NEAR(dst(0, "f_double").Get<double>(), 3.141592653589793, 1e-14);
	EXPECT_EQ(dst(0, "f_string").Get<String>(), String("Hello \"JSON\" \n 世界"));
	EXPECT_EQ(dst(0, "f_date").Get<Date>(), Date(2026, 12, 30));
	EXPECT_EQ(dst(0, "f_time").Get<Time>(), Time(2026, 12, 30, 22, 15, 45));
	const Blob& b = dst(0, "f_blob").Get<Blob>();
	ASSERT_EQ(b.Length(), sizeof(rawBytes));
	EXPECT_EQ(memcmp(b.Bytes(), rawBytes, sizeof(rawBytes)), 0);
	EXPECT_EQ((int)ValueMap(dst(0, "f_value").Get<Value>())["k"], 42);

	EXPECT_TRUE(dst(1, "f_bit").IsNull());
	EXPECT_TRUE(dst(1, "f_string").IsNull());
	EXPECT_TRUE(dst(1, "f_blob").IsNull());
	EXPECT_TRUE(dst(1, "f_date").IsNull());
	EXPECT_TRUE(dst(1, "f_time").IsNull());
	EXPECT_EQ(dst(1, "f_i32").Get<std::int32_t>(), 7);

	EXPECT_FALSE(dst(2, "f_bit").Get<bit>());
	EXPECT_EQ(dst(2, "f_u64").Get<std::uint64_t>(), 123456ULL);
	EXPECT_FALSE(dst(2, "f_string").IsNull());
	EXPECT_EQ(dst(2, "f_string").Get<String>(), String(""));
	EXPECT_TRUE(dst(2, "f_double").IsNull());

	// Empty RecordSet round-trip
	RecordSet emptySrc;
	emptySrc.SetName("empty_tbl");
	emptySrc.AddField<int32>("id").PhysicalLayout();
	RecordSet emptyDst;
	ASSERT_TRUE(emptyDst.FromJson(emptySrc.ToJson(), &err)) << ~err;
	EXPECT_STREQ(emptyDst.GetName(), "empty_tbl");
	EXPECT_EQ(emptyDst.GetFieldCount(), 1);
	EXPECT_EQ(emptyDst.RecordCount(), 0);
}

TEST(DataSetJson, MultiRecordSetAndErrorCases)
{
	DataSet ds;
	RecordSet& meta = ds.Add("meta");
	meta.AddField<String>("title").AddField<Date>("as_of").PhysicalLayout();
	meta.Append();
	meta["title"] = "Balance Sheet";
	meta["as_of"] = Date(2026, 12, 31);

	RecordSet& lines = ds.Add("lines");
	lines.AddField<int32>("id").AddField<double>("amount").PhysicalLayout();
	lines.Append();
	lines["id"] = 1;
	lines["amount"] = 123.45;
	lines.Append();
	lines["id"] = 2;
	lines["amount"] = -67.89;

	String err;
	DataSet out;
	ASSERT_TRUE(out.FromJson(ds.ToJson(), &err)) << ~err;
	ASSERT_EQ(out.GetCount(), 2);
	EXPECT_STREQ(out[0].GetName(), "meta");
	EXPECT_STREQ(out[1].GetName(), "lines");
	EXPECT_EQ(out["meta"](0, "title").Get<String>(), "Balance Sheet");
	EXPECT_EQ(out["meta"](0, "as_of").Get<Date>(), Date(2026, 12, 31));
	ASSERT_EQ(out["lines"].RecordCount(), 2);
	EXPECT_DOUBLE_EQ(out["lines"](1, "amount").Get<double>(), -67.89);

	// Error cases
	RecordSet bad;
	EXPECT_FALSE(bad.FromJson("{not json", &err));
	EXPECT_FALSE(err.IsEmpty());

	EXPECT_FALSE(bad.FromJson("{\"columns\":[{\"name\":\"a\",\"type\":\"bogus\"}],\"rows\":[]}", &err));
	EXPECT_FALSE(err.IsEmpty());

	EXPECT_FALSE(bad.FromJson("{\"columns\":[{\"name\":\"a\",\"type\":\"int32\"}],\"rows\":[[1,2]]}", &err));
	EXPECT_FALSE(err.IsEmpty());

	EXPECT_FALSE(bad.FromJson("{\"columns\":[{\"name\":\"a\",\"type\":\"int32\",\"nullable\":false}],\"rows\":[[null]]}", &err));
	EXPECT_FALSE(err.IsEmpty());

	DataSet badDs;
	EXPECT_FALSE(badDs.FromJson("{\"recordsets\":[{}]}", &err));
	EXPECT_FALSE(badDs.FromJson("{\"wrong\":[]}", &err));
	EXPECT_FALSE(err.IsEmpty());
}

TEST(RecordSet, AutoLayoutAndPostLayoutAddSafety)
{
	// Append without explicit PhysicalLayout().
	RecordSet r;
	r.AddField<int32>("id").AddField<String>("name");
	r.Append();
	r["id"] = 42;
	r["name"] = "auto";
	EXPECT_EQ(r(0, "id").Get<int32>(), 42);
	EXPECT_EQ(r(0, "name").Get<String>(), "auto");

	// Adding a field after PhysicalLayout() while empty must re-layout safely.
	RecordSet r2;
	r2.AddField<int32>("a").PhysicalLayout();
	r2.AddField<String>("b").AddField<bit>("flag");
	r2.Append();
	EXPECT_TRUE(r2(0, "a").IsNull());
	EXPECT_TRUE(r2(0, "b").IsNull());
	EXPECT_TRUE(r2(0, "flag").IsNull());
	r2(0, "a") = 7;
	r2(0, "b") = "safe";
	r2(0, "flag") = true;
	EXPECT_EQ(r2(0, "a").Get<int32>(), 7);
	EXPECT_EQ(r2(0, "b").Get<String>(), "safe");
	EXPECT_TRUE(r2(0, "flag").Get<bool>());
}

TEST(RecordSet, ConstAccessorsAndConstIterators)
{
	RecordSet r;
	r.AddField<int32>("id").AddField<String>("label").PhysicalLayout();
	r.Append();
	r["id"] = 10;
	r["label"] = "alpha";
	r.Append();
	r["id"] = 20;
	r["label"] = "beta";

	const RecordSet& cr = r;
	EXPECT_EQ(cr(0, 0).Get<int32>(), 10);
	EXPECT_EQ(cr(1, "label").Get<String>(), "beta");
	EXPECT_EQ(cr.ConstRow(0)["label"].Get<String>(), "alpha");

	int sum = 0;
	for(const auto& row : cr)
		sum += row[0].Get<int32>();
	EXPECT_EQ(sum, 30);

	auto cit = cr.cbegin();
	EXPECT_EQ(cit->GetFieldCount(), 2);
	EXPECT_EQ((*cit)[0].Get<int32>(), 10);
	EXPECT_EQ((cit + 1)[0][1].Get<String>(), "beta");
}

TEST(RecordSet, GetOrTryGetAndBoolBitUnification)
{
	RecordSet r;
	r.AddField<int32>("num").AddField<String>("text").AddField<bit>("b_bit").AddField<bool>("b_bool").PhysicalLayout();
	r.Append();

	EXPECT_EQ(r(0, "num").GetOr<int32>(99), 99);
	EXPECT_EQ(r(0, "text").GetOr("fallback"), String("fallback"));
	EXPECT_FALSE(r(0, "num").TryGet<int32>().has_value());
	EXPECT_FALSE(r(0, "b_bit").TryGet<bool>().has_value());

	r(0, "num") = 123;
	r(0, "text") = "hello";
	r(0, "b_bit") = true;
	r(0, "b_bool") = false;

	EXPECT_EQ(r(0, "num").GetOr<int32>(99), 123);
	EXPECT_EQ(r(0, "text").GetOr("fallback"), String("hello"));
	EXPECT_EQ(r(0, "num").TryGet<int32>(), 123);

	// FT_BIT <-> FT_BOOL unified read/write.
	EXPECT_TRUE(r(0, "b_bit").Get<bool>());
	EXPECT_TRUE(r(0, "b_bit").Get<bit>());
	EXPECT_FALSE(r(0, "b_bool").Get<bool>());
	EXPECT_FALSE(r(0, "b_bool").Get<bit>());
	r(0, "b_bit").Set(false);
	EXPECT_FALSE(r(0, "b_bit").Get<bool>());

	// Chained assignment returns FieldValue& and move-assigns Blob.
	RecordSet rb;
	rb.AddField<Blob>("data").PhysicalLayout();
	rb.Append();
	const char bytes[] = {1, 2, 3, 4};
	Blob b(bytes, sizeof(bytes));
	const char* origPtr = b.Bytes();
	rb(0, "data").Set(std::move(b));
	EXPECT_EQ(b.Bytes(), nullptr);
	EXPECT_EQ(rb(0, "data").Get<Blob>().Bytes(), origPtr);
	EXPECT_EQ(rb(0, "data").Get<Blob>().Length(), 4u);
}

TEST(RecordSet, CloneMaterializeWideSortAndManyColumns)
{
	RecordSet r;
	r.SetName("wide");
	// >8 columns triggers O(1) case-insensitive nameIndex map.
	for(int c = 0; c < 12; ++c)
		r.AddField<int32>(Format("col_%d", c));
	r.AddField<String>("payload");
	r.AddField<double>("pad0").AddField<double>("pad1").AddField<double>("pad2");
	r.AddField<double>("pad3").AddField<double>("pad4").AddField<double>("pad5");
	r.AddField<double>("pad6").AddField<double>("pad7").AddField<double>("pad8");
	r.AddField<double>("pad9").AddField<double>("pad10").AddField<double>("pad11");
	r.AddField<double>("pad12").AddField<double>("pad13").AddField<double>("pad14");
	r.AddField<double>("pad15").AddField<double>("pad16").AddField<double>("pad17");
	r.AddField<double>("pad18").AddField<double>("pad19").AddField<double>("pad20");
	r.AddField<double>("pad21").AddField<double>("pad22").AddField<double>("pad23");
	r.PhysicalLayout();
	EXPECT_GT(r.RecordSize(), 256);
	EXPECT_EQ(r.GetFieldIndex("COL_7"), 7);
	EXPECT_EQ(r.GetFieldIndex("missing_col"), -1);

	for(int i = 0; i < 40; ++i) {
		r.Append();
		r(i, "col_0") = (i * 17) % 40;
		r(i, "payload") = String("row_") << ((i * 17) % 40);
		r(i, "pad23") = double(i);
	}

	RecordSet copy = r.Clone();
	ASSERT_EQ(copy.RecordCount(), 40);
	EXPECT_STREQ(copy.GetName(), "wide");
	// Exercise chunked DoSwapRecord on wide (>256 byte) rows.
	RecordSet::DoSwapRecord(copy.begin(), copy.begin() + 1);
	EXPECT_EQ(copy(0, "col_0").Get<int32>(), 17);
	EXPECT_EQ(copy(1, "col_0").Get<int32>(), 0);
	copy.Sort("col_0");
	for(int i = 0; i < 40; ++i) {
		EXPECT_EQ(copy(i, "col_0").Get<int32>(), i);
		EXPECT_EQ(copy(i, "payload").Get<String>(), String("row_") << i);
	}
	// Original untouched after sorting clone.
	EXPECT_EQ(r(1, "col_0").Get<int32>(), 17);

	RecordView v(r);
	v.Filter([](const RecordSet::Record& rec) { return rec["col_0"].Get<int32>() < 10; });
	v.Sort("-col_0");
	RecordSet mat = v.Materialize();
	ASSERT_EQ(mat.RecordCount(), 10);
	for(int i = 0; i < 10; ++i)
		EXPECT_EQ(mat(i, "col_0").Get<int32>(), 9 - i);
}

TEST(TableCache, HardeningValidationAndRollback)
{
	RecordDef def;
	def.Add<int32>("id").SetNullable(false);
	def.Add<String>("name");
	def.PhysicalLayout();

	TableCache uninit;
	EXPECT_THROW(uninit.Refresh(true), std::logic_error);
	EXPECT_THROW(uninit.Init(std::move(RecordDef(def)), 0, -2), std::out_of_range);

	TableCache cache;
	cache.Init(def, "id");

	// Throwing setter rolls back slot and index cleanly.
	EXPECT_THROW(
		cache.Upsert(10, [](RecordSet::Record) { throw std::runtime_error("boom"); }),
		std::runtime_error);
	EXPECT_EQ(cache.GetCount(), 0);
	EXPECT_FALSE(cache.Contains(10));
	EXPECT_EQ(cache.GetFreeSlotCount(), 1);

	// Mismatched column type in ApplyDelta must throw std::invalid_argument.
	RecordSet badDelta;
	badDelta.AddField<int64>("id").AddField<String>("name").PhysicalLayout();
	badDelta.Append();
	badDelta(0, 0) = int64(1);
	badDelta(0, 1) = "wrong_type";
	EXPECT_THROW(cache.ApplyDelta(badDelta), std::invalid_argument);
}

TEST(RecordSetJson, RangeChecksPrettyAndEmptyColumns)
{
	String err;
	RecordSet bad;
	EXPECT_FALSE(bad.FromJson("{\"columns\":[{\"name\":\"a\",\"type\":\"int8\"}],\"rows\":[[200]]}", &err));
	EXPECT_FALSE(bad.FromJson("{\"columns\":[{\"name\":\"a\",\"type\":\"uint8\"}],\"rows\":[[300]]}", &err));
	EXPECT_FALSE(bad.FromJson("{\"columns\":[{\"name\":\"a\",\"type\":\"int16\"}],\"rows\":[[40000]]}", &err));
	EXPECT_FALSE(bad.FromJson("{\"columns\":[{\"name\":\"a\",\"type\":\"uint16\"}],\"rows\":[[70000]]}", &err));
	EXPECT_FALSE(bad.FromJson("{\"columns\":[{\"name\":\"a\",\"type\":\"int32\"}],\"rows\":[[true]]}", &err));
	EXPECT_FALSE(bad.FromJson("{\"columns\":[],\"rows\":[[]]}", &err));

	DataSet ds;
	EXPECT_TRUE(ds.IsEmpty());
	RecordSet& t = ds.Add("items");
	t.AddField<int32>("id").AddField<String>("name").PhysicalLayout();
	t.Append();
	t["id"] = 1;
	t["name"] = "pretty \"test\"\nline2";
	EXPECT_NE(ds.Find("ITEMS"), nullptr);
	EXPECT_EQ(ds.Find("nope"), nullptr);

	const DataSet& cds = ds;
	EXPECT_NE(cds.Find("items"), nullptr);
	int count = 0;
	for(const auto& rs : cds) {
		count += rs.RecordCount();
	}
	EXPECT_EQ(count, 1);

	String pretty = ds.ToJson(true);
	EXPECT_TRUE(pretty.Find('\n') >= 0);
	DataSet parsed;
	ASSERT_TRUE(parsed.FromJson(pretty, &err)) << ~err;
	ASSERT_EQ(parsed.GetCount(), 1);
	EXPECT_EQ(parsed["items"](0, "name").Get<String>(), "pretty \"test\"\nline2");
}

TEST(RecordSet, SqliteParamsAndErrorGuards)
{
	lz::sqlite::Connection db(":memory:");
	EXPECT_TRUE(db.IsAlive());
	EXPECT_FALSE(db.InTransaction());
	db.ExecSQL("CREATE TABLE kv (id INTEGER PRIMARY KEY, label TEXT, amt REAL, active BOOL, dt TEXT)");

	db.BeginTrans();
	EXPECT_TRUE(db.InTransaction());
	Vector<Value> p;
	p.Add(int64(10));
	p.Add(String("O'Brien"));
	p.Add(12.5);
	p.Add(true);
	p.Add(Date(2026, 12, 31));
	EXPECT_EQ(db.ExecParams("INSERT INTO kv VALUES(?,?,?,?,?)", p), 1);
	db.CommitTrans();
	EXPECT_FALSE(db.InTransaction());

	EXPECT_TRUE(db.TableExists("kv"));
	EXPECT_TRUE(db.TableHasColumn("kv", "label"));
	EXPECT_FALSE(db.TableHasColumn("kv", "nope"));

	Vector<Value> qp;
	qp.Add(int64(10));
	RecordSet r = db.OpenParams("SELECT id, label, amt, active, dt FROM kv WHERE id = ?", qp);
	ASSERT_EQ(r.RecordCount(), 1);
	EXPECT_EQ(r(0, "label").Get<String>(), "O'Brien");
	EXPECT_DOUBLE_EQ(r(0, "amt").Get<double>(), 12.5);
	EXPECT_TRUE(r(0, "active").Get<bool>());
	EXPECT_EQ(r(0, "dt").Get<String>(), "2026-12-31");

	RecordSet tryRs;
	EXPECT_FALSE(db.TryOpen("SELECT * FROM missing_tbl", tryRs));
	int aff = 0;
	EXPECT_FALSE(db.TryExecSQL("INVALID SQL", aff));

	// Null guards and unified std::exception errors.
	RecordSet::Record emptyRec;
	EXPECT_THROW(emptyRec["x"], std::out_of_range);
	EXPECT_THROW(r[nullptr], std::out_of_range);
	RecordDef extra;
	extra.Add<int32>("z");
	EXPECT_THROW(r.SetRecordDef(extra), std::logic_error);

	RecordSet rd;
	rd.AddField<Date>("d").AddField<Time>("t").PhysicalLayout();
	rd.Append();
	EXPECT_THROW(rd(0, "d").Set("not-a-date"), std::exception);
	EXPECT_THROW(rd(0, "t").Set("not-a-time"), std::exception);
}

TEST(Sqlite, SaveAndRecordSetFromTable)
{
	lz::sqlite::Connection db(":memory:");
	db.ExecSQL("CREATE TABLE item ("
	           "id INTEGER PRIMARY KEY, "
	           "name TEXT NOT NULL, "
	           "amount REAL, "
	           "active BOOL, "
	           "payload BLOB)");

	RecordSet rs = db.RecordSetFromTable("item");
	EXPECT_EQ(rs.RecordCount(), 0);
	ASSERT_EQ(rs.GetFieldCount(), 5);
	EXPECT_EQ(rs.GetRecordDef().GetFieldDef(0).GetFieldType(), FT_INT64);
	EXPECT_EQ(rs.GetRecordDef().GetFieldDef(1).GetFieldType(), FT_STRING);
	EXPECT_EQ(rs.GetRecordDef().GetFieldDef(2).GetFieldType(), FT_DOUBLE);
	EXPECT_EQ(rs.GetRecordDef().GetFieldDef(3).GetFieldType(), FT_BOOL);
	EXPECT_EQ(rs.GetRecordDef().GetFieldDef(4).GetFieldType(), FT_BLOB);

	rs.Append();
	rs["name"] = "Widget";
	rs["amount"] = 19.75;
	rs["active"] = true;
	const char raw[] = {'A', '\0', 'Z'};
	rs["payload"] = Blob(raw, sizeof(raw));

	ASSERT_TRUE(db.Save(rs, "item"));
	ASSERT_FALSE(rs["id"].IsNull());
	int64 newId = 0;
	rs["id"].Get(newId);
	EXPECT_GT(newId, 0);

	// Update existing row.
	rs["name"] = "Widget Pro";
	rs["active"] = false;
	ASSERT_TRUE(db.Save(rs, "item"));

	// Verify persisted values.
	RecordSet check = db.Open("SELECT id, name, amount, active, payload FROM item");
	ASSERT_EQ(check.RecordCount(), 1);
	EXPECT_EQ(check(0, "id").Get<int64>(), newId);
	EXPECT_EQ(check(0, "name").Get<String>(), "Widget Pro");
	EXPECT_DOUBLE_EQ(check(0, "amount").Get<double>(), 19.75);
	EXPECT_FALSE(check(0, "active").Get<bool>());
	const Blob& gotBlob = check(0, "payload").Get<Blob>();
	ASSERT_EQ(gotBlob.Length(), sizeof(raw));
	EXPECT_EQ(std::memcmp(gotBlob.Bytes(), raw, sizeof(raw)), 0);

	// Stale primary key must not silently insert a new row.
	rs["id"] = int64(999999);
	EXPECT_FALSE(db.Save(rs, "item"));
	EXPECT_EQ(db.Open("SELECT COUNT(*) FROM item")(0).Get<int64>(), 1);
}

TEST(Sqlite, OptionalPasswordEncryptionAndRekey)
{
	String path = AppendFileName(GetTempPath(), "dataset_sqlite_enc_" + Format(Uuid::Create()) + ".sqlite");
	DeleteFile(path);

	// Create encrypted DB.
	{
		lz::sqlite::Connection db(path, "secret-1");
		db.ExecSQL("CREATE TABLE notes (id INTEGER PRIMARY KEY, body TEXT)");
		db.ExecSQL("INSERT INTO notes(body) VALUES ('confidential')");
	}

	// Plain open and wrong password must both fail immediately.
	EXPECT_THROW(lz::sqlite::Connection{path}, Upp::Exc);
	EXPECT_THROW(lz::sqlite::Connection(path, "wrong-pass"), Upp::Exc);

	// Correct password opens and reads cleanly; rekey to a new password.
	{
		lz::sqlite::Connection db(path, "secret-1");
		RecordSet r = db.Open("SELECT body FROM notes");
		ASSERT_EQ(r.RecordCount(), 1);
		EXPECT_EQ(r(0, "body").Get<String>(), "confidential");
		db.Rekey("secret-2");
	}

	EXPECT_THROW(lz::sqlite::Connection(path, "secret-1"), Upp::Exc);

	// Open with new password, then decrypt via empty Rekey.
	{
		lz::sqlite::Connection db(path, "secret-2");
		EXPECT_EQ(db.Open("SELECT body FROM notes")(0, 0).Get<String>(), "confidential");
		db.Rekey("");
	}

	// Decrypted DB now opens without a password.
	{
		lz::sqlite::Connection db(path);
		EXPECT_EQ(db.Open("SELECT body FROM notes")(0, 0).Get<String>(), "confidential");
	}

	DeleteFile(path);
}
