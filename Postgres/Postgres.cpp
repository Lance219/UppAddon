#include <libpq-fe.h>
#include <bit>
#include <cmath>
#include <cstring>
#include <limits>

#include "Postgres.h"

using namespace Upp;

BEGIN_NAMESPACE_LZ
namespace pg {
namespace pg_detail {

constexpr int INV_READ = 0x00040000;

struct PgCol : Moveable<PgCol> {
	int src;
	Oid oid;
	int format;
	FieldTypeId tid;
};

// PostgreSQL numeric values contain a four-word header and base-10000 digits.
double DecodeNumeric(const char* p, int len)
{
	if(len < 8)
		throw Exc("Incomplete PostgreSQL numeric header");
	const int digits = Peek16be(p);
	const int weight = int16(Peek16be(p + 2));
	const int sign = Peek16be(p + 4);
	if(len != 8 + 2 * digits)
		throw Exc("Invalid PostgreSQL numeric length");
	if(sign == 0xc000)
		return std::numeric_limits<double>::quiet_NaN();
	if(sign == 0xd000 || sign == 0xf000)
		return sign == 0xd000 ? std::numeric_limits<double>::infinity()
		                      : -std::numeric_limits<double>::infinity();
	if(digits == 0)
		return 0.0;
	double value = 0.0;
	for(int i = 0; i < digits; ++i)
		value = value * 10000.0 + Peek16be(p + 8 + i * 2);
	const int exp = weight - digits + 1;
	if(exp != 0)
		value *= std::pow(10000.0, exp);
	return sign == 0x4000 ? -value : value;
}

String FormatPgSqlField(RecordSet& rs, int i)
{
	String s;
	if(rs(i).IsNull())
		return "NULL";
	switch(rs.GetRecordDef().GetFieldDef(i).GetFieldType()) {
	case FT_BIT:
	case FT_BOOL: {
		bool v = false;
		rs(i).Get(v);
		return v ? "true" : "false";
	}
	case FT_INT8:
	case FT_INT16:
	case FT_INT32:
	case FT_INT64:
	case FT_UINT8:
	case FT_UINT16:
	case FT_UINT32:
	case FT_UINT64:
	case FT_FLOAT:
	case FT_DOUBLE:
		rs(i).Get(s);
		break;
	case FT_STRING:
		s = sql_quote(rs(i).Get<String>());
		break;
	case FT_BLOB: {
		const Blob& b = rs(i).Get<Blob>();
		s << "decode('" << Upp::HexString(b.Bytes(), int(b.Length())) << "','hex')";
		break;
	}
	case FT_DATE:
		s << '\'' << FormatDate(rs(i).Get<Date>(), "YYYY-MM-DD") << '\'';
		break;
	case FT_TIME:
		s << '\'' << FormatTime(rs(i).Get<Time>(), "YYYY-MM-DD hh:mm:ss") << '\'';
		break;
	default:
		throw Exc("Unsupported PostgreSQL field type");
	}
	return s;
}

String QuotePgIdentifier(PGconn* conn, const char* name)
{
	if(!conn || !name || !*name)
		throw Exc("Missing database connection or identifier");
	char* escaped = PQescapeIdentifier(conn, name, std::strlen(name));
	if(!escaped)
		throw Exc(PQerrorMessage(conn));
	String result = escaped;
	PQfreemem(escaped);
	return result;
}

} // namespace pg_detail

Connection::Result Connection::Exec(const char* sql) const
{
	if(!_conn)
		throw Exc("No PostgreSQL connection");
	PGresult* result = PQexecParams(_conn, sql, 0, nullptr, nullptr, nullptr, nullptr, 1);
	if(!result)
		throw Exc(PQerrorMessage(_conn));
	const auto status = PQresultStatus(result);
	if(status != PGRES_BAD_RESPONSE && status != PGRES_FATAL_ERROR)
		return result;
	Exc error(PQresultErrorMessage(result));
	PQclear(result);
	throw error;
}

Connection::Result Connection::ExecWithParams(const char* sql, const Vector<Value>& params) const
{
	if(!_conn)
		throw Exc("No PostgreSQL connection");
	const int n = params.GetCount();
	Vector<String> storage;
	Vector<const char*> values;
	storage.Reserve(n);
	values.SetCount(n, nullptr);
	for(int i = 0; i < n; ++i) {
		const Value& v = params[i];
		if(Upp::IsNull(v)) {
			values[i] = nullptr;
			continue;
		}
		String& s = storage.Add();
		if(v.Is<bool>())
			s = static_cast<bool>(v) ? "true" : "false";
		else if(v.Is<Date>())
			s = FormatDate(Date(v), "YYYY-MM-DD");
		else if(v.Is<Time>())
			s = FormatTime(Time(v), "YYYY-MM-DD hh:mm:ss");
		else
			s = AsString(v);
		values[i] = s.Begin();
	}
	PGresult* result = PQexecParams(
		_conn, sql, n, nullptr, n > 0 ? values.Begin() : nullptr, nullptr, nullptr, 1);
	if(!result)
		throw Exc(PQerrorMessage(_conn));
	const auto status = PQresultStatus(result);
	if(status != PGRES_BAD_RESPONSE && status != PGRES_FATAL_ERROR)
		return result;
	Exc error(PQresultErrorMessage(result));
	PQclear(result);
	throw error;
}

bool Connection::TryOpen(const char* sql, RecordSet& r) const
{
	String savedName = r.GetName();
	try {
		r = Open(sql);
		if(!savedName.IsEmpty())
			r.SetName(savedName);
	}
	catch(const Exc& e) {
		RLOG(e);
		return false;
	}
	catch(const std::exception& e) {
		RLOG(e.what());
		return false;
	}
	return true;
}

bool Connection::TryExecSQL(const char* sql, int& rowsAffected)
{
	try {
		rowsAffected = ExecSQL(sql);
	}
	catch(const Exc& e) {
		RLOG(e);
		return false;
	}
	catch(const std::exception& e) {
		RLOG(e.what());
		return false;
	}
	return true;
}

void Connection::Result::Clear() noexcept
{
	if(_res) {
		PQclear(_res);
		_res = nullptr;
	}
}

int Connection::Result::Status() const noexcept { return int(PQresultStatus(_res)); }
int Connection::Result::FieldCount() const noexcept { return PQnfields(_res); }
char* Connection::Result::FieldName(int field_index) const noexcept
{
	return PQfname(_res, field_index);
}
int Connection::Result::FieldNumber(const char* fieldName) const noexcept
{
	return PQfnumber(_res, fieldName);
}
int Connection::Result::FieldIndex(const char* fieldName) const noexcept
{
	return FieldNumber(fieldName);
}
int Connection::Result::RowsAffected() const noexcept { return std::atoi(PQcmdTuples(_res)); }
int Connection::Result::RecordCount() const noexcept { return PQntuples(_res); }
char* Connection::Result::GetValue(int row, int col) const noexcept
{
	return PQgetvalue(_res, row, col);
}
bool Connection::Result::IsNull(int row, int col) const noexcept
{
	return PQgetisnull(_res, row, col) == 1;
}

Oid Connection::lo_upload_file(const char* fn)
{
	Result r;
	Oid oid;
	Exec("BEGIN", r);
	oid = ::lo_import(_conn, fn);
	if(oid == InvalidOid) {
		Exec("ROLLBACK", r);
		throw Exc(PQerrorMessage(_conn));
	}
	Exec("COMMIT", r);
	return oid;
}

bool Connection::TableExists(const char* tblname)
{
	if(!tblname)
		return false;
	Vector<Value> params;
	params.Add(String(tblname));
	return OpenParams("SELECT EXISTS ("
	                  "SELECT FROM pg_tables "
	                  "WHERE schemaname = current_schema() AND tablename = $1::text)",
	                  params)(0)
	    .Get<bit>();
}

RecordSet Connection::ListTables() const
{
	return Open("SELECT table_name::text FROM information_schema.tables "
	            "WHERE table_schema=current_schema() AND table_type='BASE TABLE' "
	            "ORDER BY table_name");
}

bool Connection::TableHasColumn(const char* tblname, const char* colname)
{
	if(!tblname || !colname)
		return false;
	Vector<Value> params;
	params.Add(String(tblname));
	params.Add(String(colname));
	return OpenParams("SELECT CAST(count(*) AS INTEGER) FROM information_schema.columns "
	                  "WHERE table_schema=current_schema() AND table_name=$1::text "
	                  "AND column_name=$2::text",
	                  params)(0)
	           .Get<int32>() > 0;
}

RecordSet Connection::Open(const char* sql) const
{
	Result r = Exec(sql);
	if(PQresultStatus(r.GetRes()) != PGRES_TUPLES_OK)
		throw Exc(PQresultErrorMessage(r.GetRes()));
	return r;
}

int Connection::ExecSQL(const char* sql)
{
	Result r = Exec(sql);
	if(PQresultStatus(r.GetRes()) != PGRES_COMMAND_OK)
		throw Exc(PQresultErrorMessage(r.GetRes()));
	return r.RowsAffected();
}

RecordSet Connection::OpenParams(const char* sql, const Vector<Value>& params) const
{
	Result r = ExecWithParams(sql, params);
	if(PQresultStatus(r.GetRes()) != PGRES_TUPLES_OK)
		throw Exc(PQresultErrorMessage(r.GetRes()));
	return r;
}

int Connection::ExecParams(const char* sql, const Vector<Value>& params)
{
	Result r = ExecWithParams(sql, params);
	if(PQresultStatus(r.GetRes()) != PGRES_COMMAND_OK)
		throw Exc(PQresultErrorMessage(r.GetRes()));
	return r.RowsAffected();
}

String Connection::ExportTableDefs()
{
	String s;
	auto r = ListTables();
	while(!r.Eof()) {
		s << ExportTableDef(r(0).Get<String>());
		r.Next();
	}
	return s;
}

String Connection::ExportTableDef(String tbl)
{
	Vector<Value> params;
	params.Add(tbl);

	auto r = OpenParams("SELECT * FROM information_schema.columns "
	                    "WHERE table_schema=current_schema() AND table_name=$1::text "
	                    "ORDER BY ordinal_position",
	                    params);

	VectorMap<String, Tuple<String, String>> forkey;
	RecordSet u = OpenParams(
		R"(SELECT
	tc.table_schema,
	tc.constraint_name,
	tc.table_name,
	kcu.column_name,
	ccu.table_schema AS foreign_table_schema,
	ccu.table_name AS foreign_table_name,
	ccu.column_name AS foreign_column_name
FROM information_schema.table_constraints AS tc
	JOIN information_schema.key_column_usage AS kcu
	  ON tc.constraint_name = kcu.constraint_name
	  AND tc.table_schema = kcu.table_schema
	JOIN information_schema.constraint_column_usage AS ccu
	  ON ccu.constraint_name = tc.constraint_name
	  AND ccu.table_schema = tc.table_schema
WHERE tc.table_schema=current_schema() AND tc.constraint_type = 'FOREIGN KEY'
  AND tc.table_name=$1::text)",
		params);
	while(!u.Eof()) {
		String fld = u(3).Get<String>();
		String ftbl = u(5).Get<String>();
		String ffld = u(6).Get<String>();
		forkey.Add(fld, MakeTuple(ftbl, ffld));
		u.Next();
	}

