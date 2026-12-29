#include "test.h"

namespace lz::ofx {

struct ParserTestAccess {
	static const auto& Keys() { return Parser::keys; }
	static const auto& Tags() { return Parser::tags; }
	static bool ReadKeyValue(Parser& p, Parser::Input& in, int k, std::string& v) { return p.ReadKeyValue(in, k, v); }
	static bool ReadHeader(Parser& p, Parser::Input& in, Parser::Info& info) { return p.ReadHeader(in, info); }
	static bool ReadTag(Parser& p, Parser::Input& in, Parser::Info& info, int idx) { return p.ReadTag(in, info, idx); }
	static int  ReadTag(Parser& p, Parser::Input& in, Parser::Info& info) { return p.ReadTag(in, info); }
	static bool SkipToTag(Parser& p, Parser::Input& in, const char* tag, bool close = false) { return p.SkipToTag(in, tag, close); }
	static bool ReadSignOnMsgSRSV1(Parser& p, Parser::Input& in, Parser::Info& info) { return p.ReadSignOnMsgSRSV1(in, info); }
	static bool ReadSTMTTRN(Parser& p, Parser::Input& in, Parser::Info& info) { return p.ReadSTMTTRN(in, info); }
};

TEST(ParserTest, TagsAndKeys)
{
	for(auto k : ParserTestAccess::Keys())
		EXPECT_NE(Parser::IndexOfKey(k), -1);
	for(auto t : ParserTestAccess::Tags())
		EXPECT_NE(Parser::IndexOfTag(t), -1);
	EXPECT_EQ(Parser::IndexOfKey("OFX"), -1);
	EXPECT_EQ(Parser::IndexOfTag("OFXHEADER"), -1);
}

TEST(ParserTest, ReadKeyValue)
{
	const char buff[] =
R"(OFXHEADER:100
DATA:OFXSGML
VERSION:102
SECURITY:NONE
ENCODING:USASCII
CHARSET:1252
COMPRESSION:NONE
OLDFILEUID:NONE
NEWFILEUID:NONE)";

	lz::Parser p;
	std::string value;
	BuffInput in(buff, sizeof(buff) - 1);
	EXPECT_TRUE(ParserTestAccess::ReadKeyValue(p, in, Parser::IndexOfKey("OFXHEADER"), value));
	EXPECT_EQ(value, "100");
	EXPECT_TRUE(ParserTestAccess::ReadKeyValue(p, in, Parser::IndexOfKey("DATA"), value));
	EXPECT_EQ(value, "OFXSGML");
	EXPECT_TRUE(ParserTestAccess::ReadKeyValue(p, in, Parser::IndexOfKey("VERSION"), value));
	EXPECT_EQ(value, "102");
	EXPECT_TRUE(ParserTestAccess::ReadKeyValue(p, in, Parser::IndexOfKey("SECURITY"), value));
	EXPECT_EQ(value, "NONE");
	EXPECT_TRUE(ParserTestAccess::ReadKeyValue(p, in, Parser::IndexOfKey("ENCODING"), value));
	EXPECT_EQ(value, "USASCII");
	EXPECT_TRUE(ParserTestAccess::ReadKeyValue(p, in, Parser::IndexOfKey("CHARSET"), value));
	EXPECT_EQ(value, "1252");
	EXPECT_TRUE(ParserTestAccess::ReadKeyValue(p, in, Parser::IndexOfKey("COMPRESSION"), value));
	EXPECT_EQ(value, "NONE");
	EXPECT_TRUE(ParserTestAccess::ReadKeyValue(p, in, Parser::IndexOfKey("OLDFILEUID"), value));
	EXPECT_EQ(value, "NONE");
	EXPECT_TRUE(ParserTestAccess::ReadKeyValue(p, in, Parser::IndexOfKey("NEWFILEUID"), value));
	EXPECT_EQ(value, "NONE");
	EXPECT_EQ(in.peek(), EOF);
}

