#include "../ofx.h"
#include <cassert>

namespace lz{

bool Parser::Parse(Parser::Input& in, Parser::Info& info)
{
	if(!ReadHeader(in, info))
	{
		std::string s;

		int c;
		int count=10;
		while( --count!=0 && (c=in.read())!=EOF )
		{
			s += (char)c;
		}
		info.Error("Error reading ofx header:...'{}'", s);
		return false;
	}
	return ParseSGML(in, info);
}

// attempt to read pass the expected tag 'tag', if input has
// something else, the Input 'in' will be significantly restored to
// the state before the failed read.
//
// for example, if input 
// '\n  <OFX>...'
// is passed to this function with 'tag'="STMTTRN"
// false will be returned, input will be
// '<OFX>...'
// i.e. the skipped whitespace is not restored, otherwise the input
// can be used to test for another tag, etc.
//
bool Parser::ReadTag(Input& in, Info&, const char * tag)
{
	assert(IndexOfTag(tag)!=-1);
	if(in.skip_spaces()!='<')
	{
		return false;
	}
	auto pos = in.tellg();
	in.advance(); // read pass '<'
	size_t i=0;
	int c;
	auto taglen = std::string_view(tag).length();
	while( i<taglen && (c=in.peek())==tag[i])
	{
		++i;
		in.advance();
	}
	if(i==taglen) {
		int ch = in.read();
		if(ch == '>')
			return true;
		if(ch != EOF && isspace(ch)) {
			while((ch = in.read()) != EOF && ch != '>')
				;
			if(ch == '>')
				return true;
		}
	}
	
	in.seekg(pos);
	return false;
}

// return -1 on invalid tag
//        [0, tag_count), an open tag with return value as the index
//        other negative value 'r', an close tag with '-r+2' as the index
int  Parser::ReadTag(Input& in, Info&)
{
	std::string tag;
	bool close = false;
	
	if(in.skip_spaces()!='<')
	{
		return -1;
	}
	in.advance(); // read pass '<'
	if(in.peek()=='/'){
		close = true;
		in.advance();
	}
	
	int c;
	while( (c=in.read())!=EOF && c!='>' && !isspace(c) )
	{
		tag += (char)c;
	}
	while(c!=EOF && c!='>')
	{
		c = in.read();
	}
	if(c!='>')
		return -1;
	
	int index = IndexOfTag(tag.c_str());
	return index == -1 ? -1 : close ? -index-2 : index;
}

// for now, we skip this segment. 
// DTSERVER, FID may be interesting to have
//
bool Parser::ReadSignOnMsgSRSV1(Input& in, Info&)
{
	return SkipToTag(in, "SIGNONMSGSRSV1", true);
}

static std::string DecodeXmlEntities(const std::string& src)
{
	if(src.find('&') == std::string::npos)
		return src;
	std::string out;
	out.reserve(src.size());
	for(size_t i = 0; i < src.size(); ++i) {
		if(src[i] == '&') {
			auto semi = src.find(';', i + 1);
			if(semi != std::string::npos && semi - i <= 8) {
				std::string_view ent(src.data() + i + 1, semi - i - 1);
				if(ent == "amp")       { out += '&';  i = semi; continue; }
				if(ent == "lt")        { out += '<';  i = semi; continue; }
				if(ent == "gt")        { out += '>';  i = semi; continue; }
				if(ent == "quot")      { out += '"';  i = semi; continue; }
				if(ent == "apos")      { out += '\''; i = semi; continue; }
			}
		}
		out += src[i];
	}
	return out;
}

std::string Parser::ReadValue(Input& in, bool oneline)
{
	std::string s;
	int c;
	while( (c=in.peek())!=EOF && c!='<' )
	{
		in.advance();
		if(c == '\r')
			continue;
		if(oneline && c=='\n')
			break;
		s += (char)c;
	}
	return DecodeXmlEntities(s);
}

// we only take information that we are interested in
//
bool Parser::ReadMsgSRSV1(Input& in, Info& info, const char * tag)
{
	Enter _(false);
	if( !SkipToTag(in, "CURDEF") )
	{
		info.Error("Expecting <{}>", "CURDEF");
		return false;
	}
	_.Log("1");
	auto& r = info.stmt_hdr().Append();
	r("CURDEF")=ReadOneLineValue(in).c_str();
	_.Log("2");
	if( !SkipToTag(in, "ACCTID") )
	{
		info.Error("Expecting <{}>", "ACCTID");
		return false;
	}
	
	r("ACCTID")=ReadOneLineValue(in).c_str();
	_.Log("------");
	_.Log("{}", (const char*)r("ACCTID").Get<String>());
	_.Log("3");
	if( !ReadBANKTRANLIST(in, info) )
	{
		info.Error("Error while parsing <{0}>...</{0}>.", "BANKTRANLIST");
		return false;
	}
	auto read_balance = [&](const char* bal_tag, const char* amt_col, const char* dt_col) {
		if(!ReadTag(in, info, bal_tag))
			return;
		const int close_bal = IndexOfCloseTag(bal_tag);
		while(in.skip_spaces() == '<') {
			int t = ReadTag(in, info);
			if(t == close_bal)
				break;
			if(t == IndexOfTag("BALAMT"))
				r(amt_col) = ReadOneLineValue(in).c_str();
			else if(t == IndexOfTag("DTASOF"))
				r(dt_col) = ReadOneLineValue(in).c_str();
			else if(t == -1)
				ReadValue(in, false);
		}
	};
	_.Log("4");
	read_balance("LEDGERBAL", "LEDGERBALAMT", "LEDGERBALDTASOF");
	_.Log("5");
	read_balance("AVAILBAL", "AVAILBALAMT", "AVAILBALDTASOF");
	// DO WE WANT TO VALIDATE THE INPUT?
	_.Log("6");
	
	return SkipToTag(in, tag, true);
}

// actually, skip input until the desired tag is read or EOF
//
bool Parser::SkipToTag(Input& in, const char * tag, bool close)
{
	int c;
	assert(IndexOfTag(tag)!=-1);
	while( (c=in.read())!=EOF)
	{
		if(c=='<')
		{
			if(close && (c=in.read()) != '/')
			{
				continue;
			}
			size_t i = 0;
			while( i<std::string_view(tag).length() && (c=in.read())==tag[i] )
			{
				++i;
			}
			if(i==std::string_view(tag).length() && in.read()=='>' )
				return true;
		}
	}
	return false;
}

// it seems we don't need tag_stack with this way of parsing
// we will skip this one. Note we skip to the open tag <BANKTRANLIST>
//
bool Parser::ReadBANKTRANLIST(Input& in, Info& info)
{
	Enter _(false);
	if(! SkipToTag(in, "BANKTRANLIST"))
	{
		info.Error("Expecting <{}>","BANKTRANLIST");
		return false;
	}
	_.Log("1");
	const int close_list = IndexOfCloseTag("BANKTRANLIST");
	const int open_trn = IndexOfTag("STMTTRN");
	while(in.skip_spaces() == '<')
	{
		int tag = ReadTag(in, info);
		if(tag == close_list)
			return true;
		if(tag == open_trn)
		{
			_.Log("2");
			if(!ReadSTMTTRN(in, info))
				return false;
		}
		else
		{
			// Skip <DTSTART>, </DTSTART>, <DTEND>, </DTEND>, or any other header/unknown value.
			ReadValue(in, false);
		}
	}
	return false;
}

// we just past the open tag <STMTTRN>
// 
bool Parser::ReadSTMTTRN(Input& in, Info& info)
{
	int tag;
	Enter _(false);
	auto& r = info.stmt_trans().Append();
	_.DumP(IndexOfCloseTag("STMTTRN"));
	while(in.skip_spaces() == '<')
	{
		tag = ReadTag(in, info);
		if(tag == -1) {
			// Skip value of unknown/unsupported tag (e.g. <CHECKNUM>, <REFNUM>, <SIC>)
			ReadValue(in, false);
			continue;
		}
		if(tag>=0)
			_.Log("{}", tags[tag]);
		else
			_.Log("{}close {}", tag, tags[-tag-2]);
		
		switch(tag)
		{
		case IndexOfTag("TRNTYPE"):
		case IndexOfTag("DTPOSTED"):
		case IndexOfTag("TRNAMT"):
		case IndexOfTag("FITID"):
		case IndexOfTag("NAME"):
		case IndexOfTag("MEMO"):
			r(tags[tag])=ReadOneLineValue(in).c_str();
			break;
		case IndexOfCloseTag("STMTTRN"):
			return true;
		}
	}
	_.Log("ReadSTMTTRN false");
	return false;
}


bool Parser::ParseSGML(Input& in, Info& info)
{
	Enter _(true);
	
	if(!ReadTag(in, info, "OFX")){
		info.Error("Expecting openning tag <OFX>");
		return false;
	}
	info.tag_stack.push_back(IndexOfTag("OFX"));
	
	int tag;
	while(in.skip_spaces() == '<')
	{
		tag = ReadTag(in, info);
		if(tag == -1)
		{
			ReadValue(in, false);
			continue;
		}
		switch(tag)
		{
		case IndexOfTag("SIGNONMSGSRSV1"):
			info.tag_stack.push_back(IndexOfTag("SIGNONMSGSRSV1"));
			if(!ReadSignOnMsgSRSV1(in, info))
			{
				info.Error("Error parsing <{}>.", tags[IndexOfTag("SIGNONMSGSRSV1")]);
				return false;
			}
			break;
		case IndexOfTag("CREDITCARDMSGSRSV1"):
		case IndexOfTag("BANKMSGSRSV1"):
//			LOG("ParseSGML - xxx MSGSRSV1");
			_.Log("ParseSGML - xxx MSGSRSV1");
			//info.tag_stack.push_back(tag);
			if(!ReadMsgSRSV1(in, info,tags[tag]))
			{
				info.Error("Error parsing <{}.>", tags[tag]);
				return false;
			}
			_.Log("ParseSGML - xxx MSGSRSV1 OK");
//			LOG("ParseSGML - xxx MSGSRSV1 OK");
			break;
//			info.tag_stack.push_back(IndexOfTag("BANKMSGSRSV1"));
//			if(!ReadBANKMSGSRSV1(in, info))
//			{
//				info.Error("Error parsing <{}.>", tags[IndexOfTag("BANKMSGSRSV1")]);
//				return false;
//			}
//			break;
		case IndexOfCloseTag("OFX"):
			return true;
		}
	}
	return false; // we ignore contents after </ofx> if any
}

// return true on successfully reading the key:value pair
//
// this func doesn't know and care if value is empty or valid
//
bool Parser::ReadKeyValue(Input& in, int key_index, std::string& value)
{
	unsigned i = 0;
	int c;
	std::string_view key(keys[key_index]);
	while(i<key.length() && (c = in.peek()) == key[i]){
		++i; in.advance();
	}
	
	if( i==key.length() && in.peek()==':') // successfully read key,
	{
		in.advance();
		value.clear();
		while( (c=in.read()) != EOF && c!='\n' )
			if(c != '\r')
				value += (char)c;
		return true;
	}
	return false;
}

// return true if no errors are encountered, including no header at all
//
// return false on error
//
bool Parser::ReadHeader(Input& in, Info& info)
{
	unsigned i=0;
	int c;

	// Skip optional UTF-8 BOM.
	if(in.peek() == 0xEF) {
		auto pos = in.tellg();
		int b1 = in.read(), b2 = in.read(), b3 = in.read();
		if(!(b1 == 0xEF && b2 == 0xBB && b3 == 0xBF))
			in.seekg(pos);
	}
	
	// we first check if the input is headerless or XML-style (OFX 2.x),
	// in which case the first nonblank character is '<'
	while( (c=in.peek())!=EOF && isspace(c) )
	{
		++i;
		in.advance();
	}
	
	if(c=='<') {
		// Skip XML / OFX 2.x processing instructions (<?xml ...?>, <?OFX ...?>) and comments.
		while(in.skip_spaces() == '<') {
			auto pos = in.tellg();
			in.advance();
			int next = in.peek();
			if(next == '?') {
				in.advance();
				int prev = 0;
				while((c = in.read()) != EOF) {
					if(prev == '?' && c == '>')
						break;
					prev = c;
				}
			}
			else {
				in.seekg(pos);
				break;
			}
		}
		return true;
	}
	if(i!=0) // we expect the input starts with OFXHEADER:, not space
		return false;

	std::string value;
	// actually reading header
	int indexes[]={IndexOfKey("OFXHEADER"), IndexOfKey("DATA"),
		IndexOfKey("VERSION"), IndexOfKey("SECURITY"), IndexOfKey("ENCODING"),
		IndexOfKey("CHARSET"),IndexOfKey("COMPRESSION"),IndexOfKey("OLDFILEUID")
		,IndexOfKey("NEWFILEUID")
	};
	
	RecordSet hdr;
	for(int i = 0; i<int(std::size(indexes)); ++i)
		hdr.AddField(keys[indexes[i]], FT_STRING);
	hdr.PhysicalLayout().Append();
	
	for(int i = 0; i<int(std::size(indexes)); ++i){
		if(!ReadKeyValue(in, indexes[i], value))
			return false;
		hdr(i).Set(value.c_str());
	}
	info.ds.Add(std::move(hdr),"header");
	return true;
}

//
//int get_id(Parser::Input& in)
//{
//	return -1;
//}


FileInput::FileInput(const char * file)
{
	fp = fopen(file, "r");
	if( fp == nullptr ){
		char buff[100];
		snprintf(buff, sizeof(buff), "Unable to open file '%s': %s\n",
			file, strerror(errno));
		throw std::runtime_error(buff);
	}
}
	
}
