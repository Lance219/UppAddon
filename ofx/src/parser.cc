#include "../ofx.h"

namespace lz {

// Parses OFX timestamps like "20241101000000.000[-5:EDT]", "20241012065958", or "20241012".
Upp::Time Parser::ParseOfxTime(std::string_view s)
{
	auto readint = [](const char*& beg, int len, int& v) {
		auto r = std::from_chars(beg, beg + len, v);
		beg += len;
		return r.ec == std::errc{} && r.ptr == beg;
	};

	if(auto v = s.find_first_not_of("\t \r\n"); v != s.npos)
		s.remove_prefix(v);
	else
		return Upp::Null;

	if(auto v = s.find_first_of(". [\r\n"); v != s.npos)
		s.remove_suffix(s.size() - v);

	if(s.length() != 14 && s.length() != 8)
		return Upp::Null;
	if(s.find_first_not_of("0123456789") != s.npos)
		return Upp::Null;

	int y = 0, m = 0, d = 0, h = 0, min = 0, sec = 0;
	const char* p = s.data();
	if(!readint(p, 4, y) || !readint(p, 2, m) || !readint(p, 2, d))
		return Upp::Null;
	if(s.length() == 14) {
		if(!readint(p, 2, h) || !readint(p, 2, min) || !readint(p, 2, sec))
			return Upp::Null;
	}
	Upp::Time t(y, m, d, h, min, sec);
	return t.IsValid() ? t : Upp::Time(Upp::Null);
}

bool Parser::Parse(Parser::Input& in, Parser::Info& info)
{
	if(!ReadHeader(in, info)) {
		std::string s;
		int c;
		for(int count = 0; count < 10 && (c = in.read()) != EOF; ++count)
			s += static_cast<char>(c);
		info.Error("Error reading ofx header:...'{}'", s);
		return false;
	}
	return ParseSGML(in, info);
}

bool Parser::ReadTag(Input& in, Info&, const char* tag)
{
	assert(IndexOfTag(tag) != -1);
	if(in.skip_spaces() != '<')
		return false;
	auto pos = in.tellg();
	in.advance();
	size_t i = 0;
	auto taglen = std::string_view(tag).length();
	while(i < taglen && in.peek() == static_cast<unsigned char>(tag[i])) {
		++i;
		in.advance();
	}
	if(i == taglen) {
		int ch = in.read();
		if(ch == '>')
			return true;
		if(ch != EOF && std::isspace(static_cast<unsigned char>(ch))) {
			while((ch = in.read()) != EOF && ch != '>')
				;
			if(ch == '>')
				return true;
		}
	}

	in.seekg(pos);
	return false;
}

int Parser::ReadTag(Input& in, Info&)
{
	std::string tag;
	bool close = false;

	if(in.skip_spaces() != '<')
		return -1;
	in.advance();
	if(in.peek() == '/') {
		close = true;
		in.advance();
	}

	int c;
	while((c = in.read()) != EOF && c != '>' && !std::isspace(static_cast<unsigned char>(c)))
		tag += static_cast<char>(c);
	while(c != EOF && c != '>')
		c = in.read();
	if(c != '>')
		return -1;

	int index = IndexOfTag(tag);
	return index == -1 ? -1 : close ? -index - 2 : index;
}

bool Parser::ReadSignOnMsgSRSV1(Input& in, Info&)
{
	return SkipToTag(in, "SIGNONMSGSRSV1", true);
}

static void AppendUtf8(std::string& out, unsigned cp)
{
	if(cp == 0 || cp > 0x10FFFFu)
		return;
	if(cp < 0x80u) {
		out += static_cast<char>(cp);
	}
	else if(cp < 0x800u) {
		out += static_cast<char>(0xC0u | (cp >> 6));
		out += static_cast<char>(0x80u | (cp & 0x3Fu));
	}
	else if(cp < 0x10000u) {
		out += static_cast<char>(0xE0u | (cp >> 12));
		out += static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu));
		out += static_cast<char>(0x80u | (cp & 0x3Fu));
	}
	else {
		out += static_cast<char>(0xF0u | (cp >> 18));
		out += static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu));
		out += static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu));
		out += static_cast<char>(0x80u | (cp & 0x3Fu));
	}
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
			if(semi != std::string::npos && semi - i <= 10) {
				std::string_view ent(src.data() + i + 1, semi - i - 1);
				if(ent == "amp")       { out += '&';  i = semi; continue; }
				if(ent == "lt")        { out += '<';  i = semi; continue; }
				if(ent == "gt")        { out += '>';  i = semi; continue; }
				if(ent == "quot")      { out += '"';  i = semi; continue; }
				if(ent == "apos")      { out += '\''; i = semi; continue; }
				if(ent.size() >= 2 && ent[0] == '#') {
					unsigned cp = 0;
					int base = 10;
					std::string_view num = ent.substr(1);
					if(!num.empty() && (num[0] == 'x' || num[0] == 'X')) {
						base = 16;
						num.remove_prefix(1);
					}
					if(!num.empty()) {
						auto r = std::from_chars(num.data(), num.data() + num.size(), cp, base);
						if(r.ec == std::errc{} && r.ptr == num.data() + num.size() && cp > 0) {
							AppendUtf8(out, cp);
							i = semi;
							continue;
						}
					}
				}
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
	while((c = in.peek()) != EOF && c != '<') {
		in.advance();
		if(c == '\r')
			continue;
		if(oneline && c == '\n')
			break;
		s += static_cast<char>(c);
	}
	while(!s.empty() && s.back() == '\n')
		s.pop_back();
	return DecodeXmlEntities(s);
}