TEST(ParserTest, ReadHeader)
{
	const char buff[] =
R"(OFXHEADER:100
DATA:OFXSGML
VERSION:102
SECURITY:NONE
ENCODING:USASCII
CHARSET:1252
COMPRESSION:NONE
OLDFILEUID:NONE
NEWFILEUID:NONE
)";

	lz::Parser p;
	BuffInput in(buff, sizeof(buff) - 1);
	Parser::Info info;
	EXPECT_TRUE(ParserTestAccess::ReadHeader(p, in, info));
	EXPECT_TRUE(info.ds.Contains("header"));
	auto& hdr = info.ds["header"];
	EXPECT_EQ(hdr["OFXHEADER"].Get<Upp::String>(), "100");
	EXPECT_EQ(hdr["DATA"].Get<Upp::String>(), "OFXSGML");
	EXPECT_EQ(hdr["VERSION"].Get<Upp::String>(), "102");
	EXPECT_EQ(hdr["SECURITY"].Get<Upp::String>(), "NONE");
	EXPECT_EQ(hdr["ENCODING"].Get<Upp::String>(), "USASCII");
	EXPECT_EQ(hdr["CHARSET"].Get<Upp::String>(), "1252");
	EXPECT_EQ(hdr["COMPRESSION"].Get<Upp::String>(), "NONE");
	EXPECT_EQ(hdr["OLDFILEUID"].Get<Upp::String>(), "NONE");
	EXPECT_EQ(hdr["NEWFILEUID"].Get<Upp::String>(), "NONE");
}

TEST(ParserTest, ReadTag)
{
	const char buff[] = "<OFX><SIGNONMSGSRSV1><SONRS><STATUS></OFX><GAME><CODE>0<<SEVERITY>";

	Parser p;
	BuffInput in(buff, sizeof(buff) - 1);
	Parser::Info info;

	EXPECT_FALSE(ParserTestAccess::ReadTag(p, in, info, Parser::IndexOfTag("SIGNONMSGSRSV1")));
	EXPECT_TRUE(ParserTestAccess::ReadTag(p, in, info, Parser::IndexOfTag("OFX")));
	EXPECT_FALSE(ParserTestAccess::ReadTag(p, in, info, Parser::IndexOfTag("OFX")));
	EXPECT_TRUE(ParserTestAccess::ReadTag(p, in, info, Parser::IndexOfTag("SIGNONMSGSRSV1")));
	EXPECT_EQ(ParserTestAccess::ReadTag(p, in, info), Parser::IndexOfTag("SONRS"));
	EXPECT_EQ(ParserTestAccess::ReadTag(p, in, info), Parser::IndexOfTag("STATUS"));
	EXPECT_EQ(ParserTestAccess::ReadTag(p, in, info), -Parser::IndexOfTag("OFX") - 2);
	EXPECT_EQ(ParserTestAccess::ReadTag(p, in, info), -1);
	// Verifies nested '<' in <<SEVERITY> is not skipped over
	EXPECT_TRUE(ParserTestAccess::SkipToTag(p, in, "SEVERITY"));
}

TEST(ParserTest, ReadSignOnMsgSRSV1)
{
	const char buff[] = "<DTACCTUP>20241012065958<INTU.BID>00005</SONRS></SIGNONMSGSRSV1>";
	Parser p;
	BuffInput in(buff, sizeof(buff) - 1);
	Parser::Info info;
	EXPECT_TRUE(ParserTestAccess::ReadSignOnMsgSRSV1(p, in, info));
}

