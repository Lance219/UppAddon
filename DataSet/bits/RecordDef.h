#pragma once

#include "FieldDef.h"

BEGIN_NAMESPACE_LZ

class RecordDef {
public:
	struct SpecialField : Moveable<SpecialField> {
		unsigned offset;
		FieldTypeId tid;
	};

	static constexpr int name_index_threshold = 8;

	RecordDef() = default;

	RecordDef(RecordDef&& rhs) noexcept
		: fields(std::move(rhs.fields))
		, nameIndex(std::move(rhs.nameIndex))
		, ctorFields(std::move(rhs.ctorFields))
		, dtorFields(std::move(rhs.dtorFields))
		, recordSize(rhs.recordSize)
		, layoutDirty(rhs.layoutDirty)
	{
		rhs.recordSize = 0;
		rhs.layoutDirty = true;
	}

	RecordDef(const RecordDef& rhs)
		: fields(clone(rhs.fields))
		, nameIndex(clone(rhs.nameIndex))
		, ctorFields(clone(rhs.ctorFields))
		, dtorFields(clone(rhs.dtorFields))
		, recordSize(rhs.recordSize)
		, layoutDirty(rhs.layoutDirty)
	{
	}

	RecordDef& operator=(const RecordDef& rhs)
	{
		if(this != &rhs) {
			fields = clone(rhs.fields);
			nameIndex = clone(rhs.nameIndex);
			ctorFields = clone(rhs.ctorFields);
			dtorFields = clone(rhs.dtorFields);
			recordSize = rhs.recordSize;
			layoutDirty = rhs.layoutDirty;
		}
		return *this;
	}

	RecordDef& operator=(RecordDef&& rhs) noexcept
	{
		if(this != &rhs) {
			fields = std::move(rhs.fields);
			nameIndex = std::move(rhs.nameIndex);
			ctorFields = std::move(rhs.ctorFields);
			dtorFields = std::move(rhs.dtorFields);
			recordSize = rhs.recordSize;
			layoutDirty = rhs.layoutDirty;
			rhs.recordSize = 0;
			rhs.layoutDirty = true;
		}
		return *this;
	}

	int GetRecordSize() const noexcept { return recordSize; }
	bool IsLayoutDirty() const noexcept { return layoutDirty; }

	RecordDef& AppendRecordDef(const RecordDef& rhs);

	RecordDef& Reserve(int n)
	{
		fields.Reserve(n);
		return *this;
	}

	RecordDef& PhysicalLayout();

	FieldDef& GetFieldDefMutable(int index)
	{
		if(index < 0 || index >= fields.GetCount())
			throw std::out_of_range("Invalid field index");
		return fields[index];
	}

	const FieldDef& GetFieldDef(int index) const
	{
		if(index < 0 || index >= fields.GetCount())
			throw std::out_of_range("Invalid field index");
		return fields[index];
	}

	const FieldDef& GetFieldDef(const char* fldName) const
	{
		int idx = GetFieldIndex(fldName);
		if(idx < 0)
			throw std::out_of_range("Unknown field name");
		return fields[idx];
	}

	void SetFieldNullable(int index, bool v = true)
	{
		FieldDef& f = GetFieldDefMutable(index);
		if(f.IsNullable() != v) {
			f.SetNullable(v);
			layoutDirty = true;
		}
	}

	int GetFieldCount() const noexcept { return fields.GetCount(); }

	int GetFieldIndex(const char* fldName) const;

	const Vector<SpecialField>& GetCtorFields() const noexcept { return ctorFields; }
	const Vector<SpecialField>& GetDtorFields() const noexcept { return dtorFields; }

	String ToString() const;

	template <class T>
	FieldDef& Add(const char* name, bool nullable = true);

	FieldDef& Add(const char* name, FieldTypeId id, bool nullable = true)
	{
		ASSERT_(id != FT_UNKNOWN, "Type unknown or not supported!");
		return DoAdd(id, name, nullable);
	}

private:
	Vector<FieldDef> fields;
	Upp::VectorMap<String, int> nameIndex;
	Vector<SpecialField> ctorFields;
	Vector<SpecialField> dtorFields;
	int recordSize = 0;
	bool layoutDirty = true;

	FieldDef& DoAdd(FieldTypeId fid, const char* name, bool nullable)
	{
		layoutDirty = true;
		nameIndex.Clear();
		return fields.Add(FieldDef(fid, name, nullable));
	}
};

template <class T>
inline FieldDef& RecordDef::Add(const char* name, bool nullable)
{
	return DoAdd(Type2Id<lz::TrimIntegral<T>>::id, name, nullable);
}

END_NAMESPACE
