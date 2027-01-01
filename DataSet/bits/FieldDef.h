#pragma once

#include "Util.h"

BEGIN_NAMESPACE_LZ

class RecordDef;
class RecordSet;

class FieldDef : Moveable<FieldDef> {
public:
	template <bool IsConst>
	class BasicFieldValue;

	using FieldValue = BasicFieldValue<false>;
	using ConstFieldValue = BasicFieldValue<true>;

	FieldDef(FieldTypeId id = FT_UNKNOWN, const char* name = "", bool nullable = true) noexcept
		: tid(id)
		, nullable(static_cast<std::int8_t>(nullable))
		, start(0)
		, nullbit(unsigned(-1))
	{
		std::snprintf(this->name, sizeof(this->name), "%.*s", int(max_name_len), name ? name : "");
	}

	FieldDef& SetNullable(bool v = true) noexcept
	{
		nullable = static_cast<std::int8_t>(v);
		return *this;
	}

	bool IsNullable() const noexcept { return nullable != 0; }
	size_t SizeInBits() const noexcept { return tid == FT_BIT ? 1 : 8 * TypeSize(); }
	size_t TypeAlign() const noexcept { return lz::TypeAlign(tid); }
	size_t TypeSize() const noexcept { return lz::TypeSize(tid); }
	unsigned GetStart() const noexcept { return start; }
	const char* GetFieldName() const noexcept { return name; }
	size_t GetFieldSize() const noexcept { return TypeSize(); }
	FieldTypeId GetFieldType() const noexcept { return tid; }

	bool FieldIsNull(const void* base) const noexcept
	{
		return IsNullable() && !lz::GetBit(base, nullbit);
	}

	void MarkAsSet(void* base) const noexcept
	{
		if(IsNullable())
			SetBit(base, nullbit);
	}

	void MarkAsNotSet(void* base) const noexcept
	{
		if(IsNullable())
			UnsetBit(base, nullbit);
	}

	static constexpr size_t max_name_len = 61;

protected:
	FieldTypeId tid;
	std::int8_t nullable;
	char name[max_name_len + 1];
	unsigned start;
	unsigned nullbit;

	friend class RecordDef;
	template <bool IsConst>
	friend class BasicFieldValue;
	friend class RecordSet;
};

END_NAMESPACE