TEST(ParserTest, ReadSTMTTRN)
{
	const char buff[] =
R"(
<TRNTYPE>CREDIT
<DTPOSTED>20241101000000.000[-5:EDT]
<TRNAMT>26.48
<FITID>5000230212850011202411012040245
<NAME>PAYMENT RECEIVED - THANK YOU
</STMTTRN>
)";
	Parser p;
	BuffInput in(buff, sizeof(buff) - 1);
	Parser::Info info;
	EXPECT_TRUE(ParserTestAccess::ReadSTMTTRN(p, in, info));
	auto& r = info.stmt_trans();
	EXPECT_EQ(r.RecordCount(), 1);
	EXPECT_EQ(r("TRNTYPE").Get<String>(), "CREDIT");
	EXPECT_EQ(r("DTPOSTED").Get<Time>(), Time(2024, 11, 1, 0, 0, 0));
	EXPECT_DOUBLE_EQ(r("TRNAMT").Get<double>(), 26.48);
	EXPECT_EQ(r("FITID").Get<String>(), "5000230212850011202411012040245");
	EXPECT_EQ(r("NAME").Get<String>(), "PAYMENT RECEIVED - THANK YOU");
}

TEST(ParserTest, Parse)
{
	const char buff[] =
R"(OFXHEADER:100
DATA:OFXSGML
VERSION:102
SECURITY:NONE
ENCODING:USASCII
CHARSET:1252
COMPRESSION:NONE
OLDFILEUID:NONE
NEWFILEUID:NONE

<OFX><SIGNONMSGSRSV1><SONRS><STATUS><CODE>0<SEVERITY>INFO<MESSAGE>OK</STATUS><DTSERVER>20241012065958<LANGUAGE>ENG<DTPROFUP>20241012065958<DTACCTUP>20241012065958<INTU.BID>00005</SONRS></SIGNONMSGSRSV1>
<BANKMSGSRSV1><STMTTRNRS><TRNUID>20241012065958<STATUS><CODE>0<SEVERITY>INFO<MESSAGE>OK</STATUS>
<STMTRS><CURDEF>CAD<BANKACCTFROM><BANKID>600000100<ACCTID>00422 83-42032<ACCTTYPE>SAVINGS</BANKACCTFROM>
<BANKTRANLIST><DTSTART>20211206120000<DTEND>20241011120000
<STMTTRN><TRNTYPE>CREDIT<DTPOSTED>20241011120000.000[-5:EST]<TRNAMT>1000.00<FITID>24285285123204178266000002<MEMO>INTERNET TRANSFER 000000203995;Internet Banking</STMTTRN>
<STMTTRN><TRNTYPE>DEBIT<DTPOSTED>20241010120000.000[-5:EST]<TRNAMT>-120.74<FITID>24284284061323869625000001<MEMO>INTERNET TRANSFER 000000130077;Internet Banking</STMTTRN>
<STMTTRN><TRNTYPE>CREDIT<DTPOSTED>20241010120000.000[-5:EST]<TRNAMT>61.45<FITID>24284284040800698532940000<MEMO>DEPOSIT;CANADA;Electronic Funds Transfer</STMTTRN>
</BANKTRANLIST><LEDGERBAL><BALAMT>4000.99<DTASOF>20241012065958</LEDGERBAL>
<AVAILBAL><BALAMT>3837.24<DTASOF>20241012065958</AVAILBAL>
</STMTRS></STMTTRNRS></BANKMSGSRSV1></OFX>)";

	Parser p;
	BuffInput in(buff, sizeof(buff) - 1);
	Parser::Info info;
	EXPECT_TRUE(p.Parse(in, info));
	EXPECT_DOUBLE_EQ(info.stmt_hdr()("LEDGERBALAMT").Get<double>(), 4000.99);
	EXPECT_EQ(info.stmt_hdr()("LEDGERBALDTASOF").Get<Time>(), Time(2024, 10, 12, 6, 59, 58));
}

