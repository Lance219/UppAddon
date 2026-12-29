#pragma once

#include <plugin/sqlite3/lib/sqlite3mc_amalgamation.h>
#include <DataSet/DataSet.h>

BEGIN_NAMESPACE_LZ
namespace sqlite {

class Connection {
public:
	~Connection()
	{
		if(_db)
			sqlite3_close(_db);
	}
	Connection(const Connection&) = delete;
	Connection& operator=(const Connection&) = delete;
	Connection() = default;

	Connection(Connection&& con) noexcept
		: _db(con._db)
	{
		con._db = nullptr;
	}

	explicit Connection(const char* file);

	Connection& operator=(Connection&& con) noexcept
	{
		if(this != &con) {
			if(_db)
				sqlite3_close(_db);
			_db = con._db;
			con._db = nullptr;
		}
		return *this;
	}

	RecordSet Open(const char* sql) const;
	int ExecSQL(const char* sql) const;

	Upp::int64 LastInsertRowId() const
	{
		return _db == nullptr ? Upp::int64(Upp::Null) : sqlite3_last_insert_rowid(_db);
	}

	const char* ErrorMessage() const { return _db ? sqlite3_errmsg(_db) : ""; }
	const char* DatabaseName() const { return _db ? sqlite3_db_filename(_db, "main") : ""; }

	void BeginTrans();
	void CommitTrans();
	void RollBack();

	bool TableExists(const char* tblname);
	bool TableHasColumn(const char* tblname, const char* colname);

private:
	sqlite3* _db = nullptr;
};

}
END_NAMESPACE
