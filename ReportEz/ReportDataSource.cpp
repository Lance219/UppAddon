#include "ReportDataSource.h"
#include "ReportEz.h"
#include <cmath>

NAMESPACE_UPP

const Vector<int> ReportRelationIndex::emptyRows;

// =============================================================================
// ReportValue
// =============================================================================

ReportValue ReportValue::FromFieldValue(const lz::FieldDef::FieldValue& fv)
{
	if(fv.IsNull())
		return NullVal();

	switch(fv.GetFieldDef().GetFieldType()) {
	case lz::FT_BIT:    return Bool(fv.Get<lz::bit>());
	case lz::FT_BOOL:   return Bool(fv.Get<bool>());
	case lz::FT_INT8:   return Number((double)fv.Get<std::int8_t>());
	case lz::FT_INT16:  return Number((double)fv.Get<std::int16_t>());
	case lz::FT_INT32:  return Number((double)fv.Get<std::int32_t>());
	case lz::FT_INT64:  return Number((double)fv.Get<std::int64_t>());
	case lz::FT_UINT8:  return Number((double)fv.Get<std::uint8_t>());
	case lz::FT_UINT16: return Number((double)fv.Get<std::uint16_t>());
	case lz::FT_UINT32: return Number((double)fv.Get<std::uint32_t>());
	case lz::FT_UINT64: return Number((double)fv.Get<std::uint64_t>());
	case lz::FT_FLOAT:  return Number((double)fv.Get<float>());
	case lz::FT_DOUBLE: return Number(fv.Get<double>());
	case lz::FT_STRING: return Str(fv.Get<String>());
	case lz::FT_DATE:   return DateVal(fv.Get<Date>());
	case lz::FT_TIME:   return TimeVal(fv.Get<Time>());
	case lz::FT_VALUE:  return FromUppValue(fv.Get<Value>());
	default:            return Str(fv.ToString());
	}
}

ReportValue ReportValue::FromUppValue(const Value& val)
{
	if(Upp::IsNull(val))
		return NullVal();
	if(val.Is<bool>())
		return Bool((bool)val);
	if(Upp::IsNumber(val))
		return Number((double)val);
	if(val.Is<Time>())
		return TimeVal((Time)val);
	if(val.Is<Date>())
		return DateVal((Date)val);
	return Str(Upp::AsString(val));
}

double ReportValue::AsNumber(double def) const
{
	switch(kind) {
	case RV_NUMBER: return dval;
	case RV_BOOL:   return bval ? 1.0 : 0.0;
	case RV_STRING: {
		String s = TrimBoth(sval);
		if(s.IsEmpty())
			return def;
		double d = ScanDouble(s);
		return Upp::IsNull(d) ? def : d;
	}
	case RV_DATE: return (double)dtval.Get();
	case RV_TIME: return (double)tmval.Get();
	default:      return def;
	}
}

bool ReportValue::AsBool() const
{
	switch(kind) {
	case RV_BOOL:   return bval;
	case RV_NUMBER: return fabs(dval) > 1e-12;
	case RV_STRING: {
		String lo = ToLower(TrimBoth(sval));
		return !lo.IsEmpty() && lo != "0" && lo != "false" && lo != "no";
	}
	case RV_DATE:   return !Upp::IsNull(dtval);
	case RV_TIME:   return !Upp::IsNull(tmval);
	default:        return false;
	}
}

String ReportValue::AsString() const
{
	switch(kind) {
	case RV_NULL:   return String();
	case RV_BOOL:   return bval ? String("TRUE") : String("FALSE");
	case RV_NUMBER: {
		if(fabs(dval - floor(dval + 0.5)) < 1e-9 && fabs(dval) < 1e15)
			return Format("%.0f", dval);
		String s = Format("%.6f", dval);
		while(s.EndsWith("0"))
			s.Trim(s.GetCount() - 1);
		if(s.EndsWith("."))
			s.Trim(s.GetCount() - 1);
		return s;
	}
	case RV_STRING: return sval;
	case RV_DATE:   return Format("%04d-%02d-%02d", dtval.year, dtval.month, dtval.day);
	case RV_TIME:   return Format("%04d-%02d-%02d %02d:%02d:%02d",
	                              tmval.year, tmval.month, tmval.day,
	                              tmval.hour, tmval.minute, tmval.second);
	case RV_ERROR:  return sval;
	}
	return String();
}