TEST(ParserTest, ParseOfx2XmlBomCommentsAndNumericEntities)
{
	std::string buff = "\xEF\xBB\xBF"
R"(<?xml version="1.0" encoding="UTF-8"?>
<!-- generated by bank -->
<?OFX OFXHEADER="200" VERSION="220" SECURITY="NONE" OLDFILEUID="NONE" NEWFILEUID="NONE"?>
<OFX><SIGNONMSGSRSV1><SONRS><STATUS><CODE>0</CODE><SEVERITY>INFO</SEVERITY></STATUS></SONRS></SIGNONMSGSRSV1>
<CREDITCARDMSGSRSV1><CCSTMTTRNRS><TRNUID>0</TRNUID><CCSTMTRS><CURDEF>CAD</CURDEF>
<CCACCTFROM><ACCTID>CARD-9999</ACCTID></CCACCTFROM>
<BANKTRANLIST><DTSTART>20261201</DTSTART><DTEND>20261224</DTEND>
<STMTTRN><TRNTYPE>DEBIT</TRNTYPE><DTPOSTED>20261210120000</DTPOSTED><TRNAMT>-12.34</TRNAMT>
<FITID>FIT-1</FITID><NAME>A&amp;W &#35;123 &#x26; Co&#39;s</NAME><MEMO>CAF&#xC9;
LINE2</MEMO></STMTTRN>
</BANKTRANLIST>
<LEDGERBAL><BALAMT>-12.34</BALAMT><DTASOF>20261224120000</DTASOF></LEDGERBAL>
</CCSTMTRS></CCSTMTTRNRS></CREDITCARDMSGSRSV1></OFX>)";

	Parser p;
	BuffInput in(buff.data(), buff.size());
	Parser::Info info;
	EXPECT_TRUE(p.Parse(in, info));
	EXPECT_FALSE(info.HasError());
	EXPECT_EQ(info.stmt_hdr()("ACCTID").Get<String>(), "CARD-9999");
	EXPECT_EQ(info.stmt_trans().RecordCount(), 1);
	EXPECT_EQ(info.stmt_trans()("NAME").Get<String>(), "A&W #123 & Co's");
	EXPECT_EQ(info.stmt_trans()("MEMO").Get<String>(), "CAF\xC3\x89\nLINE2");
}

TEST(ParserTest, BuffInputHandlesHighBytes)
{
	const char bytes[] = {'A', '\xFF', 'B'};
	BuffInput in(bytes, sizeof(bytes));
	EXPECT_EQ(in.read(), 'A');
	EXPECT_EQ(in.peek(), 0xFF);
	EXPECT_EQ(in.read(), 0xFF);
	EXPECT_EQ(in.read(), 'B');
	EXPECT_EQ(in.read(), EOF);
}

TEST(ParserTest, ParseRogers1224File)
{
	const char* path = "/home/lance/TestData/rogers1224.ofx";
	if(!Upp::FileExists(path))
		GTEST_SKIP();
	Parser p;
	Parser::Info info;
	bool ok = p.Parse(path, info);
	EXPECT_TRUE(ok);
	EXPECT_FALSE(info.HasError());
	EXPECT_EQ(info.stmt_hdr().RecordCount(), 1);
	auto& hdr = info.stmt_hdr();
	hdr.First();
	EXPECT_EQ(TrimBoth(hdr("ACCTID").Get<String>()), "XXXXXXXXXXXX5762");
	EXPECT_EQ(TrimBoth(hdr("CURDEF").Get<String>()), "CAD");
	EXPECT_DOUBLE_EQ(hdr("LEDGERBALAMT").Get<double>(), -2403.62);
	EXPECT_EQ(hdr("LEDGERBALDTASOF").Get<Time>(), Time(2026, 12, 24, 21, 18, 19));

	auto& trn = info.stmt_trans();
	EXPECT_EQ(trn.RecordCount(), 1);
	trn.First();
	EXPECT_EQ(TrimBoth(trn("TRNTYPE").Get<String>()), "DEBIT");
	EXPECT_EQ(trn("DTPOSTED").Get<Time>(), Time(2026, 12, 23, 0, 0, 0));
	EXPECT_DOUBLE_EQ(trn("TRNAMT").Get<double>(), -7.62);
	EXPECT_EQ(TrimBoth(trn("FITID").Get<String>()), "20261223000000D530055134426357800156924229");
	EXPECT_EQ(TrimBoth(trn("NAME").Get<String>()), "COSTCO WHOLESALE W531");
	EXPECT_TRUE(trn("MEMO").IsNull());
}

}
