#include "../DataSet.h"
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace Upp {
using recordsetIter = lz::RecordSet::Iterator;
template <>
inline void IterSwap<recordsetIter>(recordsetIter i, recordsetIter j)
{
	lz::RecordSet::DoSwapRecord(i, j);
}
}

BEGIN_NAMESPACE_LZ

int RecordSet::CompareRecords(const Record& lhs, const Record& rhs, const Vector<int>& by)
{
	for(int i = 0; i < by.GetCount(); ++i) {
		int col = by[i];
		bool desc = col < 0;
		int comp = 0;

		if(desc)
			col = -col;
		--col;

		FieldDef::FieldValue l = lhs[col], r = rhs[col];
		if(l.IsNull()) {
			comp = r.IsNull() ? 0 : -1;
		}
		else if(r.IsNull()) {
			comp = 1;
		}
		else if(l.GetFieldDef().GetFieldType() == FT_BIT) {
			comp = static_cast<int>(l.Get<bit>()) - static_cast<int>(r.Get<bit>());
		}
		else {
			comp = compare(l.GetFieldDef().GetFieldType(), l.location(), r.location());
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
	for(int key : by)
		if(key == 0 || key > GetFieldCount() || key < -GetFieldCount())
			throw std::out_of_range("Sort fields are one-based");
	if(by.IsEmpty() || recordCount < 2)
		return;

	Upp::Sort(*this, [&](const Record& lhs, const Record& rhs) {
		return CompareRecords(lhs, rhs, by) < 0;
	});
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

String FieldDef::FieldValue::ToString() const
{
	String s;
	return IsNull() ? String("Null") : Get(s);
}

String SqlFieldValue(FieldDef::FieldValue v)
{
	if(v.IsNull())
		return "NULL";
	String s;
	return SqlFieldValue1(v.Get(s));
}

const void* FieldDef::FieldValue::DoGet() const
{
	return fldDef->tid == FT_BIT
	           ? (GetBit(base, fldDef->start) ? reinterpret_cast<const void*>(ptruint(1)) : nullptr)
	           : static_cast<const void*>(location());
}

void FieldDef::FieldValue::SetNull()
{
	if(!fldDef->IsNullable() || IsNull())
		return;
	switch(fldDef->tid) {
	case FT_STRING: reinterpret_cast<String*>(location())->Clear(); break;
	case FT_DATE:   *reinterpret_cast<Date*>(location()) = Null; break;
	case FT_TIME:   *reinterpret_cast<Time*>(location()) = Null; break;
	case FT_BLOB:   *reinterpret_cast<Blob*>(location()) = Blob(); break;
	case FT_VALUE:  *reinterpret_cast<Value*>(location()) = Null; break;
	default: break;
	}
	MarkAsNotSet();
}

static bool ParseUnsigned64(const char* s, uint64& out)
{
	if(!s)
		return false;
	while(*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n')
		++s;
	const char* end = s + std::strlen(s);
	auto res = std::from_chars(s, end, out);
	return res.ec == std::errc{};
}

static void* SetToBool(void* dest, int id, const void* data)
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
static void* SetToNumeric(void* dest, int id, const void* data, const char* fnName)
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

static void* SetToString(void* dest, int id, const void* data)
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

static void* SetToDate(void* dest, int id, const void* data)
{
	Date& d = *static_cast<Date*>(dest);
	switch(id) {
	case FT_DATE:  d = *static_cast<const Date*>(data); break;
	case FT_TIME:  d = *static_cast<const Time*>(data); break;
	case FT_VALUE: d = *static_cast<const Value*>(data); break;
	case FT_PCHAR: {
		const char* p = static_cast<const char*>(data);
		if(!p || StrToDate(d, p) == nullptr)
			throw Upp::Exc("Invalid Date String");
		break;
	}
	case FT_STRING:
		if(StrToDate(d, *static_cast<const String*>(data)) == nullptr)
			throw Upp::Exc("Invalid Date String");
		break;
	default:
		throw Upp::Exc("SetToDate from unsupported field type");
	}
	return dest;
}

static void* SetToTime(void* dest, int id, const void* data)
{
	Time& t = *static_cast<Time*>(dest);
	switch(id) {
	case FT_PCHAR: {
		const char* p = static_cast<const char*>(data);
		if(!p || StrToTime(t, p) == nullptr)
			throw Upp::Exc("Invalid Time String");
		break;
	}
	case FT_VALUE: t = *static_cast<const Value*>(data); break;
	case FT_DATE:  t = ToTime(*static_cast<const Date*>(data)); break;
	case FT_TIME:  t = *static_cast<const Time*>(data); break;
	case FT_STRING:
		if(StrToTime(t, *static_cast<const String*>(data)) == nullptr)
			throw Upp::Exc("Invalid Time String");
		break;
	default:
		throw Upp::Exc("SetToTime from unsupported field type");
	}
	return dest;
}

static void* SetToBlob(void* dest, int id, const void* data)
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

static void* SetToValue(void* dest, int id, const void* data)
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

static void SetData0(void* dest, FieldTypeId did, const void* src, FieldTypeId inid)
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

void* FieldDef::FieldValue::DoGet(void* dest, FieldTypeId did) const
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

	SetData0(dest, did, data, id);
	return dest;
}

void FieldDef::FieldValue::DoSet(const void* data, FieldTypeId inTid)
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

	SetData0(dest, tid, data, inTid);

	if(isbit)
		lz::SetBit(const_cast<void*>(base), fldDef->start, dummy);

	MarkAsSet();
}

String& operator<<(String& lhs, const FieldDef::FieldValue& rhs)
{
	String s;
	return lhs << rhs.Get(s);
}

RecordSet& RecordSet::Reserve(size_t count)
{
	if(count <= size_t(capacity))
		return *this;
	const size_t size = RecordSize();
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
	memset(base, 0, RecordSize());
	for(int i = 0; i < GetFieldCount(); ++i) {
		const FieldDef& f = recordDef.GetFieldDef(i);
		switch(f.tid) {
		case FT_STRING: new(base + f.start) String(); break;
		case FT_DATE:   new(base + f.start) Date(Null); break;
		case FT_TIME:   new(base + f.start) Time(Null); break;
		case FT_BLOB:   new(base + f.start) Blob(); break;
		case FT_VALUE:  new(base + f.start) Value(); break;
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

RecordSet& RecordSet::AppendRecord()
{
	if(recordCount == capacity)
		Reserve(size_t(capacity) + rows_per_chunk);
	ConstructRow(GetRowBaseMutable(size_t(recordCount)));
	curRecord = recordCount++;
	return *this;
}

void RecordSet::DestroyRows(int first, int end)
{
	for(int i = 0; i < GetFieldCount(); ++i) {
		const FieldDef& f = recordDef.GetFieldDef(i);
		if(f.tid != FT_STRING && f.tid != FT_BLOB && f.tid != FT_VALUE)
			continue;
		for(int j = first; j < end; ++j) {
			char* field = GetRowBaseMutable(size_t(j)) + f.start;
			switch(f.tid) {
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
	const size_t size = RecordSize();
	const int removeCount = last - first + 1;
	for(int src = last + 1; src < recordCount; ++src)
		memcpy(GetRowBaseMutable(size_t(src - removeCount)), GetRowBase(size_t(src)), size);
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

	const size_t size = RecordSize();
	int dest = sorted[0], src = dest;
	for(int i : sorted) {
		if(i < src)
			continue;
		for(int k = src; k < i; ++k, ++dest) {
			if(dest != k)
				memcpy(GetRowBaseMutable(size_t(dest)), GetRowBase(size_t(k)), size);
		}
		DestroyRows(i, i + 1);
		src = i + 1;
	}
	for(int k = src; k < recordCount; ++k, ++dest) {
		if(dest != k)
			memcpy(GetRowBaseMutable(size_t(dest)), GetRowBase(size_t(k)), size);
	}
	recordCount = dest;
	curRecord = recordCount ? Upp::min(curRecord, recordCount - 1) : 0;
	return *this;
}

RecordSet& RecordSet::EraseAll()
{
	return Erase(0, recordCount - 1);
}

void RecordSet::FreeChunks()
{
	for(char* p : chunks)
		delete[] p;
	chunks.Clear();
}

void RecordSet::ResetEmptyStorage()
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
	if(RecordCount() != 0) {
		LOG("RecordSet::SetRecordDef()-Modifying the RecordDef for a populated RecordSet ignored!");
	}
	else {
		ResetEmptyStorage();
		recordDef = rdf;
	}
	return *this;
}

RecordSet& RecordSet::SetRecordDef(RecordDef&& rdf)
{
	if(RecordCount() != 0) {
		LOG("RecordSet::SetRecordDef()-Modifying the RecordDef for a populated RecordSet ignored!");
	}
	else {
		ResetEmptyStorage();
		recordDef = std::move(rdf);
	}
	return *this;
}

RecordSet& RecordSet::AppendRecordDef(const RecordDef& rdf)
{
	if(RecordCount() != 0) {
		LOG("RecordSet::AppendRecordDef()-Modifying the RecordDef for a populated RecordSet ignored!");
	}
	else {
		ResetEmptyStorage();
		recordDef.AppendRecordDef(rdf);
	}
	return *this;
}

void RecordSet::DoSwapRecord(RecordSet::Iterator i, RecordSet::Iterator j)
{
	ASSERT(i.rset == j.rset && i.rset != nullptr);
	if(i.index == j.index)
		return;
	char* p = i.rset->GetRowBaseMutable(size_t(i.index));
	char* q = j.rset->GetRowBaseMutable(size_t(j.index));
	const int sz = i.rset->RecordSize();
	for(int k = 0; k < sz; ++k)
		Swap(p[k], q[k]);
}

namespace {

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

} // namespace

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
		const Record rec = (*this)[r];
		Upp::ValueArray row;
		for(int c = 0; c < fc; ++c) {
			const FieldDef::FieldValue cell = rec[c];
			if(cell.IsNull()) {
				row.Add(Value());
				continue;
			}
			const FieldTypeId tid = cell.GetFieldDef().GetFieldType();
			switch(tid) {
			case FT_BIT:    row.Add(Value(cell.Get<bit>())); break;
			case FT_BOOL:   row.Add(Value(cell.Get<bool>())); break;
			case FT_INT8:   row.Add(Value((int)cell.Get<std::int8_t>())); break;
			case FT_INT16:  row.Add(Value((int)cell.Get<std::int16_t>())); break;
			case FT_INT32:  row.Add(Value((int)cell.Get<std::int32_t>())); break;
			case FT_UINT8:  row.Add(Value((int)cell.Get<std::uint8_t>())); break;
			case FT_UINT16: row.Add(Value((int)cell.Get<std::uint16_t>())); break;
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
				row.Add((std::isnan(f) || std::isinf(f)) ? Value() : Value((double)f));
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
					std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d", (int)d.year, (int)d.month, (int)d.day);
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
					              (int)t.year, (int)t.month, (int)t.day,
					              (int)t.hour, (int)t.minute, (int)t.second);
					row.Add(Value(String(buf)));
				}
				break;
			}
			case FT_BLOB: {
				const Blob& b = cell.Get<Blob>();
				row.Add(Value(Upp::Base64Encode(b.Bytes(), (int)b.Length())));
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
	return Upp::AsJSON(ToJsonValue(), pretty);
}

bool RecordSet::FromJsonValue(const Value& v, String* err)
{
	if(err)
		err->Clear();
	if(!IsValueMap(v)) {
		SetJsonError(err, "RecordSet JSON must be an object.");
		return false;
	}
	const Upp::ValueMap root(v);
	const int colsIdx = root.Find("columns");
	if(colsIdx < 0 || !IsValueArray(root.GetValue(colsIdx))) {
		SetJsonError(err, "RecordSet JSON missing 'columns' array.");
		return false;
	}
	const Upp::ValueArray cols = root.GetValue(colsIdx);

	RecordSet tmp;
	const int nameIdx = root.Find("name");
	if(nameIdx >= 0 && !IsJsonNull(root.GetValue(nameIdx))) {
		if(!IsString(root.GetValue(nameIdx))) {
			SetJsonError(err, "RecordSet 'name' must be a string.");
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
			SetJsonError(err, Upp::Format("Column %d definition must be an object.", c));
			return false;
		}
		const Upp::ValueMap col(cols[c]);
		const int cnIdx = col.Find("name");
		const int ctIdx = col.Find("type");
		if(cnIdx < 0 || !IsString(col.GetValue(cnIdx))) {
			SetJsonError(err, Upp::Format("Column %d missing string 'name'.", c));
			return false;
		}
		if(ctIdx < 0 || !IsString(col.GetValue(ctIdx))) {
			SetJsonError(err, Upp::Format("Column %d missing string 'type'.", c));
			return false;
		}
		const String colName = col.GetValue(cnIdx);
		const String typeStr = col.GetValue(ctIdx);
		const FieldTypeId tid = ParseTypeName(typeStr);
		if(tid == FT_UNKNOWN) {
			SetJsonError(err, Upp::Format("Column '%s' has unknown type '%s'.", colName, typeStr));
			return false;
		}
		bool nullable = true;
		const int nuIdx = col.Find("nullable");
		if(nuIdx >= 0 && !IsJsonNull(col.GetValue(nuIdx))) {
			if(!ParseJsonBool(col.GetValue(nuIdx), nullable)) {
				SetJsonError(err, Upp::Format("Column '%s' has invalid 'nullable' value.", colName));
				return false;
			}
		}
		tmp.AddField(colName, tid).SetNullable(nullable);
		colTypes.Add(tid);
		colNullable.Add(nullable);
	}
	tmp.PhysicalLayout();

	const int rowsIdx = root.Find("rows");
	if(rowsIdx >= 0 && !IsJsonNull(root.GetValue(rowsIdx))) {
		if(!IsValueArray(root.GetValue(rowsIdx))) {
			SetJsonError(err, "RecordSet 'rows' must be an array.");
			return false;
		}
		const Upp::ValueArray rows = root.GetValue(rowsIdx);
		tmp.Reserve(rows.GetCount());
		for(int r = 0; r < rows.GetCount(); ++r) {
			if(!IsValueArray(rows[r])) {
				SetJsonError(err, Upp::Format("Row %d must be an array.", r));
				return false;
			}
			const Upp::ValueArray row = rows[r];
			if(row.GetCount() != fc) {
				SetJsonError(err, Upp::Format("Row %d has %d value(s); expected %d.", r, row.GetCount(), fc));
				return false;
			}
			tmp.Append();
			Record rec = tmp[r];
			for(int c = 0; c < fc; ++c) {
				const Value& cellVal = row[c];
				FieldValue dst = rec[c];
				if(IsJsonNull(cellVal)) {
					if(!colNullable[c]) {
						SetJsonError(err, Upp::Format("Row %d column %d is null but column is non-nullable.", r, c));
						return false;
					}
					dst.SetNull();
					continue;
				}
				const FieldTypeId tid = colTypes[c];
				switch(tid) {
				case FT_BIT: {
					bool b = false;
					if(!ParseJsonBool(cellVal, b)) {
						SetJsonError(err, Upp::Format("Row %d column %d invalid bit value.", r, c));
						return false;
					}
					dst.SetBit(b);
					break;
				}
				case FT_BOOL: {
					bool b = false;
					if(!ParseJsonBool(cellVal, b)) {
						SetJsonError(err, Upp::Format("Row %d column %d invalid bool value.", r, c));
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
					if(cellVal.GetType() == Upp::INT64_V || cellVal.GetType() == Upp::INT_V || cellVal.GetType() == Upp::BOOL_V)
						iv = (int64)cellVal;
					else if(IsNumber(cellVal))
						iv = static_cast<int64>((double)cellVal);
					else if(IsString(cellVal)) {
						if(!ParseStrictInt64(String(cellVal), iv)) {
							SetJsonError(err, Upp::Format("Row %d column %d invalid integer value.", r, c));
							return false;
						}
					}
					else {
						SetJsonError(err, Upp::Format("Row %d column %d invalid integer value.", r, c));
						return false;
					}
					if(tid == FT_INT8)       dst.Set(static_cast<std::int8_t>(iv));
					else if(tid == FT_INT16) dst.Set(static_cast<std::int16_t>(iv));
					else if(tid == FT_INT32) dst.Set(static_cast<std::int32_t>(iv));
					else                     dst.Set(static_cast<std::int64_t>(iv));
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
							SetJsonError(err, Upp::Format("Row %d column %d negative value for unsigned column.", r, c));
							return false;
						}
						uv = static_cast<uint64>(iv);
					}
					else if(IsNumber(cellVal)) {
						double dv = (double)cellVal;
						if(dv < 0.0 || std::isnan(dv) || std::isinf(dv)) {
							SetJsonError(err, Upp::Format("Row %d column %d invalid unsigned value.", r, c));
							return false;
						}
						uv = static_cast<uint64>(dv);
					}
					else if(IsString(cellVal)) {
						if(!ParseStrictUint64(String(cellVal), uv)) {
							SetJsonError(err, Upp::Format("Row %d column %d invalid unsigned integer string.", r, c));
							return false;
						}
					}
					else {
						SetJsonError(err, Upp::Format("Row %d column %d invalid unsigned value.", r, c));
						return false;
					}
					if(tid == FT_UINT8)       dst.Set(static_cast<std::uint8_t>(uv));
					else if(tid == FT_UINT16) dst.Set(static_cast<std::uint16_t>(uv));
					else if(tid == FT_UINT32) dst.Set(static_cast<std::uint32_t>(uv));
					else                      dst.Set(static_cast<std::uint64_t>(uv));
					break;
				}
				case FT_FLOAT:
				case FT_DOUBLE: {
					double dv = 0.0;
					if(IsNumber(cellVal))
						dv = (double)cellVal;
					else if(IsString(cellVal)) {
						dv = ScanDouble(String(cellVal));
						if(IsNull(dv)) {
							SetJsonError(err, Upp::Format("Row %d column %d invalid float value.", r, c));
							return false;
						}
					}
					else {
						SetJsonError(err, Upp::Format("Row %d column %d invalid float value.", r, c));
						return false;
					}
					if(tid == FT_FLOAT) dst.Set(static_cast<float>(dv));
					else                dst.Set(dv);
					break;
				}
				case FT_STRING: {
					if(!IsString(cellVal)) {
						SetJsonError(err, Upp::Format("Row %d column %d expected string.", r, c));
						return false;
					}
					dst.Set(String(cellVal));
					break;
				}
				case FT_DATE: {
					Date d;
					if(!IsString(cellVal) || !ParseIsoDateStrict(String(cellVal), d)) {
						SetJsonError(err, Upp::Format("Row %d column %d invalid ISO date.", r, c));
						return false;
					}
					dst.Set(d);
					break;
				}
				case FT_TIME: {
					Time t;
					if(!IsString(cellVal) || !ParseIsoTimeStrict(String(cellVal), t)) {
						SetJsonError(err, Upp::Format("Row %d column %d invalid ISO timestamp.", r, c));
						return false;
					}
					dst.Set(t);
					break;
				}
				case FT_BLOB: {
					if(!IsString(cellVal)) {
						SetJsonError(err, Upp::Format("Row %d column %d expected base64 string for blob.", r, c));
						return false;
					}
					String raw = Upp::Base64Decode(String(cellVal));
					Blob b(raw.Begin(), static_cast<size_t>(raw.GetCount()));
					dst.Set(b);
					break;
				}
				case FT_VALUE:
					dst.Set(cellVal);
					break;
				default:
					SetJsonError(err, Upp::Format("Row %d column %d unsupported type.", r, c));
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
		SetJsonError(err, GetErrorText(v));
		return false;
	}
	return FromJsonValue(v, err);
}

END_NAMESPACE
