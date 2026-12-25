#include <Core/Core.h>
#include <DataSet/DataSet.h>
#include <DataSet/sqlite.h>
#include <plugin/gtest/gtest.h>
#include "DataSetTest.h"

using namespace lz;
using namespace Upp;

void DataSetTest::SetUp()
{
	rs.AddField<char>("char") // 1
		.AddField<bool>("bool") // 2
		.AddField<bit>("bit") // 3
		.AddField<int>("int") //4
		.AddField<unsigned>("unsigned") //5
		.AddField<double>("double") //6
		.AddField<float>("float")//7
		.AddField<uint16>("uint16") //8
		.AddField<int32>("int32")//9
		.AddField<uint64>("uint64") //10
		.AddField<String>("String") //11
		.AddField<Date>("Date")
		.AddField<Time>("Time")
		.PhysicalLayout();
//	RDUMP(rs.GetRecordDef());
}

TEST_F(DataSetTest, ReadWrite)
{
	EXPECT_EQ(0, rs.RecordCount());
	rs.Append();
	EXPECT_EQ(1, rs.RecordCount());
	EXPECT_EQ(0, rs.RecordNo());
	rs["char"] = 'A';
	EXPECT_EQ(rs["char"].Get<char>(), 'A');
	rs["bool"].Get<bool>() = false;
	EXPECT_EQ(rs["bool"].Get<bool>(), false);
	rs["bool"].Get<bool>() = true;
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
	rs["uint16"]=0xF37Eu;
	EXPECT_EQ(rs["uint16"].Get<unsigned short>(), 0xF37E);
	rs["int32"]=-31415629;
	EXPECT_EQ(rs["int32"].Get<int>(), -31415629);
	rs["uint64"]=0xFEEF'107F'3E48'77ED;
	EXPECT_EQ(rs["uint64"].Get<unsigned long long>(), 0xFEEF'107F'3E48'77ED);
	rs["uint64"]=183987365.4897;
	EXPECT_EQ(rs["uint64"].Get<unsigned long long>(), 183987365);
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
	rs["char"]='C'; // 1st field
	rs["unsigned"]=700; // 5th field
	rs["string"]="Hell0"; // 11th field
	rs.Append();
	rs["char"]='B';
	rs["unsigned"]=1700;
	rs["string"]="World";
	rs.Append();
	rs["char"]='F';
	rs["unsigned"]=900;
	rs["string"]="DataSet";
	rs.Append();
	rs["char"]='Z';
	rs["unsigned"]=30;
	rs["string"]="Sorting";
	rs.Sort({1,-5,11});
	EXPECT_EQ(rs[0]["char"].Get<char>(),'B');
	
}

bool compare_record(const RecordSet::Record& lhs, const RecordSet::Record& rhs)
{
	const auto l=lhs["name"];
	const auto r=rhs["name"];
	if(l.IsNull() && r.IsNull())
		return false;
	else if(l.IsNull())
		return true;
	else if(r.IsNull())
		return false;
	return l.Get<String>() > r.Get<String>();
	
}

void Dump(RecordSet& rset)
{
	int n=0;
	for(auto i=rset.Begin(); i!=rset.End(); ++i)
	{
		++n;
		RecordSet::Record& r=*i;
		if( !r["name"].IsNull())
		{
			
			String s;
			s << n << ':' << r["name"].Get<String>() << ","
			 << r["score"].Get<int16>()<<","
			 << r["sex"].Get<bit>()<<","
			 << r["uid"].Get<int64>()<<","
			 << r["address"].Get<String>()<<","
			 << r["happy"].Get<bool>()<<","
			 << r["birthday"].Get<Time>();
			LOG(s);
		}
	}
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

TEST(RecordSet, SqliteValuesSurviveFinalizeAndReserve)
{
	lz::sqlite::Connection db(":memory:");
	db.ExecSQL("CREATE TABLE items (id INTEGER, cost REAL, data BLOB, descr TEXT)");
	db.ExecSQL("INSERT INTO items VALUES(5000000000, -4.125, X'0100FF', 'text'),(2, NULL, X'', NULL)");
	RecordSet r = db.Open("SELECT * FROM items ORDER BY id DESC");
	r.Reserve(100);
	ASSERT_EQ(r.RecordCount(), 2);
	EXPECT_EQ(r(0,0).Get<int64>(), 5000000000LL);
	EXPECT_DOUBLE_EQ(r(0,1).Get<double>(), -4.125);
	Blob copy = r(0,2).Get<Blob>();
	ASSERT_EQ(copy.Length(), 3u);
	EXPECT_EQ(memcmp(copy.Bytes(), "\x01\x00\xff", 3), 0);
	EXPECT_EQ(r(0,3).Get<String>(), "text");
	EXPECT_TRUE(r(1,1).IsNull());
	EXPECT_FALSE(r(1,2).IsNull());
	EXPECT_EQ(r(1,2).Get<Blob>().Length(), 0u);
	EXPECT_TRUE(r(1,3).IsNull());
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
