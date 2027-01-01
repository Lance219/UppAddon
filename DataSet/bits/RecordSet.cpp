#include "RecordSet.h"
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>

namespace Upp {
using recordsetIter = lz::RecordSet::Iterator;
template <>
inline void IterSwap<recordsetIter>(recordsetIter i, recordsetIter j)
{
	lz::RecordSet::DoSwapRecord(i, j);
}
}

BEGIN_NAMESPACE_LZ

Vector<RecordSet::SortKey> RecordSet::ResolveSortKeys(const Vector<int>& by) const
{
	const int fc = GetFieldCount();
	Vector<SortKey> keys;
	keys.Reserve(by.GetCount());
	for(int col : by) {
		if(col == 0 || col > fc || col < -fc)
			throw std::out_of_range("Sort fields are one-based");
		const int dir = col < 0 ? -1 : 1;
		const int idx = (col < 0 ? -col : col) - 1;
		keys.Add(SortKey{{}, &recordDef.GetFieldDef(idx), dir});
	}
	return keys;
}

int RecordSet::CompareRowsRaw(const char* lhsBase, const char* rhsBase,
                              const Vector<SortKey>& keys)
{
	for(int i = 0; i < keys.GetCount(); ++i) {
		const FieldDef& fd = *keys[i].def;
		const bool lNull = fd.FieldIsNull(lhsBase);
		const bool rNull = fd.FieldIsNull(rhsBase);
		int comp = 0;
		if(lNull) {
			comp = rNull ? 0 : -1;
		}
		else if(rNull) {
			comp = 1;
		}
		else if(fd.GetFieldType() == FT_BIT) {
			comp = int(GetBit(lhsBase, fd.GetStart())) - int(GetBit(rhsBase, fd.GetStart()));
		}
		else {
			comp = compare(fd.GetFieldType(), lhsBase + fd.GetStart(), rhsBase + fd.GetStart());
		}
		if(comp != 0)
			return keys[i].dir < 0 ? -comp : comp;
	}
	return 0;
}

int RecordSet::CompareRecords(const ConstRecord& lhs, const ConstRecord& rhs,
                              const Vector<int>& by)
{
	if(!lhs.rdef || !rhs.rdef || !lhs.base || !rhs.base)
		throw std::out_of_range("Invalid record");
	const int fc = lhs.rdef->GetFieldCount();
	for(int i = 0; i < by.GetCount(); ++i) {
		int col = by[i];
		bool desc = col < 0;
		if(desc)
			col = -col;
		--col;
		if(col < 0 || col >= fc || col >= rhs.rdef->GetFieldCount())
			throw std::out_of_range("Sort fields are one-based");

		const FieldDef& lfd = lhs.rdef->GetFieldDef(col);
		const FieldDef& rfd = rhs.rdef->GetFieldDef(col);
		const bool lNull = lfd.FieldIsNull(lhs.base);
		const bool rNull = rfd.FieldIsNull(rhs.base);
		int comp = 0;
		if(lNull) {
			comp = rNull ? 0 : -1;
		}
		else if(rNull) {
			comp = 1;
		}
		else if(lfd.GetFieldType() == FT_BIT) {
			comp = int(GetBit(lhs.base, lfd.GetStart())) - int(GetBit(rhs.base, rfd.GetStart()));
		}
		else {
			comp = compare(lfd.GetFieldType(),
			               static_cast<const char*>(lhs.base) + lfd.GetStart(),
			               static_cast<const char*>(rhs.base) + rfd.GetStart());
		}
		if(desc)
			comp = -comp;
		if(comp != 0)
			return comp;
	}
	return 0;
}

void RecordSet::Sort(const Vector<int>& by)
{
	Vector<SortKey> keys = ResolveSortKeys(by);
	if(keys.IsEmpty() || recordCount < 2)
		return;

	Vector<int> perm;
	perm.SetCount(recordCount);
	for(int i = 0; i < recordCount; ++i)
		perm[i] = i;

	Upp::Sort(perm, [&](int a, int b) {
		return CompareRowsRaw(GetRowBase(size_t(a)), GetRowBase(size_t(b)), keys) < 0;
	});

	// Apply permutation in-place using O(N) row moves.
	const size_t size = size_t(RecordSize());
	Buffer<char> tmp(size);
	for(int i = 0; i < recordCount; ++i) {
		if(perm[i] == i)
			continue;
		std::memcpy(tmp, GetRowBase(size_t(i)), size);
		int cur = i;
		while(perm[cur] != i) {
			const int next = perm[cur];
			std::memcpy(GetRowBaseMutable(size_t(cur)), GetRowBase(size_t(next)), size);
			perm[cur] = cur;
			cur = next;
		}
		std::memcpy(GetRowBaseMutable(size_t(cur)), tmp, size);
		perm[cur] = cur;
	}
}

Vector<int> RecordSet::ParseSortBy(const char* sortby) const
{
	Vector<int> fields;
	if(!sortby)
		return fields;
	for(String field : Upp::Split(sortby, ',')) {
		field = Upp::TrimBoth(field);
		bool descending = field.StartsWith("-");
		if(descending || field.StartsWith("+"))
			field = Upp::TrimBoth(field.Mid(1));
		int i = GetFieldIndex(field);
		if(i < 0)
			throw std::invalid_argument("Unknown sort field");
		fields.Add(descending ? -i - 1 : i + 1);
	}
	return fields;
}

String RecordSet::ToString() const
{
	String s;
	const int fc = GetFieldCount();
	if(fc == 0)
		return s;

	s << GetName() << '\n';
	for(int i = 0; i < fc; ++i) {
		if(i != 0)
			s << '\t';
		const FieldDef& fd = recordDef.GetFieldDef(i);
		s << fd.GetFieldName() << '(' << TypeName(fd.GetFieldType()) << ')';
	}
	s << "\n---------------------------------\n";

	String t;
	const int rc = RecordCount();
	for(int i = 0; i < rc; ++i) {
		for(int j = 0; j < fc; ++j) {
			if(j != 0)
				s << '\t';
			t.Clear();
			s << (*this)(size_t(i), size_t(j)).Get(t);
		}
		s << '\n';
	}
	return s;
}

template <bool IsConst>
String FieldDef::BasicFieldValue<IsConst>::ToString() const
{
	String s;
	return IsNull() ? String("Null") : Get(s);
}

String SqlFieldValue(FieldDef::ConstFieldValue v)
{
	if(v.IsNull())
		return "NULL";
	String s;
	return SqlFieldValue1(v.Get(s));
}

template <bool IsConst>
void FieldDef::BasicFieldValue<IsConst>::SetNull()
	requires (!IsConst)
{
	if(!fldDef->IsNullable() || IsNull())
		return;
	switch(fldDef->tid) {
	case FT_BIT:    lz::UnsetBit(base, fldDef->start); break;
	case FT_STRING: reinterpret_cast<String*>(location())->Clear(); break;
	case FT_DATE:   *reinterpret_cast<Date*>(location()) = Null; break;
	case FT_TIME:   *reinterpret_cast<Time*>(location()) = Null; break;
	case FT_BLOB:   *reinterpret_cast<Blob*>(location()) = Blob(); break;
	case FT_VALUE:  *reinterpret_cast<Value*>(location()) = Null; break;
	default:        std::memset(location(), 0, fldDef->TypeSize()); break;
	}
	MarkAsNotSet();
}

