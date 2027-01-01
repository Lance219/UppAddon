#pragma once

#include "bits/Util.h"
#include "bits/FieldDef.h"
#include "bits/FieldValue.h"
#include "bits/RecordDef.h"
#include "bits/RecordSet.h"
#include "bits/RecordIndex.h"
#include "bits/RecordView.h"
#include "bits/TableCache.h"

BEGIN_NAMESPACE_LZ

// DataSet is an ordered collection of named RecordSets.
class DataSet {
	using Self = DataSet;

public:
	DataSet() = default;
	DataSet(DataSet&& ds) = default;
	DataSet(const Self& rhs) = delete;
	Self& operator=(const Self& rhs) = delete;
	Self& operator=(DataSet&& rhs) = default;

	// Return index of the named recordset in the current DataSet, or -1 if absent.
	int IndexOf(const char* RecordSetName) const;

	RecordSet* Find(const char* name)
	{
		const int idx = IndexOf(name);
		return idx >= 0 ? &recordSets[idx] : nullptr;
	}

	const RecordSet* Find(const char* name) const
	{
		const int idx = IndexOf(name);
		return idx >= 0 ? &recordSets[idx] : nullptr;
	}

	RecordSet& operator[](int index)
	{
		if(index < 0 || index >= recordSets.GetCount())
			throw std::out_of_range("Record set not found");
		return recordSets[index];
	}

	const RecordSet& operator[](int index) const
	{
		if(index < 0 || index >= recordSets.GetCount())
			throw std::out_of_range("Record set not found");
		return recordSets[index];
	}

	RecordSet& operator[](const char* name) { return (*this)[IndexOf(name)]; }
	const RecordSet& operator[](const char* name) const { return (*this)[IndexOf(name)]; }

	int GetCount() const noexcept { return recordSets.GetCount(); }
	bool IsEmpty() const noexcept { return recordSets.IsEmpty(); }

	void Reserve(int num_rset) { recordSets.Reserve(num_rset); }

	RecordSet& Add(const char* recordset_name)
	{
		RecordSet& rs = recordSets.Create();
		rs.SetName(recordset_name);
		return rs;
	}

	RecordSet& Add(RecordSet&& rset, const char* name = nullptr)
	{
		RecordSet& rs = recordSets.Add(std::move(rset));
		if(name)
			rs.SetName(name);
		return rs;
	}

	bool Remove(int index)
	{
		if(index >= 0 && index < recordSets.GetCount()) {
			recordSets.Remove(index);
			return true;
		}
		return false;
	}

	bool Remove(const char* name)
	{
		if(int i = IndexOf(name); i >= 0) [[likely]]
			return Remove(i);
		return false;
	}

	bool Contains(const char* name) const { return IndexOf(name) != -1; }

	auto begin() noexcept { return recordSets.begin(); }
	auto end() noexcept { return recordSets.end(); }
	auto begin() const noexcept { return recordSets.begin(); }
	auto end() const noexcept { return recordSets.end(); }
	auto cbegin() const noexcept { return recordSets.begin(); }
	auto cend() const noexcept { return recordSets.end(); }

	Upp::Value ToJsonValue() const;
	String ToJson(bool pretty = false) const;
	bool FromJsonValue(const Upp::Value& v, String* err = nullptr);
	bool FromJson(const String& json, String* err = nullptr);

	void Clear() { recordSets.Clear(); }

private:
	Array<RecordSet> recordSets;
};

END_NAMESPACE