bool Parser::ReadMsgSRSV1(Input& in, Info& info, const char* tag)
{
	if(!SkipToTag(in, "CURDEF")) {
		info.Error("Expecting <{}>", "CURDEF");
		return false;
	}
	auto& r = info.stmt_hdr().Append();
	r("CURDEF") = ReadOneLineValue(in).c_str();

	if(!SkipToTag(in, "ACCTID")) {
		info.Error("Expecting <{}>", "ACCTID");
		return false;
	}
	r("ACCTID") = ReadOneLineValue(in).c_str();

	if(!ReadBANKTRANLIST(in, info)) {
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
				r(dt_col) = ParseOfxTime(ReadOneLineValue(in));
			else if(t == -1)
				ReadValue(in, false);
		}
	};
	read_balance("LEDGERBAL", "LEDGERBALAMT", "LEDGERBALDTASOF");
	read_balance("AVAILBAL", "AVAILBALAMT", "AVAILBALDTASOF");

	return SkipToTag(in, tag, true);
}

bool Parser::SkipToTag(Input& in, const char* tag, bool close)
{
	assert(IndexOfTag(tag) != -1);
	const std::string_view tv(tag);
	int c = in.read();
	while(c != EOF) {
		if(c == '<') {
			c = in.read();
			if(close) {
				if(c != '/')
					continue; // re-check c in case c == '<'
				c = in.read();
			}
			size_t i = 0;
			while(i < tv.length() && c == static_cast<unsigned char>(tv[i])) {
				++i;
				c = in.read();
			}
			if(i == tv.length()) {
				while(c != EOF && std::isspace(static_cast<unsigned char>(c)))
					c = in.read();
				if(c == '>')
					return true;
			}
			continue; // re-check c in case mismatch happened on '<'
		}
		c = in.read();
	}
	return false;
}

bool Parser::ReadBANKTRANLIST(Input& in, Info& info)
{
	if(!SkipToTag(in, "BANKTRANLIST")) {
		info.Error("Expecting <{}>", "BANKTRANLIST");
		return false;
	}
	const int close_list = IndexOfCloseTag("BANKTRANLIST");
	const int open_trn = IndexOfTag("STMTTRN");
	while(in.skip_spaces() == '<') {
		int tag = ReadTag(in, info);
		if(tag == close_list)
			return true;
		if(tag == open_trn) {
			if(!ReadSTMTTRN(in, info))
				return false;
		}
		else {
			ReadValue(in, false);
		}
	}
	return false;
}

bool Parser::ReadSTMTTRN(Input& in, Info& info)
{
	auto& r = info.stmt_trans().Append();
	while(in.skip_spaces() == '<') {
		int tag = ReadTag(in, info);
		if(tag == -1) {
			ReadValue(in, false);
			continue;
		}
		switch(tag) {
		case IndexOfTag("DTPOSTED"):
			r("DTPOSTED") = ParseOfxTime(ReadOneLineValue(in));
			break;
		case IndexOfTag("TRNTYPE"):
		case IndexOfTag("TRNAMT"):
		case IndexOfTag("FITID"):
		case IndexOfTag("NAME"):
		case IndexOfTag("MEMO"):
			r(tags[tag]) = ReadValue(in, false).c_str();
			break;
		case IndexOfCloseTag("STMTTRN"):
			return true;
		}
	}
	return false;
}

