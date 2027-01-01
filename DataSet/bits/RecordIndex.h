#pragma once

#include "RecordSet.h"

BEGIN_NAMESPACE_LZ

// Lightweight non-intrusive key -> row/slot index over a RecordSet.
class RecordIndex {
public:
	RecordIndex() = default;

	RecordIndex(const RecordSet& rs, int keyCol) { Bind(rs, keyCol); }
	RecordIndex(const RecordSet& rs, const char* keyField) { Bind(rs, keyField); }

	void Bind(const RecordSet& rs, int keyCol)
	{
		if(keyCol < 0 || keyCol >= rs.GetFieldCount())
			throw std::out_of_range("Invalid index key column");
		rset = &rs;
		this->keyCol = keyCol;
		Rebuild();
	}

	void Bind(const RecordSet& rs, const char* keyField)
	{
		int col = rs.GetFieldIndex(keyField);
		if(col < 0)
			throw std::out_of_range("Unknown index key field");
		Bind(rs, col);
	}

	void Rebuild()
	{
		map.Clear();
		if(!rset || keyCol < 0)
			return;
		const int count = rset->RecordCount();
		map.Reserve(count);
		for(int row = 0; row < count; ++row) {
			const FieldDef::ConstFieldValue fv = (*rset)(size_t(row), size_t(keyCol));
			if(fv.IsNull())
				continue;
			Value key;
			fv.Get(key);
			map.GetAdd(key) = row;
		}
	}

	void Set(const Value& key, int row)
	{
		if(IsNull(key))
			return;
		map.GetAdd(key) = row;
	}

	void Remove(const Value& key)
	{
		int pos = map.Find(key);
		if(pos >= 0)
			map.Remove(pos);
	}

	int Find(const Value& key) const
	{
		if(IsNull(key))
			return -1;
		int pos = map.Find(key);
		return pos >= 0 ? map[pos] : -1;
	}

	bool Contains(const Value& key) const { return Find(key) >= 0; }

	int GetCount() const noexcept { return map.GetCount(); }
	int GetKeyColumn() const noexcept { return keyCol; }

	void Clear() { map.Clear(); }

private:
	const RecordSet* rset = nullptr;
	int keyCol = -1;
	Upp::VectorMap<Value, int> map;
};

END_NAMESPACE
