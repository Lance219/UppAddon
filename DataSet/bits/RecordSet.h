#pragma once

#include "FieldValue.h"
#include "RecordDef.h"

BEGIN_NAMESPACE_LZ

class RecordSet {
public:
	class RecordSetNField;

	template <bool IsConst>
	class BasicRecord;
	using Record = BasicRecord<false>;
	using ConstRecord = BasicRecord<true>;

	template <bool IsConst>
	class BasicIterator;
	using Iterator = BasicIterator<false>;
	using ConstIterator = BasicIterator<true>;

	using FieldValue = FieldDef::FieldValue;
	using ConstFieldValue = FieldDef::ConstFieldValue;

	struct SortKey : Moveable<SortKey> {
		const FieldDef* def;
		int dir; // +1 ascending, -1 descending
	};

	RecordSet() noexcept
		: recordCount(0)
		, capacity(0)
		, curRecord(0)
	{
		name[0] = '\0';
	}

	explicit RecordSet(RecordDef&& recordDef) noexcept
		: recordDef(std::move(recordDef))
		, recordCount(0)
		, capacity(0)
		, curRecord(0)
	{
		name[0] = '\0';
	}

	RecordSet(RecordSet&& rs) noexcept
		: recordDef(std::move(rs.recordDef))
		, chunks(std::move(rs.chunks))
		, recordCount(rs.recordCount)
		, capacity(rs.capacity)
		, curRecord(rs.curRecord)
	{
		SetName(rs.GetName());
		rs.chunks.Clear();
		rs.recordCount = rs.capacity = rs.curRecord = 0;
		rs.name[0] = '\0';
	}

	RecordSet& operator=(RecordSet&& rs) noexcept
	{
		if(this != &rs) {
			DestroyRows(0, recordCount);
			FreeChunks();
			recordDef = std::move(rs.recordDef);
			chunks = std::move(rs.chunks);
			recordCount = rs.recordCount;
			capacity = rs.capacity;
			curRecord = rs.curRecord;
			SetName(rs.GetName());
			rs.chunks.Clear();
			rs.recordCount = rs.capacity = rs.curRecord = 0;
			rs.name[0] = '\0';
		}
		return *this;
	}

	~RecordSet();

	RecordSet Clone() const;

	RecordSet& SetName(const char* s) noexcept
	{
		if(s != name)
			std::snprintf(name, sizeof(name), "%.*s", int(max_name_len), s ? s : "");
		return *this;
	}

	const char* GetName() const noexcept { return name; }

	const char* GetRowBase(size_t row) const noexcept
	{
		const size_t ci = row >> rows_per_chunk_shift;
		if(ci >= size_t(chunks.GetCount()))
			return nullptr;
		return chunks[int(ci)] + (row & rows_per_chunk_mask) * size_t(RecordSize());
	}

	int GetFieldIndex(const char* fldName) const { return recordDef.GetFieldIndex(fldName); }
	int GetFieldCount() const noexcept { return recordDef.GetFieldCount(); }
	const RecordDef& GetRecordDef() const noexcept { return recordDef; }

	String ToString() const;
	Upp::Value ToJsonValue() const;
	String ToJson(bool pretty = false) const;
	bool FromJsonValue(const Upp::Value& v, String* err = nullptr);
	bool FromJson(const String& json, String* err = nullptr);

	void Clear();

	RecordSet& SetRecordDef(const RecordDef& rdf);
	RecordSet& SetRecordDef(RecordDef&& rdf);
	RecordSet& AppendRecordDef(const RecordDef& rdf);
	RecordSet& Reserve(size_t count);

	template <class T>
	RecordSetNField AddField(const char* fieldname, bool nullable = true);
	RecordSetNField AddField(const char* fieldname, FieldTypeId id, bool nullable = true);

	RecordSet& PhysicalLayout()
	{
		if(recordCount)
			throw std::logic_error("Cannot change a populated record layout");
		ResetEmptyStorage();
		recordDef.PhysicalLayout();
		return *this;
	}

	Iterator begin() noexcept;
	Iterator end() noexcept;
	ConstIterator begin() const noexcept;
	ConstIterator end() const noexcept;
	ConstIterator cbegin() const noexcept;
	ConstIterator cend() const noexcept;

	// Legacy accessors returning Iterator even on const RecordSet for downstream compatibility.
	Iterator Begin() const noexcept;
	Iterator End() const noexcept;