Date ReportValue::AsDate() const
{
	if(kind == RV_DATE)
		return dtval;
	if(kind == RV_TIME)
		return Date(tmval.year, tmval.month, tmval.day);
	if(kind == RV_STRING) {
		Date d = ScanDate("ymd", TrimBoth(sval));
		if(!Upp::IsNull(d))
			return d;
	}
	return Null;
}

Time ReportValue::AsTime() const
{
	if(kind == RV_TIME)
		return tmval;
	if(kind == RV_DATE)
		return ToTime(dtval);
	if(kind == RV_STRING) {
		Date d = ScanDate("ymd", TrimBoth(sval));
		if(!Upp::IsNull(d))
			return ToTime(d);
	}
	return Null;
}

String ReportValue::KeyString() const
{
	switch(kind) {
	case RV_NULL:   return "\x01NULL";
	case RV_BOOL:   return bval ? "1" : "0";
	case RV_NUMBER: {
		if(std::isnan(dval))
			return "\x01NAN";
		double v = (dval == 0.0) ? 0.0 : dval;
		if(std::fabs(v - std::round(v)) < 1e-9 && std::fabs(v) < 1e15)
			return Format("%.0f", std::round(v));
		return Format("%.6f", v);
	}
	case RV_DATE:   return Format("%04d-%02d-%02d", dtval.year, dtval.month, dtval.day);
	case RV_TIME:   return Format("%04d-%02d-%02d %02d:%02d:%02d",
	                              tmval.year, tmval.month, tmval.day,
	                              tmval.hour, tmval.minute, tmval.second);
	case RV_STRING: return ToLower(TrimBoth(sval));
	case RV_ERROR:  return sval;
	}
	return String();
}

int ReportValue::Compare(const ReportValue& a, const ReportValue& b)
{
	if(a.IsNull() && b.IsNull()) return 0;
	if(a.IsNull()) return -1;
	if(b.IsNull()) return 1;

	if((a.IsNumber() || a.IsBool()) && (b.IsNumber() || b.IsBool())) {
		double da = a.AsNumber(), db = b.AsNumber();
		bool na = std::isnan(da), nb = std::isnan(db);
		if(na || nb) return (na == nb) ? 0 : (na ? -1 : 1);
		if(std::fabs(da - db) < 1e-9) return 0;
		return da < db ? -1 : 1;
	}
	if((a.IsDate() || a.IsTime()) && (b.IsDate() || b.IsTime())) {
		Time ta = a.AsTime(), tb = b.AsTime();
		if(ta == tb) return 0;
		return ta < tb ? -1 : 1;
	}
	return CompareNoCase(TrimBoth(a.AsString()), TrimBoth(b.AsString()));
}

int ReportValue::CompareForSort(const ReportValue& a, const ReportValue& b)
{
	auto rank = [](Kind k) -> int {
		switch(k) {
		case RV_NULL:   return 0;
		case RV_BOOL:
		case RV_NUMBER: return 1;
		case RV_DATE:
		case RV_TIME:   return 2;
		case RV_STRING: return 3;
		case RV_ERROR:  return 4;
		}
		return 5;
	};
	int ra = rank(a.kind);
	int rb = rank(b.kind);
	if(ra != rb)
		return ra < rb ? -1 : 1;

	switch(ra) {
	case 0:
		return 0;
	case 1: {
		double da = a.AsNumber(), db = b.AsNumber();
		bool na = std::isnan(da), nb = std::isnan(db);
		if(na || nb) return (na == nb) ? 0 : (na ? -1 : 1);
		if(da == 0.0) da = 0.0;
		if(db == 0.0) db = 0.0;
		return da < db ? -1 : (da > db ? 1 : 0);
	}
	case 2: {
		Time ta = a.AsTime(), tb = b.AsTime();
		return ta < tb ? -1 : (ta > tb ? 1 : 0);
	}
	case 3:
		return CompareNoCase(TrimBoth(a.AsString()), TrimBoth(b.AsString()));
	default:
		return CompareNoCase(a.AsString(), b.AsString());
	}
}

