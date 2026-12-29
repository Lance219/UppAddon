#pragma once

#include <DataSet/DataSet.h>
#include <Core/Core.h>

NAMESPACE_UPP

// Unified typed value used by ReportDataSource, ReportFormula, and ReportEngine.
class ReportValue : public Moveable<ReportValue> {
public:
	enum Kind {
		RV_NULL = 0,
		RV_BOOL,
		RV_NUMBER,
		RV_STRING,
		RV_DATE,
		RV_TIME,
		RV_ERROR
	};

	ReportValue() = default;
	static ReportValue NullVal()                { return ReportValue(); }
	static ReportValue Bool(bool b)             { ReportValue v; v.kind = RV_BOOL; v.bval = b; return v; }
	static ReportValue Number(double d)         { ReportValue v; v.kind = RV_NUMBER; v.dval = d; return v; }
	static ReportValue Str(const String& s)     { ReportValue v; v.kind = RV_STRING; v.sval = s; return v; }
	static ReportValue DateVal(Date d)          { ReportValue v; if(Upp::IsNull(d)) return v; v.kind = RV_DATE; v.dtval = d; return v; }
	static ReportValue TimeVal(Time t)          { ReportValue v; if(Upp::IsNull(t)) return v; v.kind = RV_TIME; v.tmval = t; return v; }
	static ReportValue Error(const String& msg) { ReportValue v; v.kind = RV_ERROR; v.sval = msg; return v; }

	static ReportValue FromFieldValue(const lz::FieldDef::FieldValue& fv);
	static ReportValue FromUppValue(const Value& val);

	Kind   GetKind() const   { return kind; }
	bool   IsNull() const    { return kind == RV_NULL; }
	bool   IsError() const   { return kind == RV_ERROR; }
	bool   IsBool() const    { return kind == RV_BOOL; }
	bool   IsNumber() const  { return kind == RV_NUMBER; }
	bool   IsString() const  { return kind == RV_STRING; }
	bool   IsDate() const    { return kind == RV_DATE; }
	bool   IsTime() const    { return kind == RV_TIME; }

	double AsNumber(double def = 0.0) const;
	bool   AsBool() const;
	String AsString() const;
	Date   AsDate() const;
	Time   AsTime() const;

	// Canonical key used for grouping and master-detail relation joins.
	String KeyString() const;

	// Excel-like comparison: <0 if a < b, 0 if equal, >0 if a > b.
	static int Compare(const ReportValue& a, const ReportValue& b);
	// Strict weak ordering for sorting and grouping (total order across types & NaN).
	static int CompareForSort(const ReportValue& a, const ReportValue& b);

	// Format value with a named format spec ("accounting", "currency", "number", "int",
	// "percent", "date", "datetime", or custom pattern like "#,##0.00" / "YYYY-MM-DD").
	String FormatValue(const String& fmt, bool blankZero = false) const;

private:
	Kind   kind  = RV_NULL;
	bool   bval  = false;
	double dval  = 0.0;
	Date   dtval = Null;
	Time   tmval = Null;
	String sval;
};

struct ReportFieldSchema : public Moveable<ReportFieldSchema> {
	int    index = 0;
	String name;
	String typeName;
};

struct ReportRelationDef : public Moveable<ReportRelationDef> {
	String name;
	String parentTable;
	String parentKey;
	String childTable;
	String childKey;

	void Jsonize(JsonIO& jio)
	{
		jio("name", name)
		   ("parent_table", parentTable)
		   ("parent_key", parentKey)
		   ("child_table", childTable)
		   ("child_key", childKey);
	}
};

// Hash index mapping parent key string -> matching child row indices (non-mutating).
class ReportRelationIndex : public Moveable<ReportRelationIndex> {
public:
	void Clear() { buckets.Clear(); }
	const Vector<int>& FindRows(const String& key) const;

private:
	friend class ReportDataSource;
	VectorMap<String, Vector<int>> buckets;
	static const Vector<int> emptyRows;
};

// Non-owning unified data adapter for lz::RecordSet or lz::DataSet.
class ReportDataSource {
public:
	ReportDataSource() = default;
	explicit ReportDataSource(lz::DataSet& ds);
	explicit ReportDataSource(lz::RecordSet& rs, const String& alias = String());

	void Bind(lz::DataSet& ds);
	void Bind(lz::RecordSet& rs, const String& alias = String());
	void AddTable(const String& name, lz::RecordSet& rs);
	void Clear();

	int            GetTableCount() const { return tables.GetCount(); }
	Vector<String> GetTableNames() const;
	String         GetDefaultTableName() const;

	bool           HasTable(const String& name) const;
	lz::RecordSet* FindTable(const String& name) const;

	int            GetRowCount(const String& table) const;
	int            GetFieldCount(const String& table) const;
	Vector<ReportFieldSchema> GetSchema(const String& table) const;

	// Resolves field by case-insensitive name OR "#<0-based-index>". Returns -1 if not found.
	int ResolveFieldIndex(const String& table, const String& fieldRef) const;

	ReportValue GetValue(const String& table, int row, int fieldIndex) const;
	ReportValue GetValue(const String& table, int row, const String& fieldRef) const;

	ReportRelationIndex BuildRelationIndex(const ReportRelationDef& rel) const;

private:
	int FindTableIndex(const String& name) const;

	VectorMap<String, lz::RecordSet*> tables; // keyed by lowercase table name
	Vector<String>                    displayNames;
};

END_UPP_NAMESPACE