	void Sort(const Vector<int>& fields);
	void Sort(const char* sortby) { Sort(ParseSortBy(sortby)); }

	RecordSet& Erase(int i);
	RecordSet& Erase(int i, int j);
	RecordSet& Erase(const Vector<int>& i);
	RecordSet& EraseAll();

	// Positions cursor to the newly appended row.
	RecordSet& Append() { return AppendRecord(); }
	RecordSet& AppendRecord();

	void First() noexcept { curRecord = 0; }
	void Last() noexcept { curRecord = recordCount ? recordCount - 1 : 0; }
	void Next() noexcept
	{
		if(!Eof()) [[likely]]
			++curRecord;
	}
	void Prev() noexcept
	{
		if(!Bof()) [[likely]]
			--curRecord;
	}
	void Goto(int recNo) noexcept
	{
		if(recNo > recordCount) [[unlikely]]
			recNo = recordCount;
		curRecord = recNo < -1 ? -1 : recNo;
	}

	bool Eof() const noexcept { return curRecord >= recordCount; }
	bool Bof() const noexcept { return curRecord == -1; }
	bool IsEmpty() const noexcept { return recordCount == 0; }

	int RecordCount() const noexcept { return recordCount; }
	int RecordNo() const noexcept { return curRecord; }
	int RecordSize() const noexcept { return recordDef.GetRecordSize(); }
	int GetCount() const noexcept { return recordCount; }
	int GetCapacity() const noexcept { return capacity; }
	int GetChunkCount() const noexcept { return chunks.GetCount(); }

	// Explicit named accessors
	Record Row(int i);
	const Record operator[](int i) const;
	ConstRecord ConstRow(int i) const;
	Record operator[](int i);

	FieldValue At(int row, int col) { return (*this)(size_t(row), size_t(col)); }
	ConstFieldValue At(int row, int col) const { return (*this)(size_t(row), size_t(col)); }

	FieldValue operator()(int fieldIndex) { return (*this)(curRecord, fieldIndex); }
	ConstFieldValue operator()(int fieldIndex) const { return (*this)(curRecord, fieldIndex); }

	FieldValue operator[](const char* fieldName)
	{
		if(int i = GetFieldIndex(fieldName); i != -1) [[likely]]
			return (*this)(i);
		char msg[128];
		std::snprintf(msg, sizeof(msg), "{%s} not present in the RecordDef",
		              fieldName ? fieldName : "<null>");
		throw std::out_of_range(msg);
	}

	ConstFieldValue operator[](const char* fieldName) const
	{
		if(int i = GetFieldIndex(fieldName); i != -1) [[likely]]
			return (*this)(i);
		char msg[128];
		std::snprintf(msg, sizeof(msg), "{%s} not present in the RecordDef",
		              fieldName ? fieldName : "<null>");
		throw std::out_of_range(msg);
	}

	FieldValue operator()(const char* fieldName) { return (*this)[fieldName]; }
	ConstFieldValue operator()(const char* fieldName) const { return (*this)[fieldName]; }

	FieldValue operator()(size_t row, size_t col)
	{
		if(row >= size_t(recordCount) || col >= size_t(GetFieldCount()))
			throw std::out_of_range("Invalid record or field index");
		return FieldValue(&recordDef.GetFieldDef(int(col)), GetRowBaseMutable(row));
	}

	ConstFieldValue operator()(size_t row, size_t col) const
	{
		if(row >= size_t(recordCount) || col >= size_t(GetFieldCount()))
			throw std::out_of_range("Invalid record or field index");
		return ConstFieldValue(&recordDef.GetFieldDef(int(col)), GetRowBase(row));
	}

	FieldValue operator()(size_t row, int col) { return (*this)(row, size_t(col)); }
	ConstFieldValue operator()(size_t row, int col) const { return (*this)(row, size_t(col)); }

	FieldValue operator()(int row, int col) { return (*this)(size_t(row), size_t(col)); }
	ConstFieldValue operator()(int row, int col) const
	{
		return (*this)(size_t(row), size_t(col));
	}

	FieldValue operator()(size_t row, const char* fldname)
	{
		int col = GetFieldIndex(fldname);
		if(col < 0)
			throw std::out_of_range("Unknown record set field");
		return (*this)(row, size_t(col));
	}

	ConstFieldValue operator()(size_t row, const char* fldname) const
	{
		int col = GetFieldIndex(fldname);
		if(col < 0)
			throw std::out_of_range("Unknown record set field");
		return (*this)(row, size_t(col));
	}

