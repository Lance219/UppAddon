#include "Sqlite.h"
#include <cstring>
#include <memory>
#include <Core/Core.h>

using namespace Upp;

BEGIN_NAMESPACE_LZ
namespace sqlite {
namespace sqlite_detail {

FieldTypeId InferSqliteDeclType(const char* decl)
{
	if(!decl || !*decl)
		return FT_UNKNOWN;
	String u = ToUpper(String(decl));
	if(u.Find("INT") >= 0)
		return FT_INT64;
	if(u.Find("CHAR") >= 0 || u.Find("CLOB") >= 0 || u.Find("TEXT") >= 0)
		return FT_STRING;
	if(u.Find("BLOB") >= 0)
		return FT_BLOB;
	if(u.Find("REAL") >= 0 || u.Find("FLOA") >= 0 || u.Find("DOUB") >= 0 || u.Find("NUM") >= 0 ||
	   u.Find("DEC") >= 0)
		return FT_DOUBLE;
	if(u.Find("BOOL") >= 0)
		return FT_BOOL;
	return FT_UNKNOWN;
}

FieldTypeId SqliteRuntimeTypeToFieldType(int sqliteType) noexcept
{
	switch(sqliteType) {
	case SQLITE_INTEGER: return FT_INT64;
	case SQLITE_FLOAT:   return FT_DOUBLE;
	case SQLITE_BLOB:    return FT_BLOB;
	case SQLITE_TEXT:
	default:             return FT_STRING;
	}
}

String QuoteSqliteIdentifier(const char* name)
{
	if(!name || !*name)
		throw Exc("Missing SQLite identifier");
	String out;
	out.Cat('"');
	for(const char* p = name; *p; ++p) {
		if(*p == '"')
			out.Cat('"');
		out.Cat(*p);
	}
	out.Cat('"');
	return out;
}

String FormatSqliteSqlField(RecordSet& rs, int i)
{
	if(rs(i).IsNull())
		return "NULL";
	String s;
	switch(rs.GetRecordDef().GetFieldDef(i).GetFieldType()) {
	case FT_BIT:
	case FT_BOOL: {
		bool v = false;
		rs(i).Get(v);
		return v ? "1" : "0";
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
		s << "X'" << Upp::HexString(b.Bytes(), int(b.Length())) << '\'';
		break;
	}
	case FT_DATE:
		s << '\'' << FormatDate(rs(i).Get<Date>(), "YYYY-MM-DD") << '\'';
		break;
	case FT_TIME:
		s << '\'' << FormatTime(rs(i).Get<Time>(), "YYYY-MM-DD hh:mm:ss") << '\'';
		break;
	default:
		throw Exc("Unsupported SQLite field type");
	}
	return s;
}

void BindSqliteParams(sqlite3* db, sqlite3_stmt* stmt, const Vector<Value>& params)
{
	const int n = params.GetCount();
	for(int i = 0; i < n; ++i) {
		const int idx = i + 1;
		const Value& v = params[i];
		int rc = SQLITE_OK;
		if(Upp::IsNull(v)) {
			rc = sqlite3_bind_null(stmt, idx);
		}
		else if(v.Is<bool>()) {
			rc = sqlite3_bind_int(stmt, idx, static_cast<bool>(v) ? 1 : 0);
		}
		else if(v.GetType() == INT_V || v.GetType() == INT64_V) {
			rc = sqlite3_bind_int64(stmt, idx, int64(v));
		}
		else if(IsNumber(v)) {
			rc = sqlite3_bind_double(stmt, idx, double(v));
		}
		else if(v.Is<Date>()) {
			String s = FormatDate(Date(v), "YYYY-MM-DD");
			rc = sqlite3_bind_text(stmt, idx, s.Begin(), s.GetCount(), SQLITE_TRANSIENT);
		}
		else if(v.Is<Time>()) {
			String s = FormatTime(Time(v), "YYYY-MM-DD hh:mm:ss");
			rc = sqlite3_bind_text(stmt, idx, s.Begin(), s.GetCount(), SQLITE_TRANSIENT);
		}
		else {
			String s = AsString(v);
			rc = sqlite3_bind_text(stmt, idx, s.Begin(), s.GetCount(), SQLITE_TRANSIENT);
		}
		if(rc != SQLITE_OK)
			throw Exc(sqlite3_errmsg(db));
	}
}

RecordSet ReadStatement(sqlite3* db, sqlite3_stmt* stmt)
{
	RecordSet r;
	if(!stmt)
		return r;

	const int num_cols = sqlite3_column_count(stmt);
	Vector<FieldTypeId> colTypes;
	colTypes.SetCount(num_cols, FT_UNKNOWN);
	for(int i = 0; i < num_cols; ++i)
		colTypes[i] = InferSqliteDeclType(sqlite3_column_decltype(stmt, i));

	bool inited = false;
	auto initSchema = [&](bool hasRow) {
		for(int i = 0; i < num_cols; ++i) {
			FieldTypeId tid = colTypes[i];
			if(tid == FT_UNKNOWN) {
				if(hasRow) {
					int rt = sqlite3_column_type(stmt, i);
					tid = (rt == SQLITE_NULL) ? FT_STRING : SqliteRuntimeTypeToFieldType(rt);
				}
				else {
					tid = FT_STRING;
				}
				colTypes[i] = tid;
			}
			const char* colName = sqlite3_column_name(stmt, i);
			r.AddField(colName ? colName : "", tid);
		}
		if(num_cols > 0)
			r.PhysicalLayout();
		inited = true;
	};

	int code = SQLITE_DONE;
	while((code = sqlite3_step(stmt)) == SQLITE_ROW) {
		if(!inited)
			initSchema(true);

		r.AppendRecord();
		RecordSet::Record rec = r.Row(r.RecordCount() - 1);
		for(int i = 0; i < num_cols; ++i) {
			if(sqlite3_column_type(stmt, i) == SQLITE_NULL)
				continue;
			switch(colTypes[i]) {
			case FT_INT64:
				rec[i].Set(int64(sqlite3_column_int64(stmt, i)));
				break;
			case FT_DOUBLE:
				rec[i].Set(sqlite3_column_double(stmt, i));
				break;
			case FT_BOOL:
				rec[i].Set(sqlite3_column_int(stmt, i) != 0);
				break;
			case FT_BLOB: {
				const void* ptr = sqlite3_column_blob(stmt, i);
				const int len = sqlite3_column_bytes(stmt, i);
				rec[i].Set(Blob(ptr, size_t(len)));
				break;
			}
			default: {
				const unsigned char* txt = sqlite3_column_text(stmt, i);
				const int len = sqlite3_column_bytes(stmt, i);
				rec[i].Set(String(txt ? reinterpret_cast<const char*>(txt) : "", len));
				break;
			}
			}
		}
	}
	if(code != SQLITE_DONE)
		throw Exc(sqlite3_errmsg(db));
	if(!inited && num_cols > 0)
		initSchema(false);
	r.First();
	return r;
}

} // namespace sqlite_detail

Connection::Connection(const char* file, const char* password)
{
	if(sqlite3_open(file, &_db) != SQLITE_OK) {
		String err = "Out of memory";
		if(_db != nullptr) {
			err = sqlite3_errmsg(_db);
			sqlite3_close(_db);
			_db = nullptr;
		}
		throw Exc(err);
	}
	if(password && *password) {
		int rc = sqlite3_key(_db, password, int(std::strlen(password)));
		if(rc != SQLITE_OK) {
			String err = sqlite3_errmsg(_db);
			sqlite3_close(_db);
			_db = nullptr;
			throw Exc(err.IsEmpty() ? "Failed to set SQLite encryption key" : err);
		}
	}
	// Verify readability (fails immediately on wrong key or encrypted DB opened without key).
	char* errMsg = nullptr;
	if(sqlite3_exec(_db, "SELECT count(*) FROM sqlite_master", nullptr, nullptr, &errMsg) != SQLITE_OK) {
		String err = errMsg ? errMsg : sqlite3_errmsg(_db);
		if(errMsg)
			sqlite3_free(errMsg);
		sqlite3_close(_db);
		_db = nullptr;
		throw Exc(err.IsEmpty() ? "Failed to open SQLite database" : err);
	}
}

void Connection::Rekey(const char* newPassword)
{
	if(!_db)
		throw Exc("No SQLite connection");
	bool wasWal = false;
	RecordSet jm;
	if(TryOpen("PRAGMA journal_mode", jm) && !jm.IsEmpty() && !jm(0).IsNull())
		wasWal = ToLower(TrimBoth(jm(0).GetOr(""))) == "wal";
	if(wasWal)
		ExecSQL("PRAGMA journal_mode = DELETE");

	const bool hasKey = newPassword && *newPassword;
	int rc = sqlite3_rekey(_db, hasKey ? newPassword : nullptr,
	                       hasKey ? int(std::strlen(newPassword)) : 0);
	String err;
	if(rc != SQLITE_OK)
		err = sqlite3_errmsg(_db);

	if(wasWal) {
		int ra = 0;
		TryExecSQL("PRAGMA journal_mode = WAL", ra);
	}
	if(rc != SQLITE_OK)
		throw Exc(err.IsEmpty() ? "Failed to rekey SQLite database" : err);
}

int Connection::ExecSQL(const char* sql) const
{
	char* errMsg = nullptr;
	if(!_db || !sql)
		return 0;
	if(SQLITE_OK != sqlite3_exec(_db, sql, nullptr, nullptr, &errMsg)) {
		Exc e(errMsg ? errMsg : sqlite3_errmsg(_db));
		if(errMsg)
			sqlite3_free(errMsg);
		throw e;
	}
	return sqlite3_changes(_db);
}

int Connection::ExecParams(const char* sql, const Vector<Value>& params) const
{
	if(!_db || !sql)
		return 0;
	sqlite3_stmt* stmt = nullptr;
	if(SQLITE_OK != sqlite3_prepare_v2(_db, sql, -1, &stmt, nullptr)) {
		String err = sqlite3_errmsg(_db);
		if(stmt)
			sqlite3_finalize(stmt);
		throw Exc(err.IsEmpty() ? "Error preparing sqlite::Connection::ExecParams()" : err);
	}
	std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> guard(stmt, sqlite3_finalize);
	if(!stmt)
		return 0;
	sqlite_detail::BindSqliteParams(_db, stmt, params);
	int code = sqlite3_step(stmt);
	if(code != SQLITE_DONE && code != SQLITE_ROW)
		throw Exc(sqlite3_errmsg(_db));
	return sqlite3_changes(_db);
}

RecordSet Connection::Open(const char* sql) const
{
	RecordSet r;
	if(_db == nullptr || sql == nullptr)
		return r;

	sqlite3_stmt* stmt = nullptr;
	if(SQLITE_OK != sqlite3_prepare_v2(_db, sql, -1, &stmt, nullptr)) {
		String err = sqlite3_errmsg(_db);
		if(stmt)
			sqlite3_finalize(stmt);
		throw Exc(err.IsEmpty() ? "Error running sqlite::Connection::Open()" : err);
	}
	std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> guard(stmt, sqlite3_finalize);
	return sqlite_detail::ReadStatement(_db, stmt);
}

RecordSet Connection::OpenParams(const char* sql, const Vector<Value>& params) const
{
	RecordSet r;
	if(_db == nullptr || sql == nullptr)
		return r;

	sqlite3_stmt* stmt = nullptr;
	if(SQLITE_OK != sqlite3_prepare_v2(_db, sql, -1, &stmt, nullptr)) {
		String err = sqlite3_errmsg(_db);
		if(stmt)
			sqlite3_finalize(stmt);
		throw Exc(err.IsEmpty() ? "Error running sqlite::Connection::OpenParams()" : err);
	}
	std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> guard(stmt, sqlite3_finalize);
	sqlite_detail::BindSqliteParams(_db, stmt, params);
	return sqlite_detail::ReadStatement(_db, stmt);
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

bool Connection::TryExecSQL(const char* sql, int& rowsAffected) const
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

bool Connection::Save(RecordSet& rs, const char* table, int pkey_index)
{
	if(!table || !*table)
		table = rs.GetName();
	const RecordDef& def = rs.GetRecordDef();
	if(!_db || !*table || rs.Eof() || rs.Bof() || pkey_index < 0 ||
	   pkey_index >= def.GetFieldCount() || def.GetFieldCount() < 2)
		return false;

	try {
		String tbl = sqlite_detail::QuoteSqliteIdentifier(table);
		auto column = [&](int i) {
			return sqlite_detail::QuoteSqliteIdentifier(def.GetFieldDef(i).GetFieldName());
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
				values << sqlite_detail::FormatSqliteSqlField(rs, i);
			}
			sql << ") VALUES (" << values << ") RETURNING " << key;
			auto result = Open(sql);
			if(result.IsEmpty() || result(0).IsNull())
				return false;
			switch(type) {
			case FT_INT16: {
				int16 v = 0;
				result(0).Get(v);
				rs(pkey_index).Set(v);
				break;
			}
			case FT_INT32: {
				int32 v = 0;
				result(0).Get(v);
				rs(pkey_index).Set(v);
				break;
			}
			case FT_INT64: {
				int64 v = 0;
				result(0).Get(v);
				rs(pkey_index).Set(v);
				break;
			}
			case FT_STRING: {
				String v;
				result(0).Get(v);
				rs(pkey_index).Set(v);
				break;
			}
			default:
				return false;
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
			sql << column(i) << '=' << sqlite_detail::FormatSqliteSqlField(rs, i);
		}
		sql << " WHERE " << key << '=' << sqlite_detail::FormatSqliteSqlField(rs, pkey_index);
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

RecordSet Connection::RecordSetFromTable(const char* tbl) const
{
	return Open(String().Cat() << "SELECT * FROM " << sqlite_detail::QuoteSqliteIdentifier(tbl)
	                           << " WHERE 0");
}

bool Connection::TableExists(const char* tblname) const
{
	if(!_db || !tblname)
		return false;
	Vector<Value> params;
	params.Add(ToLower(String(tblname)));
	return OpenParams("SELECT 1 AS cnt FROM sqlite_master WHERE type='table' AND LOWER(name)=?",
	                  params)
	           .RecordCount() != 0;
}

bool Connection::TableHasColumn(const char* tblname, const char* colname) const
{
	if(!_db || !tblname || !colname)
		return false;
	Vector<Value> params;
	params.Add(String(tblname));
	params.Add(ToLower(String(colname)));
	return OpenParams("SELECT 1 AS cnt FROM pragma_table_info(?) WHERE LOWER(name)=?", params)
	           .RecordCount() != 0;
}

void Connection::BeginTrans() { ExecSQL("BEGIN TRANSACTION"); }
void Connection::CommitTrans() { ExecSQL("COMMIT TRANSACTION"); }
void Connection::RollBack() { ExecSQL("ROLLBACK"); }

} // namespace sqlite
END_NAMESPACE
