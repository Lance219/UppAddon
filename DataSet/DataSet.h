#pragma once

#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <CoreExt/CoreExt.h>

#ifndef _WIN32
#include <strings.h>
#endif

// X11 can load FreeType before this header in U++ BLITZ builds.
// Keep its integer macros out of the field type declarations.
#pragma push_macro("FT_INT64")
#pragma push_macro("FT_UINT64")
#undef FT_INT64
#undef FT_UINT64

BEGIN_NAMESPACE_LZ

inline int StrICmp(const char* a, const char* b) noexcept
{
#ifdef _WIN32
	return _stricmp(a, b);
#else
	return strcasecmp(a, b);
#endif
}

#include "bits/Util.h"
#include "bits/FieldDef.h"
#include "bits/RecordDef.h"
#include "bits/RecordSet.h"
#include "bits/RecordIndex.h"
#include "bits/RecordView.h"
#include "bits/TableCache.h"

// DataSet is an array of RecordSets.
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

	RecordSet& operator[](int index)
	{
		if(index < 0 || index >= recordSets.GetCount())
			throw std::out_of_range("Record set not found");
		return recordSets[index];
	}

	const RecordSet& operator[](int index) const
	{
		return const_cast<DataSet&>(*this)[index];
	}

	RecordSet& operator[](const char* name) { return (*this)[IndexOf(name)]; }
	const RecordSet& operator[](const char* name) const { return (*this)[IndexOf(name)]; }

	unsigned GetCount() const { return recordSets.GetCount(); }

	void Reserve(int num_rset) { recordSets.Reserve(num_rset); }

	RecordSet& Add(const char* recordset_name)
	{
		RecordSet& rs = recordSets.Create();
		rs.SetName(recordset_name);
		return rs;
	}

	RecordSet& Add(RecordSet&& rset, const char* name = nullptr)
	{
		RecordSet& rs = recordSets.Create();
		rs = std::move(rset);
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

	Upp::Value ToJsonValue() const;
	String     ToJson(bool pretty = false) const;
	bool       FromJsonValue(const Upp::Value& v, String* err = nullptr);
	bool       FromJson(const String& json, String* err = nullptr);

	void Clear() { recordSets.Clear(); }

private:
	Array<RecordSet> recordSets;
};

END_NAMESPACE

#pragma pop_macro("FT_UINT64")
#pragma pop_macro("FT_INT64")