	FieldValue operator()(int row, const char* fldname)
	{
		return (*this)(size_t(row), fldname);
	}

	ConstFieldValue operator()(int row, const char* fldname) const
	{
		return (*this)(size_t(row), fldname);
	}

	static constexpr size_t max_name_len = 31;
	static constexpr size_t rows_per_chunk_shift = 8; // 256 rows per chunk
	static constexpr size_t rows_per_chunk = size_t(1) << rows_per_chunk_shift;
	static constexpr size_t rows_per_chunk_mask = rows_per_chunk - 1;

	static void DoSwapRecord(Iterator i, Iterator j);
	static int CompareRecords(const ConstRecord& lhs, const ConstRecord& rhs,
	                          const Vector<int>& by);
	static int CompareRowsRaw(const char* lhsBase, const char* rhsBase,
	                          const Vector<SortKey>& keys);
	Vector<SortKey> ResolveSortKeys(const Vector<int>& by) const;
	Vector<int> ParseSortBy(const char* sortby) const;

	// Resets an existing row slot to freshly constructed default/NULL state.
	void ResetRow(int row);

	// Copies all fields in-place from a schema-compatible source record into dstRow.
	void CopyRowFrom(int dstRow, const ConstRecord& src);

protected:
	RecordDef recordDef;
	Vector<char*> chunks;
	char name[max_name_len + 1];
	int recordCount;
	int capacity;
	int curRecord;

private:
	RecordSet(const RecordSet&) = delete;
	RecordSet& operator=(const RecordSet&) = delete;

	void EnsureLayout();
	void ConstructRow(char* base);
	void DestroyRows(int first, int end);
	void FreeChunks() noexcept;
	void ResetEmptyStorage() noexcept;
	char* GetRowBaseMutable(size_t row) const noexcept { return const_cast<char*>(GetRowBase(row)); }
};

#include "RecordSetNField.hpp"
#include "RecordSetReferenceIterator.hpp"

template <class T>
inline RecordSet::RecordSetNField RecordSet::AddField(const char* fieldname, bool nullable)
{
	if(recordCount != 0)
		throw std::logic_error("RecordDef cannot be modified after RecordSet is populated");
	const int idx = recordDef.GetFieldCount();
	recordDef.Add<T>(fieldname, nullable);
	return RecordSetNField(*this, idx);
}

inline RecordSet::RecordSetNField RecordSet::AddField(const char* fieldname, FieldTypeId id,
                                                      bool nullable)
{
	if(recordCount != 0)
		throw std::logic_error("RecordDef cannot be modified after RecordSet is populated");
	const int idx = recordDef.GetFieldCount();
	recordDef.Add(fieldname, id, nullable);
	return RecordSetNField(*this, idx);
}

inline RecordSet::Iterator RecordSet::begin() noexcept { return Iterator(this, 0); }
inline RecordSet::Iterator RecordSet::end() noexcept { return Iterator(this, recordCount); }
inline RecordSet::ConstIterator RecordSet::begin() const noexcept { return ConstIterator(this, 0); }
inline RecordSet::ConstIterator RecordSet::end() const noexcept
{
	return ConstIterator(this, recordCount);
}
inline RecordSet::ConstIterator RecordSet::cbegin() const noexcept { return ConstIterator(this, 0); }
inline RecordSet::ConstIterator RecordSet::cend() const noexcept
{
	return ConstIterator(this, recordCount);
}

inline RecordSet::Iterator RecordSet::Begin() const noexcept { return Iterator(this, 0); }
inline RecordSet::Iterator RecordSet::End() const noexcept { return Iterator(this, recordCount); }

inline RecordSet::Record RecordSet::Row(int i)
{
	if(i < 0 || i >= recordCount)
		throw std::out_of_range("Invalid record index");
	return Record(&recordDef, GetRowBaseMutable(size_t(i)));
}

inline RecordSet::Record RecordSet::operator[](int i) { return Row(i); }

inline const RecordSet::Record RecordSet::operator[](int i) const
{
	return const_cast<RecordSet&>(*this).Row(i);
}

inline RecordSet::ConstRecord RecordSet::ConstRow(int i) const
{
	if(i < 0 || i >= recordCount)
		throw std::out_of_range("Invalid record index");
	return ConstRecord(&recordDef, GetRowBase(size_t(i)));
}

END_NAMESPACE
