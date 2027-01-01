#pragma once

#include "RecordSet.h"

BEGIN_NAMESPACE_LZ

// Non-destructive sort/filter view over a RecordSet.
// Sorting and filtering only reorder/prune integer row indices; the underlying
// RecordSet storage and insertion order are never modified.
class RecordView {
public:
	RecordView() = default;

	explicit RecordView(const RecordSet& rs) { Bind(rs); }

	void Bind(const RecordSet& rs)
	{
		rset = &rs;
		Reset();
	}

	void Bind(const RecordSet& rs, Vector<int>&& slotIds) noexcept
	{
		rset = &rs;
		rows = std::move(slotIds);
	}

	void Reset()
	{
		rows.Clear();
		if(!rset)
			return;
		const int n = rset->RecordCount();
		rows.SetCount(n);
		for(int i = 0; i < n; ++i)
			rows[i] = i;
	}

	void SetRows(Vector<int>&& slotIds) noexcept { rows = std::move(slotIds); }

	const Vector<int>& GetRows() const noexcept { return rows; }

	int GetCount() const noexcept { return rows.GetCount(); }
	bool IsEmpty() const noexcept { return rows.IsEmpty(); }

	int GetRowIndex(int viewPos) const
	{
		if(viewPos < 0 || viewPos >= rows.GetCount())
			throw std::out_of_range("Invalid view index");
		return rows[viewPos];
	}

	const RecordSet::Record operator[](int viewPos) const
	{
		if(!rset)
			throw std::logic_error("RecordView is not bound to a RecordSet");
		return (*rset)[GetRowIndex(viewPos)];
	}

	RecordSet::ConstRecord ConstRow(int viewPos) const
	{
		if(!rset)
			throw std::logic_error("RecordView is not bound to a RecordSet");
		return rset->ConstRow(GetRowIndex(viewPos));
	}

	void Sort(const Vector<int>& by)
	{
		if(!rset)
			throw std::logic_error("RecordView is not bound to a RecordSet");
		Vector<RecordSet::SortKey> keys = rset->ResolveSortKeys(by);
		if(keys.IsEmpty() || rows.GetCount() < 2)
			return;
		Upp::Sort(rows, [&](int a, int b) {
			return RecordSet::CompareRowsRaw(rset->GetRowBase(size_t(a)),
			                                 rset->GetRowBase(size_t(b)), keys) < 0;
		});
	}

	void Sort(const char* sortby)
	{
		if(!rset)
			throw std::logic_error("RecordView is not bound to a RecordSet");
		Sort(rset->ParseSortBy(sortby));
	}

	template <class Pred>
	void Filter(Pred&& pred)
	{
		if(!rset)
			throw std::logic_error("RecordView is not bound to a RecordSet");
		int out = 0;
		for(int i = 0; i < rows.GetCount(); ++i) {
			const int row = rows[i];
			if(pred((*rset)[row]))
				rows[out++] = row;
		}
		rows.SetCount(out);
	}

	template <class Pred>
	void ResetAndFilter(Pred&& pred)
	{
		Reset();
		Filter(std::forward<Pred>(pred));
	}

	// Materializes the current filtered/sorted view into a standalone RecordSet copy.
	RecordSet Materialize() const
	{
		if(!rset)
			throw std::logic_error("RecordView is not bound to a RecordSet");
		RecordDef defCopy(rset->GetRecordDef());
		if(defCopy.IsLayoutDirty() && defCopy.GetFieldCount() > 0)
			defCopy.PhysicalLayout();
		RecordSet out(std::move(defCopy));
		out.SetName(rset->GetName());
		const int n = rows.GetCount();
		if(n > 0) {
			out.Reserve(size_t(n));
			for(int i = 0; i < n; ++i) {
				out.AppendRecord();
				out.CopyRowFrom(i, rset->ConstRow(rows[i]));
			}
			out.First();
		}
		return out;
	}

	void Clear() { rows.Clear(); }

private:
	const RecordSet* rset = nullptr;
	Vector<int> rows;
};

END_NAMESPACE
