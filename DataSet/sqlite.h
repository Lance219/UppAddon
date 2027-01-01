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

	// Parameterized query execution (null Value entries bind as SQL NULL).
	RecordSet OpenParams(const char* sql, const Vector<Value>& params) const;
	int ExecParams(const char* sql, const Vector<Value>& params) const;

	bool TryOpen(const char* sql, RecordSet& r) const;
	bool TryExecSQL(const char* sql, int& rowsAffected) const;

	Upp::int64 LastInsertRowId() const noexcept
	{
		return _db == nullptr ? Upp::int64(Upp::Null) : sqlite3_last_insert_rowid(_db);
	}

	bool IsAlive() const noexcept { return _db != nullptr; }
	bool InTransaction() const noexcept
	{
		return _db != nullptr && sqlite3_get_autocommit(_db) == 0;
	}

	const char* ErrorMessage() const noexcept { return _db ? sqlite3_errmsg(_db) : ""; }
	const char* DatabaseName() const noexcept { return _db ? sqlite3_db_filename(_db, "main") : ""; }

	void BeginTrans();
	void CommitTrans();
	void RollBack();

	bool TableExists(const char* tblname);
	bool TableHasColumn(const char* tblname, const char* colname);

private:
	sqlite3* _db = nullptr;
};

} // namespace sqlite
END_NAMESPACE