namespace rs_detail {

bool ParseUnsigned64(const char* s, uint64& out)
{
	if(!s)
		return false;
	while(*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n')
		++s;
	const char* end = s + std::strlen(s);
	auto res = std::from_chars(s, end, out);
	return res.ec == std::errc{};
}

void* SetToBool(void* dest, int id, const void* data)
{
	bool v = false;
	switch(id) {
	case FT_BOOL:   v = *static_cast<const bool*>(data); break;
	case FT_INT8:   v = *static_cast<const int8*>(data) != 0; break;
	case FT_UINT8:  v = *static_cast<const uint8*>(data) != 0; break;
	case FT_INT16:  v = *static_cast<const int16*>(data) != 0; break;
	case FT_UINT16: v = *static_cast<const uint16*>(data) != 0; break;
	case FT_INT32:  v = *static_cast<const int32*>(data) != 0; break;
	case FT_UINT32: v = *static_cast<const uint32*>(data) != 0; break;
	case FT_INT64:  v = *static_cast<const int64*>(data) != 0; break;
	case FT_UINT64: v = *static_cast<const uint64*>(data) != 0; break;
	case FT_FLOAT:  v = *static_cast<const float*>(data) != 0.0f; break;
	case FT_DOUBLE: v = *static_cast<const double*>(data) != 0.0; break;
	case FT_STRING: {
		const String& s = *static_cast<const String*>(data);
		if(IsNull(s) || s.IsEmpty())
			v = false;
		else if(!ParseBool(s, v))
			v = true;
		break;
	}
	case FT_DATE:  v = !IsNull(*static_cast<const Date*>(data)); break;
	case FT_TIME:  v = !IsNull(*static_cast<const Time*>(data)); break;
	case FT_PCHAR: {
		const char* p = static_cast<const char*>(data);
		if(!p || p[0] == '\0')
			v = false;
		else if(!ParseBool(p, v))
			v = true;
		break;
	}
	case FT_VALUE: v = static_cast<bool>(*static_cast<const Value*>(data)); break;
	default:
		throw std::runtime_error("SetToBool from unsupported field type");
	}
	*static_cast<bool*>(dest) = v;
	return dest;
}

template <class DestT>
void* SetToNumeric(void* dest, int id, const void* data, const char* fnName)
{
	DestT v{};
	switch(id) {
	case FT_BOOL:   v = static_cast<DestT>(*static_cast<const bool*>(data)); break;
	case FT_INT8:   v = static_cast<DestT>(*static_cast<const int8*>(data)); break;
	case FT_UINT8:  v = static_cast<DestT>(*static_cast<const uint8*>(data)); break;
	case FT_INT16:  v = static_cast<DestT>(*static_cast<const int16*>(data)); break;
	case FT_UINT16: v = static_cast<DestT>(*static_cast<const uint16*>(data)); break;
	case FT_INT32:  v = static_cast<DestT>(*static_cast<const int32*>(data)); break;
	case FT_UINT32: v = static_cast<DestT>(*static_cast<const uint32*>(data)); break;
	case FT_INT64:  v = static_cast<DestT>(*static_cast<const int64*>(data)); break;
	case FT_UINT64: v = static_cast<DestT>(*static_cast<const uint64*>(data)); break;
	case FT_FLOAT:  v = static_cast<DestT>(*static_cast<const float*>(data)); break;
	case FT_DOUBLE: v = static_cast<DestT>(*static_cast<const double*>(data)); break;
	case FT_STRING: {
		const String& s = *static_cast<const String*>(data);
		if constexpr(std::is_same_v<DestT, double>) {
			v = IsNull(s) ? double(Null) : std::strtod(s, nullptr);
		}
		else if constexpr(std::is_same_v<DestT, float>) {
			v = IsNull(s) ? 0.0f : std::strtof(s, nullptr);
		}
		else if constexpr(std::is_unsigned_v<DestT>) {
			uint64 parsed = 0;
			if(!IsNull(s))
				ParseUnsigned64(s, parsed);
			v = static_cast<DestT>(parsed);
		}
		else {
			v = IsNull(s) ? DestT(0) : static_cast<DestT>(Upp::ScanInt64(s));
		}
		break;
	}
	case FT_PCHAR: {
		const char* p = static_cast<const char*>(data);
		if(!p || !*p) {
			v = DestT(0);
		}
		else if constexpr(std::is_floating_point_v<DestT>) {
			v = static_cast<DestT>(std::strtod(p, nullptr));
		}
		else if constexpr(std::is_unsigned_v<DestT>) {
			uint64 parsed = 0;
			ParseUnsigned64(p, parsed);
			v = static_cast<DestT>(parsed);
		}
		else {
			v = static_cast<DestT>(Upp::ScanInt64(p));
		}
		break;
	}
	case FT_VALUE: {
		const Value& val = *static_cast<const Value*>(data);
		if constexpr(std::is_floating_point_v<DestT>)
			v = static_cast<DestT>(static_cast<double>(val));
		else
			v = static_cast<DestT>(static_cast<int64>(val));
		break;
	}
	default:
		throw std::runtime_error(std::string(fnName) + " from unsupported field type");
	}
	*static_cast<DestT*>(dest) = v;
	return dest;
}

void* SetToString(void* dest, int id, const void* data)
{
	String& v = *static_cast<String*>(dest);
	v.Clear();
	switch(id) {
	case FT_BOOL:   v << *static_cast<const bool*>(data); break;
	case FT_INT8:   v << *static_cast<const int8*>(data); break;
	case FT_UINT8:  v << *static_cast<const uint8*>(data); break;
	case FT_INT16:  v << *static_cast<const int16*>(data); break;
	case FT_UINT16: v << *static_cast<const uint16*>(data); break;
	case FT_INT32:  v << *static_cast<const int32*>(data); break;
	case FT_UINT32: v << *static_cast<const uint32*>(data); break;
	case FT_INT64:  v << *static_cast<const int64*>(data); break;
	case FT_UINT64: v << *static_cast<const uint64*>(data); break;
	case FT_FLOAT:  v << *static_cast<const float*>(data); break;
	case FT_DOUBLE: v << *static_cast<const double*>(data); break;
	case FT_PCHAR:  if(data) v << static_cast<const char*>(data); break;
	case FT_VALUE:  v << *static_cast<const Value*>(data); break;
	case FT_DATE:   v << *static_cast<const Date*>(data); break;
	case FT_TIME:   v << *static_cast<const Time*>(data); break;
	case FT_STRING: v << *static_cast<const String*>(data); break;
	case FT_BLOB: {
		const Blob& b = *static_cast<const Blob*>(data);
		v = Upp::HexString(b.Bytes(), static_cast<int>(b.Length()));
		break;
	}
	default:
		throw std::runtime_error("SetToString from unsupported field type");
	}
	return dest;
}

void* SetToDate(void* dest, int id, const void* data)
{
	Date& d = *static_cast<Date*>(dest);
	switch(id) {
	case FT_DATE:  d = *static_cast<const Date*>(data); break;
	case FT_TIME:  d = *static_cast<const Time*>(data); break;
	case FT_VALUE: d = *static_cast<const Value*>(data); break;
	case FT_PCHAR: {
		const char* p = static_cast<const char*>(data);
		if(!p || Upp::StrToDate(d, p) == nullptr)
			throw std::runtime_error("Invalid Date String");
		break;
	}
	case FT_STRING:
		if(Upp::StrToDate(d, *static_cast<const String*>(data)) == nullptr)
			throw std::runtime_error("Invalid Date String");
		break;
	default:
		throw std::runtime_error("SetToDate from unsupported field type");
	}
	return dest;
}

void* SetToTime(void* dest, int id, const void* data)
{
	Time& t = *static_cast<Time*>(dest);
	switch(id) {
	case FT_PCHAR: {
		const char* p = static_cast<const char*>(data);
		if(!p || Upp::StrToTime(t, p) == nullptr)
			throw std::runtime_error("Invalid Time String");
		break;
	}
	case FT_VALUE: t = *static_cast<const Value*>(data); break;
	case FT_DATE:  t = Upp::ToTime(*static_cast<const Date*>(data)); break;
	case FT_TIME:  t = *static_cast<const Time*>(data); break;
	case FT_STRING:
		if(Upp::StrToTime(t, *static_cast<const String*>(data)) == nullptr)
			throw std::runtime_error("Invalid Time String");
		break;
	default:
		throw std::runtime_error("SetToTime from unsupported field type");
	}
	return dest;
}

void* SetToBlob(void* dest, int id, const void* data)
{
	Blob& b = *static_cast<Blob*>(dest);
	switch(id) {
	case FT_BLOB: b = *static_cast<const Blob*>(data); break;
	case FT_STRING: {
		const String& s = *static_cast<const String*>(data);
		b = Blob(s.Begin(), static_cast<size_t>(s.GetCount()));
		break;
	}
	case FT_PCHAR: {
		const char* p = static_cast<const char*>(data);
		b = p ? Blob(p, std::strlen(p)) : Blob();
		break;
	}
	default:
		throw std::runtime_error("SetToBlob from unsupported field type");
	}
	return dest;
}

void* SetToValue(void* dest, int id, const void* data)
{
	Value& v = *static_cast<Value*>(dest);
	switch(id) {
	case FT_BOOL:   v = *static_cast<const bool*>(data); break;
	case FT_INT8:   v = static_cast<int>(*static_cast<const int8*>(data)); break;
	case FT_UINT8:  v = static_cast<int>(*static_cast<const uint8*>(data)); break;
	case FT_INT16:  v = static_cast<int>(*static_cast<const int16*>(data)); break;
	case FT_UINT16: v = static_cast<int>(*static_cast<const uint16*>(data)); break;
	case FT_INT32:  v = static_cast<int>(*static_cast<const int32*>(data)); break;
	case FT_UINT32: v = static_cast<int64>(*static_cast<const uint32*>(data)); break;
	case FT_INT64:  v = *static_cast<const int64*>(data); break;
	case FT_UINT64: v = static_cast<int64>(*static_cast<const uint64*>(data)); break;
	case FT_FLOAT:  v = static_cast<double>(*static_cast<const float*>(data)); break;
	case FT_DOUBLE: v = *static_cast<const double*>(data); break;
	case FT_STRING: v = *static_cast<const String*>(data); break;
	case FT_PCHAR:  v = data ? String(static_cast<const char*>(data)) : String(); break;
	case FT_DATE:   v = *static_cast<const Date*>(data); break;
	case FT_TIME:   v = *static_cast<const Time*>(data); break;
	case FT_VALUE:  v = *static_cast<const Value*>(data); break;
	default:
		throw std::runtime_error("SetToValue from unsupported field type");
	}
	return dest;
}

void SetData0(void* dest, FieldTypeId did, const void* src, FieldTypeId inid)
{
	switch(did) {
	case FT_BOOL:   SetToBool(dest, inid, src); break;
	case FT_INT8:   SetToNumeric<int8>(dest, inid, src, "SetToInt8"); break;
	case FT_INT16:  SetToNumeric<int16>(dest, inid, src, "SetToInt16"); break;
	case FT_INT32:  SetToNumeric<int32>(dest, inid, src, "SetToInt32"); break;
	case FT_INT64:  SetToNumeric<int64>(dest, inid, src, "SetToInt64"); break;
	case FT_UINT8:  SetToNumeric<uint8>(dest, inid, src, "SetToUInt8"); break;
	case FT_UINT16: SetToNumeric<uint16>(dest, inid, src, "SetToUInt16"); break;
	case FT_UINT32: SetToNumeric<uint32>(dest, inid, src, "SetToUInt32"); break;
	case FT_UINT64: SetToNumeric<uint64>(dest, inid, src, "SetToUInt64"); break;
	case FT_FLOAT:  SetToNumeric<float>(dest, inid, src, "SetToFloat"); break;
	case FT_DOUBLE: SetToNumeric<double>(dest, inid, src, "SetToDouble"); break;
	case FT_STRING: SetToString(dest, inid, src); break;
	case FT_DATE:   SetToDate(dest, inid, src); break;
	case FT_TIME:   SetToTime(dest, inid, src); break;
	case FT_BLOB:   SetToBlob(dest, inid, src); break;
	case FT_VALUE:  SetToValue(dest, inid, src); break;
	default:
		throw std::runtime_error(std::string("SetData0 unsupported destination field: ") +
		                         TypeName(did));
	}
}

bool ParseStrictUint64(const char* s, uint64& out)
{
	if(!s)
		return false;
	while(*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n')
		++s;
	const char* end = s + std::strlen(s);
	while(end > s && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n'))
		--end;
	if(s == end || *s == '-')
		return false;
	auto res = std::from_chars(s, end, out);
	return res.ec == std::errc{} && res.ptr == end;
}

bool ParseStrictInt64(const char* s, int64& out)
{
	if(!s)
		return false;
	while(*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n')
		++s;
	const char* end = s + std::strlen(s);
	while(end > s && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n'))
		--end;
	if(s == end)
		return false;
	auto res = std::from_chars(s, end, out);
	return res.ec == std::errc{} && res.ptr == end;
}

bool ParseDigits(const char*& p, const char* end, int count, int& out)
{
	if(end - p < count)
		return false;
	int val = 0;
	for(int i = 0; i < count; ++i) {
		unsigned char ch = static_cast<unsigned char>(p[i]);
		if(ch < '0' || ch > '9')
			return false;
		val = val * 10 + (ch - '0');
	}
	p += count;
	out = val;
	return true;
}

bool ParseIsoDateStrict(const String& s, Date& out)
{
	const char* p = s.Begin();
	const char* end = s.End();
	int y = 0, m = 0, d = 0;
	if(!ParseDigits(p, end, 4, y) || p == end || *p++ != '-' ||
	   !ParseDigits(p, end, 2, m) || p == end || *p++ != '-' ||
	   !ParseDigits(p, end, 2, d) || p != end)
		return false;
	Date candidate(y, m, d);
	if(!candidate.IsValid())
		return false;
	out = candidate;
	return true;
}

bool ParseIsoTimeStrict(const String& s, Time& out)
{
	const char* p = s.Begin();
	const char* end = s.End();
	int y = 0, m = 0, d = 0, hh = 0, mm = 0, ss = 0;
	if(!ParseDigits(p, end, 4, y) || p == end || *p++ != '-' ||
	   !ParseDigits(p, end, 2, m) || p == end || *p++ != '-' ||
	   !ParseDigits(p, end, 2, d) || p == end || (*p != 'T' && *p != 't' && *p != ' '))
		return false;
	++p;
	if(!ParseDigits(p, end, 2, hh) || p == end || *p++ != ':' ||
	   !ParseDigits(p, end, 2, mm) || p == end || *p++ != ':' ||
	   !ParseDigits(p, end, 2, ss))
		return false;
	if(p < end && *p == '.') {
		++p;
		const char* fracStart = p;
		while(p < end && *p >= '0' && *p <= '9')
			++p;
		if(p == fracStart)
			return false;
	}
	if(p < end && (*p == 'Z' || *p == 'z'))
		++p;
	if(p != end)
		return false;
	Time candidate(y, m, d, hh, mm, ss);
	if(!candidate.IsValid())
		return false;
	out = candidate;
	return true;
}

bool IsJsonNull(const Value& v)
{
	return v.IsVoid() || (v.IsNull() && !IsString(v));
}

bool ParseJsonBool(const Value& v, bool& out)
{
	if(v.GetType() == Upp::BOOL_V) {
		out = (bool)v;
		return true;
	}
	if(IsNumber(v)) {
		out = (double)v != 0.0;
		return true;
	}
	if(IsString(v))
		return ParseBool(String(v), out);
	return false;
}

void SetJsonError(String* err, const String& msg)
{
	if(err)
		*err = msg;
}

void AppendIndent(Upp::StringBuffer& out, int level)
{
	for(int i = 0; i < level; ++i)
		out.Cat("  ", 2);
}

void AppendJsonString(Upp::StringBuffer& out, const String& s)
{
	out.Cat(Upp::AsCString(s, INT_MAX, nullptr, Upp::ASCSTRING_JSON));
}

void AppendJsonCStr(Upp::StringBuffer& out, const char* s)
{
	out.Cat(Upp::AsCString(s ? s : "", INT_MAX, nullptr, Upp::ASCSTRING_JSON));
}

} // namespace rs_detail

template <bool IsConst>
void* FieldDef::BasicFieldValue<IsConst>::DoGet(void* dest, FieldTypeId did) const
{
	FieldTypeId id = fldDef->tid;
	const void* data = DoGet();
	bool dummy = false;
	String empty;

	if(id == FT_BIT) {
		dummy = data != nullptr;
		data = &dummy;
		id = FT_BOOL;
	}
	else if(id == FT_STRING && IsNull()) {
		data = &empty;
	}

	rs_detail::SetData0(dest, did, data, id);
	return dest;
}

template <bool IsConst>
void FieldDef::BasicFieldValue<IsConst>::DoSet(const void* data, FieldTypeId inTid)
	requires (!IsConst)
{
	bool dummy = false;
	bool isbit = false;
	FieldTypeId tid = fldDef->tid;
	void* dest = nullptr;

	if(tid == FT_BIT) {
		isbit = true;
		tid = FT_BOOL;
		dest = &dummy;
	}
	else {
		dest = const_cast<void*>(DoGet());
	}

	rs_detail::SetData0(dest, tid, data, inTid);

	if(isbit)
		lz::SetBit(base, fldDef->start, dummy);

	MarkAsSet();
}

template class FieldDef::BasicFieldValue<false>;
template class FieldDef::BasicFieldValue<true>;

void RecordSet::EnsureLayout()
{
	if(recordDef.IsLayoutDirty()) {
		if(recordCount != 0)
			throw std::logic_error("Cannot change layout of a populated RecordSet");
		if(recordDef.GetFieldCount() > 0) {
			ResetEmptyStorage();
			recordDef.PhysicalLayout();
		}
	}
}

RecordSet& RecordSet::Reserve(size_t count)
{
	EnsureLayout();
	if(count <= size_t(capacity))
		return *this;
	const size_t size = size_t(RecordSize());
	if(!size)
		throw std::logic_error("A physical record layout is required");
	if(count > size_t(INT_MAX) || rows_per_chunk > SIZE_MAX / size)
		throw std::length_error("Too many records");

	const size_t neededChunks = (count + rows_per_chunk - 1) >> rows_per_chunk_shift;
	if(neededChunks > size_t(INT_MAX) / rows_per_chunk)
		throw std::length_error("Too many records");
	const size_t chunkBytes = rows_per_chunk * size;
	chunks.Reserve(int(neededChunks));
	while(size_t(chunks.GetCount()) < neededChunks)
		chunks.Add(new char[chunkBytes]);
	capacity = int(size_t(chunks.GetCount()) * rows_per_chunk);
	return *this;
}

void RecordSet::ConstructRow(char* base)
{
	std::memset(base, 0, size_t(RecordSize()));
	for(const auto& sf : recordDef.GetCtorFields()) {
		char* field = base + sf.offset;
		switch(sf.tid) {
		case FT_STRING: new(field) String(); break;
		case FT_DATE:   new(field) Date(Null); break;
		case FT_TIME:   new(field) Time(Null); break;
		case FT_BLOB:   new(field) Blob(); break;
		case FT_VALUE:  new(field) Value(); break;
		default: break;
		}
	}
}

void RecordSet::ResetRow(int row)
{
	if(row < 0 || row >= recordCount)
		throw std::out_of_range("Invalid record index");
	DestroyRows(row, row + 1);
	ConstructRow(GetRowBaseMutable(size_t(row)));
}

void RecordSet::CopyRowFrom(int dstRow, const ConstRecord& src)
{
	if(dstRow < 0 || dstRow >= recordCount)
		throw std::out_of_range("Invalid record index");
	const int fc = GetFieldCount();
	if(!src.IsValid() || src.GetFieldCount() != fc)
		throw std::invalid_argument("Source record schema does not match destination RecordSet");
	for(int c = 0; c < fc; ++c) {
		if(recordDef.GetFieldDef(c).GetFieldType() != src.rdef->GetFieldDef(c).GetFieldType())
			throw std::invalid_argument("Source column type does not match destination RecordSet");
	}
	char* dstBase = GetRowBaseMutable(size_t(dstRow));
	const char* srcBase = static_cast<const char*>(src.base);
	for(int c = 0; c < fc; ++c) {
		const FieldDef& dfd = recordDef.GetFieldDef(c);
		const FieldDef& sfd = src.rdef->GetFieldDef(c);
		if(sfd.FieldIsNull(srcBase)) {
			FieldValue(&dfd, dstBase).SetNull();
			continue;
		}
		const FieldTypeId tid = dfd.GetFieldType();
		switch(tid) {
		case FT_BIT:
			lz::SetBit(dstBase, dfd.GetStart(), GetBit(srcBase, sfd.GetStart()));
			dfd.MarkAsSet(dstBase);
			break;
		case FT_STRING:
			*reinterpret_cast<String*>(dstBase + dfd.GetStart()) =
			    *reinterpret_cast<const String*>(srcBase + sfd.GetStart());
			dfd.MarkAsSet(dstBase);
			break;
		case FT_BLOB:
			*reinterpret_cast<Blob*>(dstBase + dfd.GetStart()) =
			    *reinterpret_cast<const Blob*>(srcBase + sfd.GetStart());
			dfd.MarkAsSet(dstBase);
			break;
		case FT_VALUE:
			*reinterpret_cast<Value*>(dstBase + dfd.GetStart()) =
			    *reinterpret_cast<const Value*>(srcBase + sfd.GetStart());
			dfd.MarkAsSet(dstBase);
			break;
		default:
			std::memcpy(dstBase + dfd.GetStart(), srcBase + sfd.GetStart(), dfd.TypeSize());
			dfd.MarkAsSet(dstBase);
			break;
		}
	}
}

RecordSet RecordSet::Clone() const
{
	RecordDef defCopy(recordDef);
	if(defCopy.IsLayoutDirty() && defCopy.GetFieldCount() > 0)
		defCopy.PhysicalLayout();
	RecordSet out(std::move(defCopy));
	out.SetName(GetName());
	if(recordCount > 0) {
		out.Reserve(size_t(recordCount));
		for(int r = 0; r < recordCount; ++r) {
			out.AppendRecord();
			out.CopyRowFrom(r, ConstRow(r));
		}
		out.Goto(curRecord);
	}
	return out;
}

RecordSet& RecordSet::AppendRecord()
{
	EnsureLayout();
	if(recordCount == capacity)
		Reserve(size_t(capacity) + rows_per_chunk);
	ConstructRow(GetRowBaseMutable(size_t(recordCount)));
	curRecord = recordCount++;
	return *this;
}

void RecordSet::DestroyRows(int first, int end)
{
	const auto& dtorFields = recordDef.GetDtorFields();
	if(dtorFields.IsEmpty() || end <= first)
		return;
	for(const auto& sf : dtorFields) {
		for(int j = first; j < end; ++j) {
			char* field = GetRowBaseMutable(size_t(j)) + sf.offset;
			switch(sf.tid) {
			case FT_STRING: reinterpret_cast<String*>(field)->~String(); break;
			case FT_BLOB:   reinterpret_cast<Blob*>(field)->~Blob(); break;
			case FT_VALUE:  reinterpret_cast<Value*>(field)->~Value(); break;
			default: break;
			}
		}
	}
}

RecordSet& RecordSet::Erase(int i)
{
	return Erase(i, i);
}

RecordSet& RecordSet::Erase(int first, int last)
{
	first = Upp::max(0, first);
	last = Upp::min(last, recordCount - 1);
	if(last < first)
		return *this;
	DestroyRows(first, last + 1);
	const size_t size = size_t(RecordSize());
	const int removeCount = last - first + 1;
	for(int src = last + 1; src < recordCount; ++src)
		std::memcpy(GetRowBaseMutable(size_t(src - removeCount)), GetRowBase(size_t(src)), size);
	recordCount -= removeCount;
	curRecord = recordCount ? Upp::min(curRecord, recordCount - 1) : 0;
	return *this;
}

RecordSet& RecordSet::Erase(const Vector<int>& rows)
{
	if(rows.IsEmpty())
		return *this;
	Vector<int> sorted;
	for(int i : rows)
		if(i >= 0 && i < recordCount)
			sorted.Add(i);
	Upp::Sort(sorted);
	if(sorted.IsEmpty())
		return *this;

	const size_t size = size_t(RecordSize());
	int dest = sorted[0], src = dest;
	for(int i : sorted) {
		if(i < src)
			continue;
		for(int k = src; k < i; ++k, ++dest) {
			if(dest != k)
				std::memcpy(GetRowBaseMutable(size_t(dest)), GetRowBase(size_t(k)), size);
		}
		DestroyRows(i, i + 1);
		src = i + 1;
	}
	for(int k = src; k < recordCount; ++k, ++dest) {
		if(dest != k)
			std::memcpy(GetRowBaseMutable(size_t(dest)), GetRowBase(size_t(k)), size);
	}
	recordCount = dest;
	curRecord = recordCount ? Upp::min(curRecord, recordCount - 1) : 0;
	return *this;
}

RecordSet& RecordSet::EraseAll()
{
	DestroyRows(0, recordCount);
	recordCount = 0;
	curRecord = 0;
	return *this;
}

void RecordSet::FreeChunks() noexcept
{
	for(char* p : chunks)
		delete[] p;
	chunks.Clear();
}

void RecordSet::ResetEmptyStorage() noexcept
{
	ASSERT(!recordCount);
	FreeChunks();
	capacity = 0;
}

void RecordSet::Clear()
{
	*this = RecordSet();
}

RecordSet::~RecordSet()
{
	DestroyRows(0, recordCount);
	FreeChunks();
}

RecordSet& RecordSet::SetRecordDef(const RecordDef& rdf)
{
	if(recordCount != 0)
		throw std::logic_error("Cannot modify RecordDef of a populated RecordSet");
	ResetEmptyStorage();
	recordDef = rdf;
	return *this;
}

RecordSet& RecordSet::SetRecordDef(RecordDef&& rdf)
{
	if(recordCount != 0)
		throw std::logic_error("Cannot modify RecordDef of a populated RecordSet");
	ResetEmptyStorage();
	recordDef = std::move(rdf);
	return *this;
}

RecordSet& RecordSet::AppendRecordDef(const RecordDef& rdf)
{
	if(recordCount != 0)
		throw std::logic_error("Cannot modify RecordDef of a populated RecordSet");
	ResetEmptyStorage();
	recordDef.AppendRecordDef(rdf);
	return *this;
}

void RecordSet::DoSwapRecord(RecordSet::Iterator i, RecordSet::Iterator j)
{
	ASSERT(i.rset == j.rset && i.rset != nullptr);
	if(i.index == j.index)
		return;
	char* p = i.rset->GetRowBaseMutable(size_t(i.index));
	char* q = j.rset->GetRowBaseMutable(size_t(j.index));
	size_t remaining = size_t(i.rset->RecordSize());
	char buf[256];
	while(remaining > 0) {
		const size_t chunk = remaining < sizeof(buf) ? remaining : sizeof(buf);
		std::memcpy(buf, p, chunk);
		std::memcpy(p, q, chunk);
		std::memcpy(q, buf, chunk);
		p += chunk;
		q += chunk;
		remaining -= chunk;
	}
}

Value RecordSet::ToJsonValue() const
{
	Upp::ValueMap root;
	root.Add("name", String(GetName()));

	const int fc = GetFieldCount();
	Upp::ValueArray cols;
	for(int c = 0; c < fc; ++c) {
		const FieldDef& fd = recordDef.GetFieldDef(c);
		Upp::ValueMap col;
		col.Add("name", String(fd.GetFieldName()));
		col.Add("type", String(TypeName(fd.GetFieldType())));
		col.Add("nullable", fd.IsNullable());
		cols.Add(col);
	}
	root.Add("columns", cols);

	const int rc = RecordCount();
	Upp::ValueArray rows;
	for(int r = 0; r < rc; ++r) {
		const ConstRecord rec = ConstRow(r);
		Upp::ValueArray row;
		for(int c = 0; c < fc; ++c) {
			const ConstFieldValue cell = rec[c];
			if(cell.IsNull()) {
				row.Add(Value());
				continue;
			}
			const FieldTypeId tid = cell.GetFieldDef().GetFieldType();
			switch(tid) {
			case FT_BIT:    row.Add(Value(cell.Get<bit>())); break;
			case FT_BOOL:   row.Add(Value(cell.Get<bool>())); break;
			case FT_INT8:   row.Add(Value(int(cell.Get<std::int8_t>()))); break;
			case FT_INT16:  row.Add(Value(int(cell.Get<std::int16_t>()))); break;
			case FT_INT32:  row.Add(Value(int(cell.Get<std::int32_t>()))); break;
			case FT_UINT8:  row.Add(Value(int(cell.Get<std::uint8_t>()))); break;
			case FT_UINT16: row.Add(Value(int(cell.Get<std::uint16_t>()))); break;
			case FT_INT64: {
				const std::int64_t i = cell.Get<std::int64_t>();
				if(i >= -9007199254740991LL && i <= 9007199254740991LL)
					row.Add(Value(static_cast<Upp::int64>(i)));
				else {
					char buf[32];
					std::snprintf(buf, sizeof(buf), "%lld", (long long)i);
					row.Add(Value(String(buf)));
				}
				break;
			}
			case FT_UINT32: row.Add(Value(static_cast<Upp::int64>(cell.Get<std::uint32_t>()))); break;
			case FT_UINT64: {
				const std::uint64_t u = cell.Get<std::uint64_t>();
				if(u <= 9007199254740991ULL)
					row.Add(Value(static_cast<Upp::int64>(u)));
				else {
					char buf[32];
					std::snprintf(buf, sizeof(buf), "%llu", (unsigned long long)u);
					row.Add(Value(String(buf)));
				}
				break;
			}
			case FT_FLOAT: {
				const float f = cell.Get<float>();
				row.Add((std::isnan(f) || std::isinf(f)) ? Value() : Value(double(f)));
				break;
			}
			case FT_DOUBLE: {
				const double d = cell.Get<double>();
				row.Add((std::isnan(d) || std::isinf(d)) ? Value() : Value(d));
				break;
			}
			case FT_STRING: row.Add(Value(cell.Get<String>())); break;
			case FT_DATE: {
				const Date d = cell.Get<Date>();
				if(IsNull(d))
					row.Add(Value());
				else {
					char buf[16];
					std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d",
					              int(d.year), int(d.month), int(d.day));
					row.Add(Value(String(buf)));
				}
				break;
			}
			case FT_TIME: {
				const Time t = cell.Get<Time>();
				if(IsNull(t))
					row.Add(Value());
				else {
					char buf[32];
					std::snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02d",
					              int(t.year), int(t.month), int(t.day),
					              int(t.hour), int(t.minute), int(t.second));
					row.Add(Value(String(buf)));
				}
				break;
			}
			case FT_BLOB: {
				const Blob& b = cell.Get<Blob>();
				row.Add(Value(Upp::Base64Encode(b.Bytes(), int(b.Length()))));
				break;
			}
			case FT_VALUE: row.Add(cell.Get<Value>()); break;
			default:       row.Add(Value()); break;
			}
		}
		rows.Add(row);
	}
	root.Add("rows", rows);
	return root;
}

String RecordSet::ToJson(bool pretty) const
{
	Upp::StringBuffer out;
	const char* sep = pretty ? ": " : ":";
	const char* nl = pretty ? "\n" : "";
	const char* comma = pretty ? ",\n" : ",";
	const char* itemComma = pretty ? ", " : ",";

	out << '{' << nl;
	if(pretty) rs_detail::AppendIndent(out, 1);
	out << "\"name\"" << sep;
	rs_detail::AppendJsonCStr(out, GetName());
	out << comma;

	const int fc = GetFieldCount();
	if(pretty) rs_detail::AppendIndent(out, 1);
	out << "\"columns\"" << sep << '[';
	if(fc > 0) {
		out << nl;
		for(int c = 0; c < fc; ++c) {
			const FieldDef& fd = recordDef.GetFieldDef(c);
			if(pretty) rs_detail::AppendIndent(out, 2);
			out << "{\"name\"" << sep;
			rs_detail::AppendJsonCStr(out, fd.GetFieldName());
			out << itemComma << "\"type\"" << sep;
			rs_detail::AppendJsonCStr(out, TypeName(fd.GetFieldType()));
			out << itemComma << "\"nullable\"" << sep << (fd.IsNullable() ? "true" : "false") << '}';
			if(c + 1 < fc)
				out << ',';
			out << nl;
		}
		if(pretty) rs_detail::AppendIndent(out, 1);
	}
	out << ']' << comma;

	const int rc = RecordCount();
	if(pretty) rs_detail::AppendIndent(out, 1);
	out << "\"rows\"" << sep << '[';
	if(rc > 0) {
		out << nl;
		for(int r = 0; r < rc; ++r) {
			const char* base = GetRowBase(size_t(r));
			if(pretty) rs_detail::AppendIndent(out, 2);
			out << '[';
			for(int c = 0; c < fc; ++c) {
				if(c > 0)
					out << itemComma;
				const FieldDef& fd = recordDef.GetFieldDef(c);
				if(fd.FieldIsNull(base)) {
					out.Cat("null", 4);
					continue;
				}
				const char* fieldPtr = base + fd.GetStart();
				switch(fd.GetFieldType()) {
				case FT_BIT:
					out << (GetBit(base, fd.GetStart()) ? "true" : "false");
					break;
				case FT_BOOL:
					out << (*reinterpret_cast<const bool*>(fieldPtr) ? "true" : "false");
					break;
				case FT_INT8:
					out << int(*reinterpret_cast<const std::int8_t*>(fieldPtr));
					break;
				case FT_INT16:
					out << int(*reinterpret_cast<const std::int16_t*>(fieldPtr));
					break;
				case FT_INT32:
					out << int(*reinterpret_cast<const std::int32_t*>(fieldPtr));
					break;
				case FT_UINT8:
					out << int(*reinterpret_cast<const std::uint8_t*>(fieldPtr));
					break;
				case FT_UINT16:
					out << int(*reinterpret_cast<const std::uint16_t*>(fieldPtr));
					break;
				case FT_UINT32: {
					char buf[24];
					std::snprintf(buf, sizeof(buf), "%u",
					              unsigned(*reinterpret_cast<const std::uint32_t*>(fieldPtr)));
					out << buf;
					break;
				}
				case FT_INT64: {
					const std::int64_t i = *reinterpret_cast<const std::int64_t*>(fieldPtr);
					char buf[32];
					if(i >= -9007199254740991LL && i <= 9007199254740991LL)
						std::snprintf(buf, sizeof(buf), "%lld", (long long)i);
					else
						std::snprintf(buf, sizeof(buf), "\"%lld\"", (long long)i);
					out << buf;
					break;
				}
				case FT_UINT64: {
					const std::uint64_t u = *reinterpret_cast<const std::uint64_t*>(fieldPtr);
					char buf[32];
					if(u <= 9007199254740991ULL)
						std::snprintf(buf, sizeof(buf), "%llu", (unsigned long long)u);
					else
						std::snprintf(buf, sizeof(buf), "\"%llu\"", (unsigned long long)u);
					out << buf;
					break;
				}
				case FT_FLOAT: {
					const float f = *reinterpret_cast<const float*>(fieldPtr);
					if(std::isnan(f) || std::isinf(f))
						out.Cat("null", 4);
					else
						out << Upp::AsJSON(double(f));
					break;
				}
				case FT_DOUBLE: {
					const double d = *reinterpret_cast<const double*>(fieldPtr);
					if(std::isnan(d) || std::isinf(d))
						out.Cat("null", 4);
					else
						out << Upp::AsJSON(d);
					break;
				}
				case FT_STRING:
					rs_detail::AppendJsonString(out, *reinterpret_cast<const String*>(fieldPtr));
					break;
				case FT_DATE: {
					const Date d = *reinterpret_cast<const Date*>(fieldPtr);
					if(IsNull(d))
						out.Cat("null", 4);
					else {
						char buf[16];
						std::snprintf(buf, sizeof(buf), "\"%04d-%02d-%02d\"",
						              int(d.year), int(d.month), int(d.day));
						out << buf;
					}
					break;
				}
				case FT_TIME: {
					const Time t = *reinterpret_cast<const Time*>(fieldPtr);
					if(IsNull(t))
						out.Cat("null", 4);
					else {
						char buf[32];
						std::snprintf(buf, sizeof(buf), "\"%04d-%02d-%02dT%02d:%02d:%02d\"",
						              int(t.year), int(t.month), int(t.day),
						              int(t.hour), int(t.minute), int(t.second));
						out << buf;
					}
					break;
				}
				case FT_BLOB: {
					const Blob& b = *reinterpret_cast<const Blob*>(fieldPtr);
					out << '"' << Upp::Base64Encode(b.Bytes(), int(b.Length())) << '"';
					break;
				}
				case FT_VALUE:
					out << Upp::AsJSON(*reinterpret_cast<const Value*>(fieldPtr), false);
					break;
				default:
					out.Cat("null", 4);
					break;
				}
			}
			out << ']';
			if(r + 1 < rc)
				out << ',';
			out << nl;
		}
		if(pretty) rs_detail::AppendIndent(out, 1);
	}
	out << ']' << nl << '}';
	return String(out);
}

bool RecordSet::FromJsonValue(const Value& v, String* err)
{
	if(err)
		err->Clear();
	if(!IsValueMap(v)) {
		rs_detail::SetJsonError(err, "RecordSet JSON must be an object.");
		return false;
	}
	const Upp::ValueMap root(v);
	const int colsIdx = root.Find("columns");
	if(colsIdx < 0 || !IsValueArray(root.GetValue(colsIdx))) {
		rs_detail::SetJsonError(err, "RecordSet JSON missing 'columns' array.");
		return false;
	}
	const Upp::ValueArray cols = root.GetValue(colsIdx);

	RecordSet tmp;
	const int nameIdx = root.Find("name");
	if(nameIdx >= 0 && !rs_detail::IsJsonNull(root.GetValue(nameIdx))) {
		if(!IsString(root.GetValue(nameIdx))) {
			rs_detail::SetJsonError(err, "RecordSet 'name' must be a string.");
			return false;
		}
		tmp.SetName(String(root.GetValue(nameIdx)));
	}

	const int fc = cols.GetCount();
	Vector<FieldTypeId> colTypes;
	Vector<bool> colNullable;
	colTypes.Reserve(fc);
	colNullable.Reserve(fc);

	for(int c = 0; c < fc; ++c) {
		if(!IsValueMap(cols[c])) {
			rs_detail::SetJsonError(err, Upp::Format("Column %d definition must be an object.", c));
			return false;
		}
		const Upp::ValueMap col(cols[c]);
		const int cnIdx = col.Find("name");
		const int ctIdx = col.Find("type");
		if(cnIdx < 0 || !IsString(col.GetValue(cnIdx))) {
			rs_detail::SetJsonError(err, Upp::Format("Column %d missing string 'name'.", c));
			return false;
		}
		if(ctIdx < 0 || !IsString(col.GetValue(ctIdx))) {
			rs_detail::SetJsonError(err, Upp::Format("Column %d missing string 'type'.", c));
			return false;
		}
		const String colName = col.GetValue(cnIdx);
		const String typeStr = col.GetValue(ctIdx);
		const FieldTypeId tid = ParseTypeName(typeStr);
		if(tid == FT_UNKNOWN) {
			rs_detail::SetJsonError(err, Upp::Format("Column '%s' has unknown type '%s'.", colName, typeStr));
			return false;
		}
		bool nullable = true;
		const int nuIdx = col.Find("nullable");
		if(nuIdx >= 0 && !rs_detail::IsJsonNull(col.GetValue(nuIdx))) {
			if(!rs_detail::ParseJsonBool(col.GetValue(nuIdx), nullable)) {
				rs_detail::SetJsonError(err, Upp::Format("Column '%s' has invalid 'nullable' value.", colName));
				return false;
			}
		}
		tmp.AddField(colName, tid, nullable);
		colTypes.Add(tid);
		colNullable.Add(nullable);
	}
	if(fc > 0)
		tmp.PhysicalLayout();

	const int rowsIdx = root.Find("rows");
	if(rowsIdx >= 0 && !rs_detail::IsJsonNull(root.GetValue(rowsIdx))) {
		if(!IsValueArray(root.GetValue(rowsIdx))) {
			rs_detail::SetJsonError(err, "RecordSet 'rows' must be an array.");
			return false;
		}
		const Upp::ValueArray rows = root.GetValue(rowsIdx);
		if(fc == 0 && rows.GetCount() > 0) {
			rs_detail::SetJsonError(err, "RecordSet JSON has rows but no columns.");
			return false;
		}
		if(rows.GetCount() > 0)
			tmp.Reserve(size_t(rows.GetCount()));
		for(int r = 0; r < rows.GetCount(); ++r) {
			if(!IsValueArray(rows[r])) {
				rs_detail::SetJsonError(err, Upp::Format("Row %d must be an array.", r));
				return false;
			}
			const Upp::ValueArray row = rows[r];
			if(row.GetCount() != fc) {
				rs_detail::SetJsonError(err, Upp::Format("Row %d has %d value(s); expected %d.", r, row.GetCount(), fc));
				return false;
			}
			tmp.AppendRecord();
			Record rec = tmp.Row(r);
			for(int c = 0; c < fc; ++c) {
				const Value& cellVal = row[c];
				FieldValue dst = rec[c];
				if(rs_detail::IsJsonNull(cellVal)) {
					if(!colNullable[c]) {
						rs_detail::SetJsonError(err, Upp::Format("Row %d column %d is null but column is non-nullable.", r, c));
						return false;
					}
					dst.SetNull();
					continue;
				}
				const FieldTypeId tid = colTypes[c];
				switch(tid) {
				case FT_BIT: {
					bool b = false;
					if(!rs_detail::ParseJsonBool(cellVal, b)) {
						rs_detail::SetJsonError(err, Upp::Format("Row %d column %d invalid bit value.", r, c));
						return false;
					}
					dst.SetBit(b);
					break;
				}
				case FT_BOOL: {
					bool b = false;
					if(!rs_detail::ParseJsonBool(cellVal, b)) {
						rs_detail::SetJsonError(err, Upp::Format("Row %d column %d invalid bool value.", r, c));
						return false;
					}
					dst.Set(b);
					break;
				}
				case FT_INT8:
				case FT_INT16:
				case FT_INT32:
				case FT_INT64: {
					int64 iv = 0;
					if(cellVal.GetType() == Upp::INT64_V || cellVal.GetType() == Upp::INT_V)
						iv = (int64)cellVal;
					else if(cellVal.GetType() == Upp::BOOL_V) {
						rs_detail::SetJsonError(err, Upp::Format("Row %d column %d invalid integer value.", r, c));
						return false;
					}
					else if(IsNumber(cellVal))
						iv = static_cast<int64>((double)cellVal);
					else if(IsString(cellVal)) {
						if(!rs_detail::ParseStrictInt64(String(cellVal), iv)) {
							rs_detail::SetJsonError(err, Upp::Format("Row %d column %d invalid integer value.", r, c));
							return false;
						}
					}
					else {
						rs_detail::SetJsonError(err, Upp::Format("Row %d column %d invalid integer value.", r, c));
						return false;
					}
					if(tid == FT_INT8) {
						if(iv < std::numeric_limits<std::int8_t>::min() ||
						   iv > std::numeric_limits<std::int8_t>::max()) {
							rs_detail::SetJsonError(err, Upp::Format("Row %d column %d int8 out of range.", r, c));
							return false;
						}
						dst.Set(static_cast<std::int8_t>(iv));
					}
					else if(tid == FT_INT16) {
						if(iv < std::numeric_limits<std::int16_t>::min() ||
						   iv > std::numeric_limits<std::int16_t>::max()) {
							rs_detail::SetJsonError(err, Upp::Format("Row %d column %d int16 out of range.", r, c));
							return false;
						}
						dst.Set(static_cast<std::int16_t>(iv));
					}
					else if(tid == FT_INT32) {
						if(iv < std::numeric_limits<std::int32_t>::min() ||
						   iv > std::numeric_limits<std::int32_t>::max()) {
							rs_detail::SetJsonError(err, Upp::Format("Row %d column %d int32 out of range.", r, c));
							return false;
						}
						dst.Set(static_cast<std::int32_t>(iv));
					}
					else {
						dst.Set(static_cast<std::int64_t>(iv));
					}
					break;
				}
				case FT_UINT8:
				case FT_UINT16:
				case FT_UINT32:
				case FT_UINT64: {
					uint64 uv = 0;
					if(cellVal.GetType() == Upp::INT64_V || cellVal.GetType() == Upp::INT_V) {
						int64 iv = (int64)cellVal;
						if(iv < 0) {
							rs_detail::SetJsonError(err, Upp::Format("Row %d column %d negative value for unsigned column.", r, c));
							return false;
						}
						uv = static_cast<uint64>(iv);
					}
					else if(cellVal.GetType() == Upp::BOOL_V) {
						rs_detail::SetJsonError(err, Upp::Format("Row %d column %d invalid unsigned value.", r, c));
						return false;
					}
					else if(IsNumber(cellVal)) {
						double dv = (double)cellVal;
						if(dv < 0.0 || std::isnan(dv) || std::isinf(dv)) {
							rs_detail::SetJsonError(err, Upp::Format("Row %d column %d invalid unsigned value.", r, c));
							return false;
						}
						uv = static_cast<uint64>(dv);
					}
					else if(IsString(cellVal)) {
						if(!rs_detail::ParseStrictUint64(String(cellVal), uv)) {
							rs_detail::SetJsonError(err, Upp::Format("Row %d column %d invalid unsigned integer string.", r, c));
							return false;
						}
					}
					else {
						rs_detail::SetJsonError(err, Upp::Format("Row %d column %d invalid unsigned value.", r, c));
						return false;
					}
					if(tid == FT_UINT8) {
						if(uv > std::numeric_limits<std::uint8_t>::max()) {
							rs_detail::SetJsonError(err, Upp::Format("Row %d column %d uint8 out of range.", r, c));
							return false;
						}
						dst.Set(static_cast<std::uint8_t>(uv));
					}
					else if(tid == FT_UINT16) {
						if(uv > std::numeric_limits<std::uint16_t>::max()) {
							rs_detail::SetJsonError(err, Upp::Format("Row %d column %d uint16 out of range.", r, c));
							return false;
						}
						dst.Set(static_cast<std::uint16_t>(uv));
					}
					else if(tid == FT_UINT32) {
						if(uv > std::numeric_limits<std::uint32_t>::max()) {
							rs_detail::SetJsonError(err, Upp::Format("Row %d column %d uint32 out of range.", r, c));
							return false;
						}
						dst.Set(static_cast<std::uint32_t>(uv));
					}
					else {
						dst.Set(static_cast<std::uint64_t>(uv));
					}
					break;
				}
				case FT_FLOAT:
				case FT_DOUBLE: {
					double dv = 0.0;
					if(IsNumber(cellVal))
						dv = (double)cellVal;
					else if(IsString(cellVal)) {
						dv = Upp::ScanDouble(String(cellVal));
						if(IsNull(dv)) {
							rs_detail::SetJsonError(err, Upp::Format("Row %d column %d invalid float value.", r, c));
							return false;
						}
					}
					else {
						rs_detail::SetJsonError(err, Upp::Format("Row %d column %d invalid float value.", r, c));
						return false;
					}
					if(tid == FT_FLOAT) dst.Set(static_cast<float>(dv));
					else                dst.Set(dv);
					break;
				}
				case FT_STRING: {
					if(!IsString(cellVal)) {
						rs_detail::SetJsonError(err, Upp::Format("Row %d column %d expected string.", r, c));
						return false;
					}
					dst.Set(String(cellVal));
					break;
				}
				case FT_DATE: {
					Date d;
					if(!IsString(cellVal) || !rs_detail::ParseIsoDateStrict(String(cellVal), d)) {
						rs_detail::SetJsonError(err, Upp::Format("Row %d column %d invalid ISO date.", r, c));
						return false;
					}
					dst.Set(d);
					break;
				}
				case FT_TIME: {
					Time t;
					if(!IsString(cellVal) || !rs_detail::ParseIsoTimeStrict(String(cellVal), t)) {
						rs_detail::SetJsonError(err, Upp::Format("Row %d column %d invalid ISO timestamp.", r, c));
						return false;
					}
					dst.Set(t);
					break;
				}
				case FT_BLOB: {
					if(!IsString(cellVal)) {
						rs_detail::SetJsonError(err, Upp::Format("Row %d column %d expected base64 string for blob.", r, c));
						return false;
					}
					String raw = Upp::Base64Decode(String(cellVal));
					Blob b(raw.Begin(), static_cast<size_t>(raw.GetCount()));
					dst.Set(std::move(b));
					break;
				}
				case FT_VALUE:
					dst.Set(cellVal);
					break;
				default:
					rs_detail::SetJsonError(err, Upp::Format("Row %d column %d unsupported type.", r, c));
					return false;
				}
			}
		}
	}
	tmp.First();
	*this = std::move(tmp);
	return true;
}

bool RecordSet::FromJson(const String& json, String* err)
{
	if(err)
		err->Clear();
	Value v = Upp::ParseJSON(json);
	if(IsError(v)) {
		rs_detail::SetJsonError(err, GetErrorText(v));
		return false;
	}
	return FromJsonValue(v, err);
}

END_NAMESPACE
