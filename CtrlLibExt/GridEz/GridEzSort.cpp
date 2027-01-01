#include "../CtrlLibExt.h"

namespace lz {

GridEz& GridEz::Sorting(bool b)
{
	allsorting = b;
	if(!b) {
		for(auto& col : cols)
			col.sort_mode = 0;
		sort_keys.Clear();
		row_order_tokens.Clear();
		next_order_token = 0;
		sort_press_col = -1;
		sort_press_ctrl = false;
	}
	Refresh();
	return *this;
}

bool GridEz::IsColSortable(int col_index) const
{
	return col_index >= 0 && col_index < cols.GetCount() &&
	       cols[col_index].IsSortable(allsorting);
}

GridEz& GridEz::SetColSortable(int col_index, bool b)
{
	if(col_index >= 0 && col_index < cols.GetCount()) {
		cols[col_index].Sorting(b);
		if(!b) {
			int idx = FindSortKey(col_index);
			if(idx >= 0)
				sort_keys.Remove(idx);
			if(sort_press_col == col_index) {
				sort_press_col = -1;
				sort_press_ctrl = false;
			}
		}
		Refresh();
	}
	return *this;
}

int GridEz::GetSortHeaderRow() const
{
	if(fixedtoprows <= 0)
		return -1;
	if(sort_header_row >= 0 && sort_header_row < fixedtoprows)
		return sort_header_row;
	return fixedtoprows - 1;
}

int GridEz::FindSortKey(int col) const
{
	for(int i = 0; i < sort_keys.GetCount(); ++i)
		if(sort_keys[i].col == col)
			return i;
	return -1;
}

GridEz::SortOrder GridEz::GetColumnSortOrder(int col) const
{
	int idx = FindSortKey(col);
	return idx >= 0 ? sort_keys[idx].order : SORT_NONE;
}

int GridEz::GetColumnSortPriority(int col) const
{
	int idx = FindSortKey(col);
	return idx >= 0 ? idx + 1 : 0;
}

bool GridEz::IsSortableHeaderCell(int row, int col) const
{
	int hr = GetSortHeaderRow();
	if(hr < 0 || row < 0 || row >= fixedtoprows || !IsColSortable(col))
		return false;
	int reg_idx = joinedCells.FindRegionContaining(col, row);
	if(reg_idx >= 0) {
		const Rect& reg = joinedCells[reg_idx];
		return reg.Width() == 1 && reg.left == col && reg.Contains(col, hr);
	}
	return row == hr;
}

bool GridEz::IsSortIndicatorCell(int row, int col) const
{
	if(GetColumnSortOrder(col) == SORT_NONE)
		return false;
	int hr = GetSortHeaderRow();
	if(hr < 0)
		return false;
	int reg_idx = joinedCells.FindRegionContaining(col, hr);
	if(reg_idx >= 0) {
		const Rect& reg = joinedCells[reg_idx];
		return reg.Width() == 1 && row == reg.top && col == reg.left;
	}
	return row == hr;
}

Value GridEz::GetSortValue(int row, int col) const
{
	Value v = rows[row].GetData(col);
	if(col >= 0 && col < cols.GetCount()) {
		if(const Upp::Convert* conv = cols[col].GetConvert();
		   conv && cols[col].IsSortByConverted()) {
			return Value(Upp::AsString(conv->Format(v)));
		}
	}
	return v;
}

void GridEz::InitOrderTokens()
{
	const int n = rows.GetCount();
	row_order_tokens.SetCount(n);
	for(int i = 0; i < n; ++i)
		row_order_tokens[i] = static_cast<uint64>(i);
	next_order_token = static_cast<uint64>(n);
}

void GridEz::SyncOrderTokens()
{
	if(row_order_tokens.IsEmpty())
		return;
	const int n = rows.GetCount();
	if(row_order_tokens.GetCount() > n) {
		row_order_tokens.SetCount(n);
	}
	else {
		while(row_order_tokens.GetCount() < n)
			row_order_tokens.Add(next_order_token++);
	}
}

void GridEz::AppendOrderToken()
{
	if(!row_order_tokens.IsEmpty())
		SyncOrderTokens();
}

void GridEz::InsertOrderToken(int index)
{
	if(row_order_tokens.IsEmpty())
		return;
	if(index >= 0 && index < row_order_tokens.GetCount())
		row_order_tokens.Insert(index, next_order_token++);
	SyncOrderTokens();
}

void GridEz::RemoveOrderToken(int index)
{
	if(row_order_tokens.IsEmpty())
		return;
	if(index >= 0 && index < row_order_tokens.GetCount())
		row_order_tokens.Remove(index);
	SyncOrderTokens();
}

GridEz& GridEz::ToggleSortColumn(int col, bool multi)
{
	if(!IsColSortable(col))
		return *this;
	if(IsEditing() && !AcceptEdit())
		return *this;

	bool use_multi = multi && multisort;
	int idx = FindSortKey(col);

	if(!use_multi) {
		if(idx == 0) {
			SortOrder next = (sort_keys[0].order == SORT_ASC) ? SORT_DESC : SORT_NONE;
			sort_keys.Clear();
			if(next != SORT_NONE)
				sort_keys.Add(SortKey{col, next});
		}
		else {
			sort_keys.Clear();
			sort_keys.Add(SortKey{col, SORT_ASC});
		}
	}
	else {
		if(idx < 0)
			sort_keys.Add(SortKey{col, SORT_ASC});
		else if(sort_keys[idx].order == SORT_ASC)
			sort_keys[idx].order = SORT_DESC;
		else
			sort_keys.Remove(idx);
	}

	return DoSort();
}

GridEz& GridEz::SetSortColumn(int col, SortOrder order, bool append)
{
	if(col < 0 || col >= GetColCount())
		return *this;
	if(IsEditing() && !AcceptEdit())
		return *this;

	if(!append) {
		sort_keys.Clear();
		if(order != SORT_NONE)
			sort_keys.Add(SortKey{col, order});
	}
	else {
		int idx = FindSortKey(col);
		if(order == SORT_NONE) {
			if(idx >= 0)
				sort_keys.Remove(idx);
		}
		else if(idx >= 0) {
			sort_keys[idx].order = order;
		}
		else {
			sort_keys.Add(SortKey{col, order});
		}
	}

	return DoSort();
}

GridEz& GridEz::SetSortColumns(const Vector<SortKey>& keys)
{
	if(IsEditing() && !AcceptEdit())
		return *this;

	sort_keys.Clear();
	for(const auto& k : keys) {
		if(k.col < 0 || k.col >= GetColCount() || k.order == SORT_NONE)
			continue;
		if(FindSortKey(k.col) < 0)
			sort_keys.Add(k);
	}

	return DoSort();
}

GridEz& GridEz::ClearSort(bool restore_original)
{
	if(IsEditing() && !AcceptEdit())
		return *this;

	sort_keys.Clear();
	if(!restore_original) {
		row_order_tokens.Clear();
		next_order_token = 0;
		Refresh();
		return *this;
	}

	return DoSort();
}

void GridEz::ApplyRowPermutation(const Vector<int>& perm, int first, int last)
{
	const int n = rows.GetCount();
	Vector<int> inv_perm;
	inv_perm.SetCount(n);
	for(int i = 0; i < n; ++i)
		inv_perm[perm[i]] = i;

	Vector<Row> next_rows;
	next_rows.Reserve(n);
	for(int i = 0; i < n; ++i)
		next_rows.Add(std::move(rows[perm[i]]));
	rows = std::move(next_rows);

	if(sort_keys.IsEmpty()) {
		row_order_tokens.Clear();
		next_order_token = 0;
	}
	else if(row_order_tokens.GetCount() == n) {
		Vector<uint64> next_tokens;
		next_tokens.SetCount(n);
		for(int i = 0; i < n; ++i)
			next_tokens[i] = row_order_tokens[perm[i]];
		row_order_tokens = std::move(next_tokens);
	}

	if(currow >= 0 && currow < n)
		currow = inv_perm[currow];
	if(select_anchor >= 0 && select_anchor < n)
		select_anchor = inv_perm[select_anchor];
	if(!selected_rows.IsEmpty()) {
		Upp::Index<int> next_sel;
		for(int i = 0; i < selected_rows.GetCount(); ++i) {
			int r = selected_rows[i];
			if(r >= 0 && r < n)
				next_sel.Add(inv_perm[r]);
		}
		selected_rows = std::move(next_sel);
	}

	joinedCells.RemapSingleRowJoins(inv_perm, first, last);
}

GridEz& GridEz::DoSort()
{
	if(IsEditing() && !AcceptEdit())
		return *this;

	for(int i = sort_keys.GetCount() - 1; i >= 0; --i) {
		if(sort_keys[i].col < 0 || sort_keys[i].col >= GetColCount() ||
		   sort_keys[i].order == SORT_NONE) {
			sort_keys.Remove(i);
		}
	}

	if(WhenSort && WhenSort()) {
		InvalidateLayout();
		Refresh();
		if(WhenSorted)
			WhenSorted();
		return *this;
	}

	int first = GetIndexOfFirstNonfixedRow();
	int last = GetIndexOfLastNonfixedRow();
	if(first > last) {
		if(sort_keys.IsEmpty()) {
			row_order_tokens.Clear();
			next_order_token = 0;
		}
		Refresh();
		if(WhenSorted)
			WhenSorted();
		return *this;
	}

	if(joinedCells.HasMultiRowJoinInRange(first, last)) {
		Refresh();
		if(WhenSorted)
			WhenSorted();
		return *this;
	}

	if(sort_keys.IsEmpty()) {
		if(row_order_tokens.IsEmpty()) {
			Refresh();
			if(WhenSorted)
				WhenSorted();
			return *this;
		}
		SyncOrderTokens();
	}
	else {
		if(row_order_tokens.IsEmpty())
			InitOrderTokens();
		else
			SyncOrderTokens();
	}

	const int body_cnt = last - first + 1;
	Vector<Vector<Value>> cached_vals;
	cached_vals.SetCount(sort_keys.GetCount());
	for(int k = 0; k < sort_keys.GetCount(); ++k) {
		int col = sort_keys[k].col;
		cached_vals[k].SetCount(body_cnt);
		for(int r = first; r <= last; ++r)
			cached_vals[k][r - first] = GetSortValue(r, col);
	}

	auto row_less = [&](int r1, int r2) {
		for(int k = 0; k < sort_keys.GetCount(); ++k) {
			const auto& sk = sort_keys[k];
			const Value& a = cached_vals[k][r1 - first];
			const Value& b = cached_vals[k][r2 - first];
			const auto& cmp_fn = cols[sk.col].GetSortCompare();
			int d = cmp_fn ? cmp_fn(a, b) : Upp::StdValueCompare(a, b);
			if(d != 0)
				return sk.order == SORT_DESC ? (d > 0) : (d < 0);
		}
		return row_order_tokens[r1] < row_order_tokens[r2];
	};

	const int n = GetCount();
	Vector<int> perm;
	perm.SetCount(n);
	for(int r = 0; r < first; ++r)
		perm[r] = r;
	for(int r = last + 1; r < n; ++r)
		perm[r] = r;

	if(treecol >= 0 && treecol < GetColCount()) {
		struct SortSiblingSpan {
			int root;
			int end;
		};
		std::function<void(int, int, int&)> sort_forest = [&](int start, int end, int& out_pos) {
			Vector<SortSiblingSpan> siblings;
			for(int pos = start; pos < end;) {
				int lvl = rows[pos].Level();
				int span_end = pos + 1;
				while(span_end < end && rows[span_end].Level() > lvl)
					++span_end;
				siblings.Add(SortSiblingSpan{pos, span_end});
				pos = span_end;
			}
			std::stable_sort(siblings.begin(), siblings.end(),
			                 [&](const SortSiblingSpan& a, const SortSiblingSpan& b) {
				                 return row_less(a.root, b.root);
			                 });
			for(const auto& sib : siblings) {
				perm[out_pos++] = sib.root;
				if(sib.root + 1 < sib.end)
					sort_forest(sib.root + 1, sib.end, out_pos);
			}
		};
		int out = first;
		sort_forest(first, last + 1, out);
		ASSERT(out == last + 1);
	}
	else {
		for(int r = first; r <= last; ++r)
			perm[r] = r;
		std::stable_sort(perm.begin() + first, perm.begin() + last + 1, row_less);
	}

	ApplyRowPermutation(perm, first, last);
	InvalidateLayout();
	Refresh();
	if(WhenSorted)
		WhenSorted();
	return *this;
}

} // namespace lz
