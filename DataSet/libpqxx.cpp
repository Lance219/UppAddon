//---------------------------------------------------------------------------
#include <libpq-fe.h>
#include <bit>
#include <cstring>

constexpr static int INV_WRITE = 0x00020000;
constexpr static int INV_READ  = 0x00040000;

#include "libpqxx.h"

using namespace Upp;

// PostgreSQL numeric values contain a four-word header and base-10000 digits.
static double numeric(const char* p, int len)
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
	double value = 0;
	for(int i = 0; i < digits; ++i)
		value += Peek16be(p + 8 + i * 2) * pow(10000., weight - i);
	return sign == 0x4000 ? -value : value;
}

BEGIN_NAMESPACE_LZ
namespace pg {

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
	catch(Exc& e) {
		RLOG(e);
		return false;
	}
	return true;
}

bool Connection::TryExecSQL(const char* sql, int& rowsAffected)
{
	try {
		rowsAffected = ExecSQL(sql);
	}
	catch(Exc& e) {
		RLOG(e);
		return false;
	}
	return true;
}

void Connection::Result::Clear()
{
	if(_res) {
		PQclear(_res);
		_res = nullptr;
	}
}

int Connection::Result::Status() { return (int)PQresultStatus(_res); }

int Connection::Result::FieldCount() const { return PQnfields(_res); }

char* Connection::Result::FieldName(int field_index) const
{
	return PQfname(_res, field_index);
}

int Connection::Result::FieldNumber(const char* fieldName) const
{
	return PQfnumber(_res, fieldName);
}

int Connection::Result::FieldIndex(const char* fieldName) const
{
	return FieldNumber(fieldName);
}

int Connection::Result::RowsAffected() { return atoi(PQcmdTuples(_res)); }

int Connection::Result::RecordCount() const { return PQntuples(_res); }

char* Connection::Result::GetValue(int row, int col) const
{
	return PQgetvalue(_res, row, col);
}

bool Connection::Result::IsNull(int row, int col) const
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
		Exc e(PQerrorMessage(_conn));
		throw e;
	}
	else {
		Exec("COMMIT", r);
	}
	return oid;
}
// the SQL to check if a table exists (can refine based on this)
/*
SELECT * FROM pg_catalog.pg_class WHERE relkind = 'r' AND
    relname = 't_inventory_item' AND
    pg_catalog.pg_table_is_visible(oid)
*/
bool Connection::TableExists(const char* tblname)
{
	if(!tblname)
		return false;
	String sql = String().Cat() << R"(
		SELECT EXISTS (
			SELECT FROM pg_tables
			WHERE schemaname = current_schema()
			AND tablename = )" << sql_quote(tblname)
	                            << ");";

	return Open(sql)(0).Get<bit>();
}

RecordSet Connection::ListTables() const
{
	return Open("SELECT table_name::text FROM information_schema.tables "
	            "WHERE table_schema=current_schema() AND table_type='BASE TABLE' ORDER BY table_name");
}

bool Connection::TableHasColumn(const char* tblname, const char* colname)
{
	if(!tblname || !colname)
		return false;
	String sql =
		String().Cat()
		<< "SELECT CAST(count(*) AS INTEGER) FROM information_schema.columns "
		   "WHERE table_schema=current_schema() AND table_name="
		<< sql_quote(tblname) << " AND column_name=" << sql_quote(colname);
	return Open(sql)(0).Get<int32>() > 0;
}

RecordSet Connection::Open(const char* sql) const
{
	Result r = Exec(sql);
	ASSERT(PQresultStatus(r.GetRes()) == PGRES_TUPLES_OK);
	return r;
}

int Connection::ExecSQL(const char* sql)
{
	Result r = Exec(sql);
	ASSERT(PQresultStatus(r.GetRes()) == PGRES_COMMAND_OK);
	return r.RowsAffected();
}

RecordSet Connection::OpenParams(const char* sql, const Vector<Value>& params) const
{
	Result r = ExecWithParams(sql, params);
	ASSERT(PQresultStatus(r.GetRes()) == PGRES_TUPLES_OK);
	return r;
}

int Connection::ExecParams(const char* sql, const Vector<Value>& params)
{
	Result r = ExecWithParams(sql, params);
	ASSERT(PQresultStatus(r.GetRes()) == PGRES_COMMAND_OK);
	return r.RowsAffected();
}

