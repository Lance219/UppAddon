#include "sqlite.h"
#include <memory>
#include <Core/Core.h>

using namespace Upp;

BEGIN_NAMESPACE_LZ
namespace sqlite {

static FieldTypeId InferSqliteDeclType(const char* decl)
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

static FieldTypeId SqliteRuntimeTypeToFieldType(int sqliteType)
{
	switch(sqliteType) {
	case SQLITE_INTEGER: return FT_INT64;
	case SQLITE_FLOAT:   return FT_DOUBLE;
	case SQLITE_BLOB:    return FT_BLOB;
	case SQLITE_TEXT:
	default:             return FT_STRING;
	}
}

Connection::Connection(const char* file)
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

RecordSet Connection::Open(const char* sql) const
{
	sqlite3_stmt* stmt = nullptr;
	RecordSet r;
	if(_db == nullptr || sql == nullptr)
		return r;

	if(SQLITE_OK != sqlite3_prepare_v2(_db, sql, -1, &stmt, nullptr)) {
		String err = sqlite3_errmsg(_db);
		if(stmt)
			sqlite3_finalize(stmt);
		throw Upp::Exc(err.IsEmpty() ? "Error running sqlite::Connection::Open()" : err);
	}
	std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> guard(stmt, sqlite3_finalize);
	if(!stmt)
		return r;

	const int num_cols = sqlite3_column_count(stmt);
	Vector<FieldTypeId> declTypes;
	declTypes.SetCount(num_cols, FT_UNKNOWN);
	for(int i = 0; i < num_cols; ++i)
		declTypes[i] = InferSqliteDeclType(sqlite3_column_decltype(stmt, i));

	bool inited = false;
	auto initSchema = [&](bool hasRow) {
		for(int i = 0; i < num_cols; ++i) {
			FieldTypeId tid = declTypes[i];
			if(tid == FT_UNKNOWN) {
				if(hasRow) {
					int rt = sqlite3_column_type(stmt, i);
					tid = (rt == SQLITE_NULL) ? FT_STRING : SqliteRuntimeTypeToFieldType(rt);
				}
				else {
					tid = FT_STRING;
				}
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

		r.Append();
		for(int i = 0; i < num_cols; ++i) {
			if(sqlite3_column_type(stmt, i) == SQLITE_NULL)
				continue;
			switch(r.GetRecordDef().GetFieldDef(i).GetFieldType()) {
			case FT_INT64:
				r(i).Set(int64(sqlite3_column_int64(stmt, i)));
				break;
			case FT_DOUBLE:
				r(i).Set(sqlite3_column_double(stmt, i));
				break;
			case FT_BOOL:
				r(i).Set(sqlite3_column_int(stmt, i) != 0);
				break;
			case FT_BLOB:
				r(i).Set(Blob(sqlite3_column_blob(stmt, i), sqlite3_column_bytes(stmt, i)));
				break;
			default:
				r(i).Set(String(reinterpret_cast<const char*>(sqlite3_column_text(stmt, i)),
				                sqlite3_column_bytes(stmt, i)));
				break;
			}
		}
	}
	if(code != SQLITE_DONE)
		throw Exc(sqlite3_errmsg(_db));
	if(!inited && num_cols > 0)
		initSchema(false);
	r.First();
	return r;
}

bool Connection::TableExists(const char* tblname)
{
	if(!_db || !tblname)
		return false;
	return Open(String().Cat() << "SELECT 1 AS cnt FROM sqlite_master "
	                              "WHERE type='table' AND LOWER(name)="
	                           << SqlFieldValue(ToLower(tblname)))
	           .RecordCount() != 0;
}

bool Connection::TableHasColumn(const char* tblname, const char* colname)
{
	if(!_db || !tblname || !colname)
		return false;
	return Open(String().Cat() << "SELECT 1 AS cnt FROM pragma_table_info("
	                           << SqlFieldValue(tblname) << ") WHERE LOWER(name)="
	                           << SqlFieldValue(ToLower(colname)))
	           .RecordCount() != 0;
}

void Connection::BeginTrans() { ExecSQL("BEGIN TRANSACTION"); }
void Connection::CommitTrans() { ExecSQL("COMMIT TRANSACTION"); }
void Connection::RollBack() { ExecSQL("ROLLBACK"); }

}
END_NAMESPACE