	auto p = OpenParams(
		R"(SELECT kcu.column_name AS col
FROM information_schema.table_constraints tco
JOIN information_schema.key_column_usage kcu
     ON kcu.constraint_name = tco.constraint_name
     AND kcu.constraint_schema = tco.constraint_schema
     AND kcu.table_name = tco.table_name
WHERE tco.table_schema=current_schema() AND tco.table_name=$1::text
  AND tco.constraint_type = 'PRIMARY KEY'
ORDER BY ordinal_position)",
		params);

	String s;
	if(!r.Eof()) {
		s << "CREATE TABLE " << SqlQuoteIdentifier(tbl) << '(';
		while(!r.Eof()) {
			String col = r["column_name"].Get<String>();
			if(r.RecordNo() != 0)
				s << ',';
			s << '\n' << '\t' << SqlQuoteIdentifier(col) << ' ';
			{
				String type = Filter(r["data_type"].Get<String>(), CharFilterToUpper);
				if(type == "CHARACTER VARYING") {
					type = "VARCHAR";
					if(!r["character_maximum_length"].IsNull())
						type << '(' << r["character_maximum_length"].Get<int32>() << ')';
				}
				else if(type == "NUMERIC" && !r["numeric_precision"].IsNull() &&
				        !r["numeric_scale"].IsNull()) {
					type << '(' << r["numeric_precision"].Get<int32>() << ','
					     << r["numeric_scale"].Get<int32>() << ')';
				}
				s << type;
			}
			if(r["is_nullable"].Get<String>() == "NO")
				s << " NOT NULL";
			if(p.RecordCount() == 1 && col == p(0).Get<String>())
				s << " PRIMARY KEY";
			if(r["is_identity"].Get<String>() == "YES")
				s << " GENERATED " << r["identity_generation"].Get<String>() << " AS IDENTITY";
			int i = forkey.Find(col);
			if(i >= 0)
				s << " REFERENCES " << SqlQuoteIdentifier(forkey[i].a) << '('
				  << SqlQuoteIdentifier(forkey[i].b) << ')';
			r.Next();
		}
		if(p.RecordCount() > 1) {
			s << ",\n\tPRIMARY KEY (";
			while(!p.Eof()) {
				if(p.RecordNo() != 0)
					s << ',';
				s << SqlQuoteIdentifier(p(0).Get<String>());
				p.Next();
			}
			s << ')';
		}
		s << "\n);\n\n";
	}
	return s;
}