// use related metadata to recreate the SQL the creates the tables in the current database
//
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
	String s;
	auto r = Open(String().Cat() << "SELECT * FROM information_schema.columns WHERE table_schema=current_schema() AND table_name="
	                             << sql_quote(tbl) << " order by ordinal_position");

	// refer to https://stackoverflow.com/questions/1152260/how-to-list-table-foreign-keys
	// query to retrieve foreign keys
	//
	// multiple column foreign keys not tested.
	VectorMap<String, Tuple<String, String>> forkey;
	s =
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
WHERE tc.table_schema=current_schema() AND tc.constraint_type = 'FOREIGN KEY' AND tc.table_name=)"
		<< sql_quote(tbl);

	RecordSet u = Open(s);
	s.Clear();
	while(!u.Eof()) {
		String fld = u(3).Get<String>();
		String ftbl = u(5).Get<String>();
		String ffld = u(6).Get<String>();
		forkey.Add(fld, MakeTuple(ftbl, ffld));
		u.Next();
	}
	// refer to https://dataedo.com/kb/query/postgresql/list-all-primary-keys-and-their-columns
	// List all primary keys (PKs) and their columns in PostgreSQL database
	auto p = Open(String().Cat() <<
	              R"(SELECT kcu.column_name AS col
FROM information_schema.table_constraints tco
JOIN information_schema.key_column_usage kcu 
     ON kcu.constraint_name = tco.constraint_name
     AND kcu.constraint_schema = tco.constraint_schema
     AND kcu.table_name = tco.table_name
WHERE tco.table_schema=current_schema() AND tco.table_name=)" << sql_quote(tbl)
	                             <<
	              R"( AND tco.constraint_type = 'PRIMARY KEY'
