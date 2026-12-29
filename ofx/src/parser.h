// internal header (included inside namespace lz::ofx)
struct ParserTestAccess;

class Parser {
public:
	class Input {
	public:
		int skip_spaces()
		{
			int c = peek();
			while(c != EOF && std::isspace(static_cast<unsigned char>(c))) {
				advance();
				c = peek();
			}
			return c;
		}

		virtual int peek() const = 0;
		virtual int read() = 0;
		virtual void advance() = 0;
		virtual long tellg() const = 0;
		virtual void seekg(long pos) = 0;
		virtual ~Input() = default;
	};

	struct Info {
		DataSet ds;

		template <typename... Args>
		void Error(std::format_string<Args...> fmt, Args&&... args);

		bool HasError() const
		{
			return ds.Contains("errors") && ds["errors"].RecordCount() != 0;
		}

		auto& error_table()
		{
			if(!ds.Contains("errors")) {
				auto& e = ds.Add("errors");
				e.AddField("msg", FT_STRING).PhysicalLayout();
				return e;
			}
			return ds["errors"];
		}

		auto& stmt_hdr()
		{
			if(!ds.Contains("stmt_hdr")) {
				auto& m = ds.Add("stmt_hdr");
				m.AddField("CURDEF", FT_STRING)
					.AddField("ACCTID", FT_STRING)
					.AddField("LEDGERBALAMT", FT_DOUBLE)
					.AddField("LEDGERBALDTASOF", FT_TIME)
					.AddField("AVAILBALAMT", FT_DOUBLE)
					.AddField("AVAILBALDTASOF", FT_TIME)
					.PhysicalLayout();
				return m;
			}
			return ds["stmt_hdr"];
		}

		auto& stmt_trans()
		{
			if(!ds.Contains("stmt_trans")) {
				auto& m = ds.Add("stmt_trans");
				m.AddField("TRNTYPE", FT_STRING)
					.AddField("DTPOSTED", FT_TIME)
					.AddField("TRNAMT", FT_DOUBLE)
					.AddField("FITID", FT_STRING)
					.AddField("NAME", FT_STRING)
					.AddField("MEMO", FT_STRING)
					.PhysicalLayout();
				return m;
			}
			return ds["stmt_trans"];
		}
	};

public:
	bool Parse(Input& in, Info& info);
	bool Parse(const char* file, Info& info);

	// Note: if passed-in 'fp' is not stdin, it will be closed after the call.
	bool Parse(FILE* fp, Info& info);

	static Upp::Time ParseOfxTime(std::string_view ofxtime);

private:
	bool ReadHeader(Input& in, Info& info);
	bool ReadKeyValue(Input& in, int key_index, std::string& value);
	bool ParseSGML(Input& in, Info& info);
	std::string ReadValue(Input& in, bool oneline = false);
	std::string ReadOneLineValue(Input& in) { return ReadValue(in, true); }

	bool ReadTag(Input& in, Info& info, int tag_index)
	{
		assert(tag_index >= 0 && tag_index < TagsCount());
		return ReadTag(in, info, tags[tag_index]);
	}
	bool ReadTag(Input& in, Info& info, const char* tag);

	int ReadTag(Input& in, Info& info);
	bool ReadSignOnMsgSRSV1(Input& in, Info& info);
	bool ReadMsgSRSV1(Input& in, Info& info, const char* tag);
	bool ReadBANKTRANLIST(Input& in, Info& info);
	bool SkipToTag(Input& in, const char* tag, bool close = false);
	bool ReadSTMTTRN(Input& in, Info& info);

	constexpr static const char* keys[] = {
		"CHARSET",
		"COMPRESSION",
		"DATA",
		"ENCODING",
		"NEWFILEUID",
		"OFXHEADER",
		"OLDFILEUID",
		"SECURITY",
		"VERSION"
	};
	constexpr static const char* tags[] = {
#include "tags.inc"
	};

	friend struct ParserTestAccess;

public:
	constexpr static int TagsCount() { return static_cast<int>(sizeof(tags) / sizeof(tags[0])); }
	constexpr static int KeysCount() { return static_cast<int>(sizeof(keys) / sizeof(keys[0])); }

	constexpr static int IndexOfKey(std::string_view key)
	{
		auto i = std::lower_bound(keys, keys + KeysCount(), key) - keys;
		return i == KeysCount() || keys[i] != key ? -1 : static_cast<int>(i);
	}

	constexpr static int IndexOfTag(std::string_view tag)
	{
		auto i = std::lower_bound(tags, tags + TagsCount(), tag) - tags;
		return i != TagsCount() && tag == tags[i] ? static_cast<int>(i) : -1;
	}

	constexpr static int IndexOfCloseTag(std::string_view tag)
	{
		auto i = IndexOfTag(tag);
		return -i - 2;
	}
};

class FileInput : public Parser::Input {
public:
	explicit FileInput(FILE* _fp) noexcept
		: fp(_fp)
	{
	}
	explicit FileInput(const char* file);

	FileInput(const FileInput&) = delete;
	FileInput& operator=(const FileInput&) = delete;

	FileInput(FileInput&& rhs) noexcept
		: fp(rhs.fp)
	{
		rhs.fp = nullptr;
	}
	FileInput& operator=(FileInput&& rhs) noexcept
	{
		if(this != &rhs) {
			Close();
			fp = rhs.fp;
			rhs.fp = nullptr;
		}
		return *this;
	}

	int peek() const override
	{
		int c = std::fgetc(fp);
		if(c != EOF)
			std::ungetc(c, fp);
		return c;
	}
	int read() override { return std::fgetc(fp); }
	void advance() override { (void)std::fgetc(fp); }
	long tellg() const override { return std::ftell(fp); }
	void seekg(long pos) override { std::fseek(fp, pos, SEEK_SET); }

	~FileInput() override { Close(); }

	FILE* fp = nullptr;

private:
	void Close() noexcept
	{
		if(fp && fp != stdin) {
			std::fclose(fp);
			fp = nullptr;
		}
	}
};

// Contiguous memory buffer input.
class BuffInput : public Parser::Input {
public:
	BuffInput(const char* buff, std::size_t length)
		: beg(buff)
		, end(buff + length)
		, ptr(buff)
	{
	}

	int peek() const override
	{
		return ptr >= end ? EOF : static_cast<unsigned char>(*ptr);
	}
	int read() override
	{
		return ptr < end ? static_cast<unsigned char>(*ptr++) : EOF;
	}
	void advance() override
	{
		if(ptr < end)
			++ptr;
	}
	long tellg() const override { return static_cast<long>(ptr - beg); }
	void seekg(long pos) override
	{
		assert(pos >= 0 && pos <= end - beg);
		ptr = beg + pos;
	}
	~BuffInput() override = default;

	const char* beg;
	const char* end;
	const char* ptr;
};

inline bool Parser::Parse(const char* file, Info& info)
{
	FileInput in(file);
	return Parse(in, info);
}

inline bool Parser::Parse(FILE* fp, Info& info)
{
	FileInput in(fp);
	return Parse(in, info);
}

template <typename... Args>
void Parser::Info::Error(std::format_string<Args...> fmt, Args&&... args)
{
	std::string s = std::format(fmt, std::forward<Args>(args)...);
	auto& error = error_table();
	error.Append();
	error(0) = s.c_str();
}