Connection::Result::operator RecordSet() const
{
	RecordSet rs;
	AssignTo(rs);
	return rs;
}

void Connection::Result::AssignTo(RecordSet& rs) const
{
	String savedName = rs.GetName();
	rs.Clear();
	rs.SetName(savedName);

	const int fieldCount = FieldCount();
	if(fieldCount == 0)
		return;

	RecordDef rdef;
	Vector<pg_detail::PgCol> cols;
	cols.Reserve(fieldCount);

	for(int i = 0; i < fieldCount; ++i) {
		const Oid oid = PQftype(_res, i);
		const char* fn = PQfname(_res, i);
		FieldTypeId tid;
		switch(oid) {
		case 16:   tid = FT_BIT; break;    // bool
		case 17:   tid = FT_BLOB; break;   // bytea
		case 18:   tid = FT_STRING; break; // "char"
		case 19:   tid = FT_STRING; break; // name
		case 20:   tid = FT_INT64; break;  // int8
		case 21:   tid = FT_INT16; break;  // int2
		case 23:   tid = FT_INT32; break;  // int4
		case 25:   tid = FT_STRING; break; // text
		case 26:   tid = FT_UINT32; break; // oid
		case 114:  tid = FT_STRING; break; // json
		case 700:  tid = FT_FLOAT; break;  // float4
		case 701:  tid = FT_DOUBLE; break; // float8
		case 1042: tid = FT_STRING; break; // bpchar
		case 1043: tid = FT_STRING; break; // varchar
		case 1082: tid = FT_DATE; break;   // date
		case 1114: tid = FT_TIME; break;   // timestamp
		case 1184: tid = FT_TIME; break;   // timestamptz
		case 1700: tid = FT_DOUBLE; break; // numeric
		case 3802: tid = FT_STRING; break; // jsonb
		default:
			LOG(String().Cat() << fn << " of unknown type id " << oid);
			continue;
		}
		cols.Add(pg_detail::PgCol{{}, i, oid, PQfformat(_res, i), tid});
		rdef.Add(fn, tid);
	}
	if(cols.IsEmpty())
		return;
	rs.SetRecordDef(std::move(rdef.PhysicalLayout()));

	const int rowCount = RecordCount();
	if(rowCount > 0)
		rs.Reserve(size_t(rowCount));
	const int outCols = cols.GetCount();

	for(int r = 0; r < rowCount; ++r) {
		rs.AppendRecord();
		RecordSet::Record rec = rs.Row(r);
		for(int c = 0; c < outCols; ++c) {
			const pg_detail::PgCol& col = cols[c];
			if(PQgetisnull(_res, r, col.src))
				continue;
			const char* s = PQgetvalue(_res, r, col.src);

			if(col.format == 1) { // binary
				switch(col.oid) {
				case 16:
					ASSERT(PQgetlength(_res, r, col.src) == 1);
					rec[c].SetBit(*s != 0);
					break;
				case 17:
					rec[c].Set(Blob(s, size_t(PQgetlength(_res, r, col.src))));
					break;
				case 20:
					rec[c].As<int64>() = Peek64be(s);
					rec[c].MarkAsSet();
					break;
				case 21:
					rec[c].As<int16>() = int16(Peek16be(s));
					rec[c].MarkAsSet();
					break;
				case 23:
					rec[c].As<int32>() = Peek32be(s);
					rec[c].MarkAsSet();
					break;
				case 26:
					rec[c].As<uint32>() = uint32(Peek32be(s));
					rec[c].MarkAsSet();
					break;
				case 18:
				case 19:
				case 25:
				case 114:
				case 1042:
				case 1043:
					rec[c].As<String>().Set(s, PQgetlength(_res, r, col.src));
					rec[c].MarkAsSet();
					break;
				case 3802: {
					const int len = PQgetlength(_res, r, col.src);
					if(len >= 1 && s[0] == 1)
						rec[c].As<String>().Set(s + 1, len - 1);
					else
						rec[c].As<String>().Set(s, len);
					rec[c].MarkAsSet();
					break;
				}
				case 700:
					rec[c].As<float>() = std::bit_cast<float>(Peek32be(s));
					rec[c].MarkAsSet();
					break;
				case 701:
					rec[c].As<double>() = std::bit_cast<double>(Peek64be(s));
					rec[c].MarkAsSet();
					break;
				case 1700:
					ASSERT(PQgetlength(_res, r, col.src) % 2 == 0);
					rec[c].As<double>() = pg_detail::DecodeNumeric(s, PQgetlength(_res, r, col.src));
					rec[c].MarkAsSet();
					break;
				case 1082:
					rec[c].As<Date>() = Date(2000, 1, 1) + int32(Peek32be(s));
					rec[c].MarkAsSet();
					break;
				case 1114:
				case 1184: {
					const int64 micros = Peek64be(s);
					const int64 seconds = micros / 1000000 - (micros % 1000000 < 0);
					rec[c].As<Time>() = Time(2000, 1, 1) + seconds;
					rec[c].MarkAsSet();
					break;
				}
				default:
					LOG("UNPROCESSED FIELD ASSIGNMENT in Connection::AssignTo!");
					continue;
				}
			}
			else if(col.tid == FT_TIME) {
				Time t;
				if(Upp::StrToTime(t, s) != nullptr)
					rec[c].Set(t);
			}
			else {
				rec[c].Set(s);
			}
		}
	}
	rs.First();
}

