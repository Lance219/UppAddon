// Nested helper for method chaining after RecordSet::AddField(...).
// Stores fieldIndex instead of FieldDef* so Vector<FieldDef> reallocations remain safe.
class RecordSet::RecordSetNField {
public:
	RecordSetNField(RecordSet& r, int fieldIndex) noexcept
		: rset(&r)
		, fieldIndex(fieldIndex)
	{
	}
	RecordSetNField(const RecordSetNField&) noexcept = default;
	RecordSetNField& operator=(const RecordSetNField&) noexcept = default;

	explicit operator RecordSet&() { return *rset; }
	explicit operator FieldDef&() { return rset->recordDef.GetFieldDefMutable(fieldIndex); }

	RecordSetNField& AddField(const char* fieldname, FieldTypeId id, bool nullable = true)
	{
		fieldIndex = rset->AddField(fieldname, id, nullable).fieldIndex;
		return *this;
	}

	template <class T>
	RecordSetNField& AddField(const char* fieldname, bool nullable = true)
	{
		fieldIndex = rset->AddField<T>(fieldname, nullable).fieldIndex;
		return *this;
	}

	RecordSet& PhysicalLayout() { return rset->PhysicalLayout(); }

	RecordSetNField& SetName(const char* name)
	{
		rset->SetName(name);
		return *this;
	}

	RecordSetNField& SetNullable(bool v = true)
	{
		rset->recordDef.SetFieldNullable(fieldIndex, v);
		return *this;
	}

	const char* GetName() const noexcept { return rset->GetName(); }
	int GetFieldCount() const noexcept { return rset->GetFieldCount(); }
	bool IsNullable() const { return GetFieldDef().IsNullable(); }
	const char* GetFieldName() const { return GetFieldDef().GetFieldName(); }
	FieldTypeId GetFieldType() const { return GetFieldDef().GetFieldType(); }
	size_t GetFieldSize() const { return GetFieldDef().GetFieldSize(); }
	unsigned GetStart() const { return GetFieldDef().GetStart(); }

private:
	const FieldDef& GetFieldDef() const { return rset->recordDef.GetFieldDef(fieldIndex); }

	RecordSet* rset;
	int fieldIndex;
};
