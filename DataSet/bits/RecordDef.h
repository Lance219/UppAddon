class RecordDef {
public:
	RecordDef() = default;

	RecordDef(RecordDef&& rhs) noexcept
		: fields(std::move(rhs.fields))
		, recordSize(rhs.recordSize)
	{
		rhs.recordSize = 0;
	}

	RecordDef(const RecordDef& rhs) { AppendRecordDef(rhs); }

	int GetRecordSize() const { return recordSize; }

	RecordDef& operator=(const RecordDef& rhs)
	{
		if(this != &rhs)
			*this = RecordDef(rhs);
		return *this;
	}

	RecordDef& operator=(RecordDef&& rhs) noexcept
	{
		if(this != &rhs) {
			fields = std::move(rhs.fields);
			recordSize = rhs.recordSize;
			rhs.recordSize = 0;
		}
		return *this;
	}

	RecordDef& AppendRecordDef(const RecordDef& rhs);

	RecordDef& Reserve(unsigned n)
	{
		fields.Reserve(n);
		return *this;
	}

	RecordDef& PhysicalLayout();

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

	int GetFieldCount() const { return fields.GetCount(); }

	int GetFieldIndex(const char* fldName) const;

	String ToString() const;

	template <class T>
	FieldDef& Add(const char* name);

	FieldDef& Add(const char* name, FieldTypeId id)
	{
		ASSERT_(id != FT_UNKNOWN, "Type unknown or not supported!");
		return DoAdd(id, name);
	}

private:
	Array<FieldDef> fields;
	int recordSize = 0;

	const FieldDef& GetField(int index) const { return fields[index]; }
	FieldDef& GetField(int index) { return fields[index]; }

	FieldDef& DoAdd(FieldTypeId fid, const char* name)
	{
		return fields.Create<FieldDef>(fid, name, 1);
	}
};

template <class T>
FieldDef& RecordDef::Add(const char* name)
{
	return DoAdd(Type2Id<lz::TrimIntegral<T>>::id, name);
}