Connection::Connection(const char* conn_str)
	: _conn(PQconnectdb(conn_str))
	, _cancel(nullptr)
{
	if(PQstatus(_conn) != CONNECTION_OK) {
		Exc e(PQerrorMessage(_conn));
		PQfinish(_conn);
		_conn = nullptr;
		throw e;
	}
}

const char* Connection::ErrorMessage() const noexcept { return PQerrorMessage(_conn); }

Oid Connection::lo_import(const char* filename) { return ::lo_import(_conn, filename); }

void Connection::lo_export(Oid oidBlob, const char* filename)
{
	if(-1 == ::lo_export(_conn, oidBlob, filename))
		throw Exc("export oid failed.");
}

int Connection::lo_open(Oid oidBlob) { return ::lo_open(_conn, oidBlob, pg_detail::INV_READ); }

int Connection::lo_close(int fd) { return ::lo_close(_conn, fd); }

int Connection::lo_read(int fd, char* buff, size_t len)
{
	return ::lo_read(_conn, fd, buff, len);
}

int Connection::lo_size(int fd)
{
	int cur = lo_tell(_conn, fd);
	if(cur < 0)
		return -1;
	if(lo_lseek(_conn, fd, 0, SEEK_END) < 0)
		return -1;
	int size = lo_tell(_conn, fd);
	lo_lseek(_conn, fd, cur, SEEK_SET);
	return size;
}

