#pragma once

#include <stdexcept>
#include <Core/Core.h>
#include <DataSet/DataSet.h>

extern "C" {
typedef struct pg_result PGresult;
typedef struct pg_conn PGconn;
typedef struct pg_cancel PGcancel;
typedef unsigned int Oid;
}

BEGIN_NAMESPACE_LZ
namespace pg {

/* Wraps PGconn */
class Connection {
private:
	/* Wraps PGresult */
	class Result {
		friend class Connection;

	public:
		Result(PGresult* r = nullptr) noexcept
			: _res(r)
		{
		}
		~Result() { Clear(); }
		Result(Result&& rhs) noexcept
			: _res(rhs._res)
		{
			rhs._res = nullptr;
		}

		Result& operator=(Result&& rhs) noexcept
		{
			if(this != &rhs) {
				Clear();
				Upp::Swap(_res, rhs._res);
			}
			return *this;
		}

		Result(const Result&) = delete;
		Result& operator=(const Result&) = delete;

		void Clear() noexcept;
		int Status() const noexcept;
		int FieldCount() const noexcept;
		char* FieldName(int field_index) const noexcept;
		int FieldNumber(const char* fieldName) const noexcept;
		int FieldIndex(const char* fieldName) const noexcept;
		int RowsAffected() const noexcept;
		int N() const noexcept { return FieldCount(); }
		int RecordCount() const noexcept;
		int M() const noexcept { return RecordCount(); }
		char* GetValue(int row, int col) const noexcept;
		char* operator()(int row, int col) const noexcept { return GetValue(row, col); }
		char* operator()(int row, const char* fldName) const { return GetValue(row, fldName); }

		char* GetValue(int row, const char* fieldName) const
		{
			int col = FieldNumber(fieldName);
			if(col == -1)
				throw Upp::Exc("Specified field name not found");
			return GetValue(row, col);
		}

		bool IsNull(int row, int col) const noexcept;

		bool IsNull(int row, const char* fieldName) const
		{
			int col = FieldIndex(fieldName);
			if(col == -1)
				throw Upp::Exc("field name not present");
			return IsNull(row, col);
		}

	private:
		void Set(PGresult* res) noexcept
		{
			Clear();
			_res = res;
		}

		operator RecordSet() const;
		void AssignTo(RecordSet& rs) const;

		PGresult* GetRes() noexcept { return _res; }
		const PGresult* GetRes() const noexcept { return _res; }

		PGresult* _res = nullptr;
	};

public:
	Connection() = default;
	Connection(const Connection&) = delete;
	Connection& operator=(const Connection&) = delete;

	Connection(Connection&& con) noexcept
		: _conn(con._conn)
		, _cancel(con._cancel)
	{
		con._conn = nullptr;
		con._cancel = nullptr;
	}

	explicit Connection(const char* conn_str);

	Connection& operator=(Connection&& con) noexcept
	{
		if(this != &con) {
			Close();
			_conn = con._conn;
			_cancel = con._cancel;
			con._conn = nullptr;
			con._cancel = nullptr;
		}
		return *this;
	}

	RecordSet Open(const char* sql) const;
	int ExecSQL(const char* sql);

	// Parameterized query execution via PQexecParams (null Value entries bind as SQL NULL).
	RecordSet OpenParams(const char* sql, const Vector<Value>& params) const;
	int ExecParams(const char* sql, const Vector<Value>& params);

	bool TryOpen(const char* sql, RecordSet& r) const;
	bool TryExecSQL(const char* sql, int& rowsAffected);

	const char* ErrorMessage() const noexcept;

	Oid lo_import(const char* filename);
	Oid lo_upload_file(const char* fn);
	void lo_export(Oid oidBlob, const char* filename);
	int lo_open(Oid oidBlob);
	int lo_close(int fd);
	int lo_read(int fd, char* buff, size_t len);
	int lo_size(int fd);

	void SetClientEncoding(const char* encoding);

	~Connection();

	void BeginTrans();
	void CommitTrans();
	void RollBack();
	bool IsAlive() const noexcept;
	bool InTransaction() const noexcept;

	Upp::String EscapeLiteral(const char* str);
	const char* DatabaseName() const noexcept;
	const char* User() const noexcept;
	const char* Password() const noexcept;
	const char* Host() const noexcept;
	const char* Port() const noexcept;

	bool SendQuery(const char* command);
	Result GetResult();
	bool ConsumeInput();
	bool IsBusy();
	void Cancel();

	bool Save(RecordSet& rs, const char* tbl, int pkey_index = 0);
	RecordSet RecordSetFromTable(const char* tbl);

	bool TableExists(const char* tblname);
	bool TableHasColumn(const char* tblname, const char* colname);
	RecordSet ListTables() const;
	Upp::String ExportTableDefs();
	Upp::String ExportTableDef(Upp::String tble);

private:
	PGconn* _conn = nullptr;
	PGcancel* _cancel = nullptr;

	void Close() noexcept;
	Result Exec(const char* sql) const;
	Result ExecWithParams(const char* sql, const Vector<Value>& params) const;
	void Exec(const char* sql, Result& r) const { r = Exec(sql); }
};

} // namespace pg
END_NAMESPACE
