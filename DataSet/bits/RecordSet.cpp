#include "../DataSet.h"
#include <charconv>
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

END_NAMESPACE