bool Parser::ParseSGML(Input& in, Info& info)
{
	if(!ReadTag(in, info, "OFX")) {
		info.Error("Expecting opening tag <OFX>");
		return false;
	}

	while(in.skip_spaces() == '<') {
		int tag = ReadTag(in, info);
		if(tag == -1) {
			ReadValue(in, false);
			continue;
		}
		switch(tag) {
		case IndexOfTag("SIGNONMSGSRSV1"):
			if(!ReadSignOnMsgSRSV1(in, info)) {
				info.Error("Error parsing <{}>.", tags[IndexOfTag("SIGNONMSGSRSV1")]);
				return false;
			}
			break;
		case IndexOfTag("CREDITCARDMSGSRSV1"):
		case IndexOfTag("BANKMSGSRSV1"):
			if(!ReadMsgSRSV1(in, info, tags[tag])) {
				info.Error("Error parsing <{}>.", tags[tag]);
				return false;
			}
			break;
		case IndexOfCloseTag("OFX"):
			return true;
		}
	}
	return false;
}

bool Parser::ReadKeyValue(Input& in, int key_index, std::string& value)
{
	unsigned i = 0;
	int c;
	std::string_view key(keys[key_index]);
	while(i < key.length() && in.peek() == static_cast<unsigned char>(key[i])) {
		++i;
		in.advance();
	}

	if(i == key.length() && in.peek() == ':') {
		in.advance();
		value.clear();
		while((c = in.read()) != EOF && c != '\n')
			if(c != '\r')
				value += static_cast<char>(c);
		return true;
	}
	return false;
}

bool Parser::ReadHeader(Input& in, Info& info)
{
	unsigned i = 0;
	int c;

	// Skip optional UTF-8 BOM.
	if(in.peek() == 0xEF) {
		auto pos = in.tellg();
		int b1 = in.read(), b2 = in.read(), b3 = in.read();
		if(!(b1 == 0xEF && b2 == 0xBB && b3 == 0xBF))
			in.seekg(pos);
	}

	while((c = in.peek()) != EOF && std::isspace(static_cast<unsigned char>(c))) {
		++i;
		in.advance();
	}

	if(c == '<') {
		// Skip XML / OFX 2.x processing instructions (<?...?>) and comments (<!--...-->).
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
			else if(next == '!') {
				in.advance();
				if(in.read() == '-' && in.read() == '-') {
					int p1 = 0, p2 = 0;
					while((c = in.read()) != EOF) {
						if(p1 == '-' && p2 == '-' && c == '>')
							break;
						p1 = p2;
						p2 = c;
					}
				}
				else {
					in.seekg(pos);
					break;
				}
			}
			else {
				in.seekg(pos);
				break;
			}
		}
		return true;
	}
	if(i != 0)
		return false;

	// Parse OFX 1.x header lines (flexible key order).
	RecordSet hdr;
	for(int k = 0; k < KeysCount(); ++k)
		hdr.AddField(keys[k], FT_STRING);
	hdr.PhysicalLayout().Append();

	int readCount = 0;
	while((c = in.peek()) != EOF && c != '<') {
		if(c == '\r' || c == '\n') {
			in.advance();
			if(readCount > 0)
				break;
			continue;
		}
		std::string keyName;
		while((c = in.peek()) != EOF && c != ':' && c != '\n' && c != '\r') {
			keyName += static_cast<char>(c);
			in.advance();
		}
		if(c != ':')
			return false;
		in.advance();
		std::string value;
		while((c = in.read()) != EOF && c != '\n')
			if(c != '\r')
				value += static_cast<char>(c);
		int ki = IndexOfKey(keyName);
		if(ki >= 0) {
			hdr(ki).Set(value.c_str());
			++readCount;
		}
	}
	if(readCount == 0)
		return false;
	info.ds.Add(std::move(hdr), "header");
	return true;
}

FileInput::FileInput(const char* file)
{
	fp = std::fopen(file, "rb");
	if(fp == nullptr) {
		throw std::runtime_error(
			std::format("Unable to open file '{}': {}", file ? file : "(null)", std::strerror(errno)));
	}
}

}