void Connection::SetClientEncoding(const char* encoding)
{
	if(PQsetClientEncoding(_conn, encoding) == -1)
		throw Exc("setClientEncoding failed!");
}

void Connection::Close() noexcept
{
	if(_cancel) {
		PQfreeCancel(_cancel);
		_cancel = nullptr;
	}
	if(_conn) {
		PQfinish(_conn);
		_conn = nullptr;
	}
}

Connection::~Connection()
{
	Close();
}

void Connection::BeginTrans() { (void)Exec("BEGIN"); }

void Connection::CommitTrans()
{
	Result result = Exec("COMMIT");
	if(std::strcmp(PQcmdStatus(result.GetRes()), "COMMIT") != 0)
		throw Exc("PostgreSQL rolled back the transaction");
}

void Connection::RollBack() { (void)Exec("ROLLBACK"); }

bool Connection::IsAlive() const noexcept
{
	return _conn != nullptr && PQstatus(_conn) == CONNECTION_OK;
}

bool Connection::InTransaction() const noexcept
{
	return _conn != nullptr && PQtransactionStatus(_conn) != PQTRANS_IDLE;
}

String Connection::EscapeLiteral(const char* str)
{
	if(!_conn || !str)
		throw Exc("Invalid connection or literal");
	char* p = PQescapeLiteral(_conn, str, std::strlen(str));
	if(!p)
		throw Exc(PQerrorMessage(_conn));
	String s(p);
	PQfreemem(p);
	return s;
}