String ReportValue::FormatValue(const String& fmt, bool blankZero) const
{
	if(IsNull())
		return String();
	if(IsError())
		return sval;

	String f = ToLower(TrimBoth(fmt));
	if(f.IsEmpty())
		return AsString();

	if(f == "accounting" || f == "acct")
		return ReportEz::FormatAccounting(AsNumber(), 2, blankZero);
	if(f == "currency" || f == "money" || f == "$") {
		double v = AsNumber();
		if(Upp::IsNull(v) || std::isnan(v) || std::isinf(v))
			return String();
		if(blankZero && std::fabs(v) < 0.005)
			return String();
		return "$" + ReportEz::FormatAccounting(v, 2, false);
	}
	if(f == "number" || f == "#,##0.00") {
		double v = AsNumber();
		if(Upp::IsNull(v) || std::isnan(v) || std::isinf(v))
			return String();
		if(blankZero && std::fabs(v) < 0.005)
			return String();
		String s = ReportEz::FormatAccounting(std::fabs(v), 2, false);
		return v < -0.005 ? ("-" + s) : s;
	}
	if(f == "int" || f == "integer" || f == "#,##0") {
		double v = AsNumber();
		if(Upp::IsNull(v) || std::isnan(v) || std::isinf(v))
			return String();
		if(blankZero && std::fabs(v) < 0.5)
			return String();
		String s = ReportEz::FormatAccounting(std::fabs(v), 0, false);
		return v < -0.5 ? ("-" + s) : s;
	}
	if(f == "percent" || f == "pct" || f == "0.0%") {
		double v = AsNumber();
		if(Upp::IsNull(v) || std::isnan(v) || std::isinf(v))
			return String();
		if(blankZero && std::fabs(v) < 0.05)
			return String();
		return ReportEz::FormatPercent(v, 1);
	}
	if(f == "percent2" || f == "0.00%") {
		double v = AsNumber();
		if(Upp::IsNull(v) || std::isnan(v) || std::isinf(v))
			return String();
		if(blankZero && std::fabs(v) < 0.005)
			return String();
		return ReportEz::FormatPercent(v, 2);
	}
	if(f == "date" || f == "yyyy-mm-dd") {
		Date d = AsDate();
		return Upp::IsNull(d) ? AsString() : Format("%04d-%02d-%02d", d.year, d.month, d.day);
	}
	if(f == "datetime") {
		Time t = AsTime();
		return Upp::IsNull(t) ? AsString()
		                      : Format("%04d-%02d-%02d %02d:%02d",
		                               t.year, t.month, t.day, t.hour, t.minute);
	}
	if(f == "time" || f == "hh:mm:ss") {
		Time t = AsTime();
		return Upp::IsNull(t) ? AsString()
		                      : Format("%02d:%02d:%02d", t.hour, t.minute, t.second);
	}
	// Fallback: treat as numeric format with decimal places if it contains '.'
	int dot = f.Find('.');
	if(dot >= 0) {
		int dec = 0;
		for(int i = dot + 1; i < f.GetCount() && (f[i] == '0' || f[i] == '#'); ++i)
			++dec;
		double v = AsNumber();
		if(blankZero && fabs(v) < 0.5 * pow(10.0, -dec))
			return String();
		bool pct = f.Find('%') >= 0;
		if(pct)
			return ReportEz::FormatPercent(v, dec);
		bool acct = f.Find('(') >= 0;
		if(acct)
			return ReportEz::FormatAccounting(v, dec, blankZero);
		String s = ReportEz::FormatAccounting(fabs(v), dec, false);
		return v < -0.5 * pow(10.0, -dec) ? ("-" + s) : s;
	}
	return AsString();
}

// =============================================================================
// ReportRelationIndex & ReportDataSource
// =============================================================================

const Vector<int>& ReportRelationIndex::FindRows(const String& key) const
{
	int k = buckets.Find(key);
	return k >= 0 ? buckets[k] : emptyRows;
}

ReportDataSource::ReportDataSource(lz::DataSet& ds)
{
	Bind(ds);
}

ReportDataSource::ReportDataSource(lz::RecordSet& rs, const String& alias)
{
	Bind(rs, alias);
}

void ReportDataSource::Clear()
{
	tables.Clear();
	displayNames.Clear();
}

void ReportDataSource::Bind(lz::DataSet& ds)
{
	Clear();
	for(unsigned i = 0; i < ds.GetCount(); ++i) {
		lz::RecordSet& rs = ds[(int)i];
		String nm = rs.GetName();
		if(nm.IsEmpty())
			nm = Format("table%d", (int)i);
		AddTable(nm, rs);
	}
}

void ReportDataSource::Bind(lz::RecordSet& rs, const String& alias)
{
	Clear();
	String nm = alias;
	if(nm.IsEmpty())
		nm = rs.GetName();
	if(nm.IsEmpty())
		nm = "main";
	AddTable(nm, rs);
}