ORDER BY ordinal_position)");

	if(!r.Eof()) {
		s << "CREATE TABLE " << SqlQuoteIdentifier(tbl) << '(';
		while(!r.Eof()) {
			String col = r["column_name"].Get<String>();
			if(r.RecordNo() != 0)
				s << ',';
			s << '\n';
			s << '\t' << SqlQuoteIdentifier(col) << ' ';
			{
				String type = Filter(r["data_type"].Get<String>(), CharFilterToUpper);
				if(type == "CHARACTER VARYING") {
					type = "VARCHAR";
					if(!r["character_maximum_length"].IsNull())
						type << '(' << r["character_maximum_length"].Get<int32>() << ')';
				}
				else if(type == "NUMERIC" && !r["numeric_precision"].IsNull() && !r["numeric_scale"].IsNull()) {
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
	String name = rs.GetName();
	rs.Clear();
	rs.SetName(name);
	RecordDef rdef;
	Vector<int> columns;
	if(this->N() == 0)
		return;

	for(int i = 0; i < this->N(); ++i) {
		Oid oid = PQftype(_res, i);
		FieldTypeId tid;
		const char* fn = PQfname(_res, i);
		switch(oid) {
		case 16: // boolean
			tid = FT_BIT;
			break;
			// rs.AddField<bit>(fn);
		case 17: // bytea
			tid = FT_BLOB;
			break;
		// 18;"char"
		case 20: //;"int64"
			tid = FT_INT64;
			break;
		case 21: //;"int16"
			tid = FT_INT16;
			break;
		// 22;"int2vector"
		case 23: //"int32"
			tid = FT_INT32;
			break;
		// 24: //"regproc"
		case 19:   // "name"
		case 25:   //"text"
		case 1042: // Char[n]
		case 1043: // varchar
			tid = FT_STRING;
			break;

		// 26: //"oid"
		// 27: //"tid"
		// 28: //"xid"
		// 29: //"cid"
		// 30: //"oidvector"
		// 71: //"pg_type"
		// 75: //"pg_attribute"
		// 81: //"pg_proc"
		// 83: //"pg_class"
		// 142: //"xml"
		// 143: //"_xml"
		// 210: //"smgr"
		// 600: //"point"
		// 601: //"lseg"
		// 602: //"path"
		// 603: //"box"
		// 604: //"polygon"
		// 628: //"line"
		// 629: //"_line"
		// 650: //"cidr"
		// 651: //"_cidr"
		case 700: //"float4"
			tid = FT_FLOAT;
			break;
		case 701:  //"float8"
		case 1700: // numeric
			tid = FT_DOUBLE;
			break;
		// case 702: //"abstime"
		// case 703: //"reltime"
		case 1082: // DATE
			tid = FT_DATE;
			break;
		case 1114: // TIMESTAMP
			tid = FT_TIME;
			break;
		default:
			LOG(String().Cat() << fn << " of unknow type id " << oid);
			continue;
		}
		columns.Add(i);
		rdef.Add(fn, tid);
	}
	if(columns.IsEmpty())
		return;
	rs.SetRecordDef(std::move(rdef.PhysicalLayout()));
	// const_cast<RecordDef&>(rs.GetRecordDef()).PhysicalLayout();
	//
	// DUMP(rs.GetRecordDef()); //works correctly and as expected.

	for(int r = 0; r < this->M(); ++r) {
		rs.Append();
		for(int c = 0; c < (int)rs.GetRecordDef().GetFieldCount(); ++c) {
			const int src = columns[c];
			if(PQgetisnull(_res, r, src))
				continue;
			const char* s = PQgetvalue(_res, r, src);

			if(1 == PQfformat(_res, src) /*binary*/) {
				switch(PQftype(_res, src)) {
				case 16: // boolean // 1 byte for binary boolean value PG
					ASSERT(PQgetlength(_res, r, src) == 1);
					rs(c).SetBit(*s != 0);
					break;
					// rs.AddField<bit>(fn);
				case 17:
					rs(c).Set(Blob(s, PQgetlength(_res, r, src)));
					break;
				// 18;"char"
				// 19;"name"
				case 20: // 64bit integer
					rs(c).As<int64>() = Peek64be(s);
					break;
				case 21: //;"int2"
					rs(c).As<int16>() = int16(Peek16be(s));
					break;
				// 22;"int2vector"
				case 23: //"int4"
					rs(c).As<int32>() = Peek32be(s);
					break;
				// 24: //"regproc"
				case 19:   //"name"
				case 25:   //"text"
				case 1042: // Char[n]
				case 1043: // varchar
					rs(c) = s;
					break;
				//	break;

				// 26: //"oid"
				// 27: //"tid"
				// 28: //"xid"
				// 29: //"cid"
				// 30: //"oidvector"
				// 71: //"pg_type"
				// 75: //"pg_attribute"
				// 81: //"pg_proc"
				// 83: //"pg_class"
				// 142: //"xml"
				// 143: //"_xml"
				// 210: //"smgr"
				// 600: //"point"
				// 601: //"lseg"
				// 602: //"path"
				// 603: //"box"
				// 604: //"polygon"
				// 628: //"line"
				// 629: //"_line"
				// 650: //"cidr"
				// 651: //"_cidr"
				case 700: //"float4"
					rs(c).As<float>() = std::bit_cast<float>(Peek32be(s));
					break;
				case 701: //"float8"
					rs(c).As<double>() = std::bit_cast<double>(Peek64be(s));
					break;
				case 1700: // numeric
					ASSERT(PQgetlength(_res, r, src) % 2 == 0);
					rs(c).As<double>() = numeric(s, PQgetlength(_res, r, src));
					break;
				// case 702: //"abstime"
				// case 703: //"reltime"
				case 1082:
					rs(c).As<Date>() = Date(2000, 1, 1) + int32(Peek32be(s));
					break;
				case 1114: {
					int64 micros = Peek64be(s);
					int64 seconds = micros / 1000000 - (micros % 1000000 < 0);
					rs(c).As<Time>() = Time(2000, 1, 1) + seconds;
					break;
				}
				default:
					LOG("UNPROCESSED FIELD ASSIGNMENT in Connection::AssignTo!");
					continue;
				}
			}
			else if(rs.GetRecordDef().GetFieldDef(c).GetFieldType() == FT_TIME)
				; // rs(c) = ScanTime("ymd", s,Null);
			else
				rs(c) = s;
			rs(c).MarkAsSet();
		} // else
		//	rs[c].SetNull();
	}
	rs.First();
}

Connection::Connection(const char* conn_str)
	: _conn(PQconnectdb(conn_str))
	, _cancel(NULL)
{
	if(PQstatus(_conn) != (int)CONNECTION_OK) {
		Exc e(PQerrorMessage(_conn));
		PQfinish(_conn);
		throw e;
	}
}

// don't free returned pointer.
const char* Connection::ErrorMessage() const { return PQerrorMessage(_conn); }

Oid Connection::lo_import(const char* filename) { return ::lo_import(_conn, filename); }

void Connection::lo_export(Oid oidBlob, const char* filename)
{
	if(-1 == ::lo_export(_conn, oidBlob, filename))
		throw Exc("export oid failed.");
}

int Connection::lo_open(Oid oidBlob) { return ::lo_open(_conn, oidBlob, INV_READ); }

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
	if(strcmp(PQcmdStatus(result.GetRes()), "COMMIT") != 0)
		throw Exc("PostgreSQL rolled back the transaction");
}
void Connection::RollBack() { (void)Exec("ROLLBACK"); }

bool Connection::IsAlive() const
{
	return _conn != nullptr && PQstatus(_conn) == CONNECTION_OK;
}

bool Connection::InTransaction() const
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

const char* Connection::DatabaseName() const { return PQdb(_conn); }
const char* Connection::User() const { return PQuser(_conn); }
const char* Connection::Password() const { return PQpass(_conn); }
const char* Connection::Host() const { return PQhost(_conn); }
const char* Connection::Port() const { return PQport(_conn); }
// asynchronous processing
bool Connection::SendQuery(const char* command) { return PQsendQuery(_conn, command) == 1; }

Connection::Result Connection::GetResult() { return Result(PQgetResult(_conn)); }

bool Connection::ConsumeInput() { return PQconsumeInput(_conn) == 1; }

bool Connection::IsBusy() { return PQisBusy(_conn) == 1; }

void Connection::Cancel()
{
	if(!_cancel) {
		if((_cancel = PQgetCancel(_conn)) == nullptr) {
			return;
		}
	}
	char err[256];
	PQcancel(_cancel, err, 256);
}

static String SqlFieldValue(RecordSet& rs, int i)
{
	String s;
	if(rs(i).IsNull())
		return "NULL";
	switch(rs.GetRecordDef().GetFieldDef(i).GetFieldType()) {
	case FT_BIT:
	case FT_BOOL: {
		bool v;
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
		s << '\'' << FormatDate(rs(i).Get<Date>(), "YYYY-M-D") << '\'';
		break; // Upp::Date
	case FT_TIME:
		s << '\'' << FormatTime(rs(i).Get<Time>(), "YYYY-M-D h:m:s") << '\'';
		break; // Upp::Time
	default:
		throw Exc("Unsupported PostgreSQL field type");
		//	    case FT_BLOB:
		//			break;
		//		case FT_PCHAR:
		//			break; // char *
		//		case FT_VALUE:
		//			break; //u++ value
	}
	return s;
}

static String QuoteIdentifier(PGconn* conn, const char* name)
{
	if(!conn || !name || !*name)
		throw Exc("Missing database connection or identifier");
	char* escaped = PQescapeIdentifier(conn, name, strlen(name));
	if(!escaped)
		throw Exc(PQerrorMessage(conn));
	String result = escaped;
	PQfreemem(escaped);
	return result;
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
		String tbl = QuoteIdentifier(_conn, table);
		auto column = [&](int i) { return QuoteIdentifier(_conn, def.GetFieldDef(i).GetFieldName()); };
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
				values << SqlFieldValue(rs, i);
			}
			sql << ") VALUES (" << values << ") RETURNING " << key;
			auto result = Open(sql);
			if(result.IsEmpty() || result(0).IsNull() ||
			   result.GetRecordDef().GetFieldDef(0).GetFieldType() != type)
				return false;
			switch(type) {
			case FT_INT16: rs(pkey_index).Set(result(0).Get<int16>()); break;
			case FT_INT32: rs(pkey_index).Set(result(0).Get<int32>()); break;
			case FT_INT64: rs(pkey_index).Set(result(0).Get<int64>()); break;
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
			sql << column(i) << '=' << SqlFieldValue(rs, i);
		}
		sql << " WHERE " << key << '=' << SqlFieldValue(rs, pkey_index);
		// A stale key must not silently create another record.
		return ExecSQL(sql) == 1;
	}
	catch(const Exc& e) {
		RLOG(e);
		return false;
	}
}

RecordSet Connection::RecordSetFromTable(const char* tbl)
{
	return Open(String().Cat() << "SELECT * FROM " << QuoteIdentifier(_conn, tbl) << " WHERE FALSE");
}

}
END_NAMESPACE