const char* Connection::DatabaseName() const noexcept { return PQdb(_conn); }
const char* Connection::User() const noexcept { return PQuser(_conn); }
const char* Connection::Password() const noexcept { return PQpass(_conn); }
const char* Connection::Host() const noexcept { return PQhost(_conn); }
const char* Connection::Port() const noexcept { return PQport(_conn); }

bool Connection::SendQuery(const char* command) { return PQsendQuery(_conn, command) == 1; }
Connection::Result Connection::GetResult() { return Result(PQgetResult(_conn)); }
bool Connection::ConsumeInput() { return PQconsumeInput(_conn) == 1; }
bool Connection::IsBusy() { return PQisBusy(_conn) == 1; }

void Connection::Cancel()
{
	if(!_cancel) {
		if((_cancel = PQgetCancel(_conn)) == nullptr)
			return;
	}
	char err[256];
	PQcancel(_cancel, err, sizeof(err));
}

bool Connection::Save(RecordSet& rs, const char* table, int pkey_index)
{
	if(!table || !*table)
		table = rs.GetName();
	const RecordDef& def = rs.GetRecordDef();
	if(!*table || rs.Eof() || rs.Bof() || pkey_index < 0 ||
	   pkey_index >= def.GetFieldCount() || def.GetFieldCount() < 2)
		return false;

	try {
		String tbl = pg_detail::QuotePgIdentifier(_conn, table);
		auto column = [&](int i) {
			return pg_detail::QuotePgIdentifier(_conn, def.GetFieldDef(i).GetFieldName());
		};
		String key = column(pkey_index);
		String sql;
		if(rs(pkey_index).IsNull()) {
			const auto type = def.GetFieldDef(pkey_index).GetFieldType();
			if(type != FT_INT16 && type != FT_INT32 && type != FT_INT64 && type != FT_STRING)
				return false;
			String values;
			sql << "INSERT INTO " << tbl << '(';
			for(int i = 0; i < def.GetFieldCount(); ++i) {
				if(i == pkey_index)
					continue;
				if(!values.IsEmpty()) {
					sql << ',';
					values << ',';
				}
				sql << column(i);
				values << pg_detail::FormatPgSqlField(rs, i);
			}
			sql << ") VALUES (" << values << ") RETURNING " << key;
			auto result = Open(sql);
			if(result.IsEmpty() || result(0).IsNull() ||
			   result.GetRecordDef().GetFieldDef(0).GetFieldType() != type)
				return false;
			switch(type) {
			case FT_INT16:  rs(pkey_index).Set(result(0).Get<int16>()); break;
			case FT_INT32:  rs(pkey_index).Set(result(0).Get<int32>()); break;
			case FT_INT64:  rs(pkey_index).Set(result(0).Get<int64>()); break;
			case FT_STRING: rs(pkey_index).Set(result(0).Get<String>()); break;
			default: return false;
			}
			return true;
		}

		sql << "UPDATE " << tbl << " SET ";
		bool first = true;
		for(int i = 0; i < def.GetFieldCount(); ++i) {
			if(i == pkey_index)
				continue;
			if(!first)
				sql << ',';
			first = false;
			sql << column(i) << '=' << pg_detail::FormatPgSqlField(rs, i);
		}
		sql << " WHERE " << key << '=' << pg_detail::FormatPgSqlField(rs, pkey_index);
		// A stale key must not silently create another record.
		return ExecSQL(sql) == 1;
	}
	catch(const Exc& e) {
		RLOG(e);
		return false;
	}
	catch(const std::exception& e) {
		RLOG(e.what());
		return false;
	}
}

RecordSet Connection::RecordSetFromTable(const char* tbl)
{
	return Open(String().Cat() << "SELECT * FROM " << pg_detail::QuotePgIdentifier(_conn, tbl)
	                           << " WHERE FALSE");
}

} // namespace pg
END_NAMESPACE