void ReportDataSource::AddTable(const String& name, lz::RecordSet& rs)
{
	String key = ToLower(TrimBoth(name));
	if(key.IsEmpty())
		key = Format("table%d", tables.GetCount());
	int idx = tables.Find(key);
	if(idx >= 0) {
		tables[idx] = &rs;
		displayNames[idx] = name;
	}
	else {
		tables.Add(key, &rs);
		displayNames.Add(name);
	}
}

Vector<String> ReportDataSource::GetTableNames() const
{
	Vector<String> out;
	out.Reserve(displayNames.GetCount());
	for(const String& s : displayNames)
		out.Add(s);
	return out;
}

String ReportDataSource::GetDefaultTableName() const
{
	if(HasTable("lines")) return "lines";
	if(HasTable("main"))  return "main";
	if(!displayNames.IsEmpty())
		return displayNames[0];
	return String();
}

int ReportDataSource::FindTableIndex(const String& name) const
{
	return tables.Find(ToLower(TrimBoth(name)));
}

bool ReportDataSource::HasTable(const String& name) const
{
	return FindTableIndex(name) >= 0;
}

lz::RecordSet* ReportDataSource::FindTable(const String& name) const
{
	int idx = FindTableIndex(name);
	return idx >= 0 ? tables[idx] : nullptr;
}

int ReportDataSource::GetRowCount(const String& table) const
{
	lz::RecordSet* rs = FindTable(table);
	return rs ? rs->RecordCount() : 0;
}

int ReportDataSource::GetFieldCount(const String& table) const
{
	lz::RecordSet* rs = FindTable(table);
	return rs ? (int)rs->GetFieldCount() : 0;
}

Vector<ReportFieldSchema> ReportDataSource::GetSchema(const String& table) const
{
	Vector<ReportFieldSchema> out;
	lz::RecordSet* rs = FindTable(table);
	if(!rs)
		return out;
	const auto& def = rs->GetRecordDef();
	out.Reserve((int)def.GetFieldCount());
	for(int i = 0; i < (int)def.GetFieldCount(); ++i) {
		ReportFieldSchema& f = out.Add();
		f.index    = i;
		f.name     = def.GetFieldDef(i).GetFieldName();
		f.typeName = lz::TypeName(def.GetFieldDef(i).GetFieldType());
	}
	return out;
}

int ReportDataSource::ResolveFieldIndex(const String& table, const String& fieldRef) const
{
	lz::RecordSet* rs = FindTable(table);
	if(!rs)
		return -1;
	String ref = TrimBoth(fieldRef);
	if(ref.IsEmpty())
		return -1;

	// Support 0-based numeric index "#0", "#1", ...
	if(ref[0] == '#') {
		int idx = ScanInt(ref.Mid(1));
		if(!Upp::IsNull(idx) && idx >= 0 && idx < (int)rs->GetFieldCount())
			return idx;
		return -1;
	}

	int exact = rs->GetFieldIndex(ref);
	if(exact >= 0)
		return exact;

	// Case-insensitive fallback
	const auto& def = rs->GetRecordDef();
	for(int i = 0; i < (int)def.GetFieldCount(); ++i) {
		if(CompareNoCase(ref, def.GetFieldDef(i).GetFieldName()) == 0)
			return i;
	}
	return -1;
}

ReportValue ReportDataSource::GetValue(const String& table, int row, int fieldIndex) const
{
	lz::RecordSet* rs = FindTable(table);
	if(!rs || row < 0 || row >= rs->RecordCount() ||
	   fieldIndex < 0 || fieldIndex >= (int)rs->GetFieldCount())
		return ReportValue::NullVal();
	return ReportValue::FromFieldValue((*rs)(row, fieldIndex));
}

ReportValue ReportDataSource::GetValue(const String& table, int row, const String& fieldRef) const
{
	int col = ResolveFieldIndex(table, fieldRef);
	if(col < 0)
		return ReportValue::NullVal();
	return GetValue(table, row, col);
}

ReportRelationIndex ReportDataSource::BuildRelationIndex(const ReportRelationDef& rel) const
{
	ReportRelationIndex idx;
	lz::RecordSet* child = FindTable(rel.childTable);
	if(!child)
		return idx;
	int keyCol = ResolveFieldIndex(rel.childTable, rel.childKey);
	if(keyCol < 0)
		return idx;

	for(int r = 0; r < child->RecordCount(); ++r) {
		String k = ReportValue::FromFieldValue((*child)(r, keyCol)).KeyString();
		idx.buckets.GetAdd(k).Add(r);
	}
	return idx;
}

END_UPP_NAMESPACE
