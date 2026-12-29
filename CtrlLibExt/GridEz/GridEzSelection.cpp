#include "../CtrlLibExt.h"

namespace lz {

bool GridEz::IsSelectableRow(int row) const
{
	return row >= 0 && row < GetCount() &&
	       (IsFixedRowWantCursor() || !IsFixedRow(row)) &&
	       VisibleAncestor(row) == row;
}

GridEz& GridEz::AllowMultipleRowSelection(bool b)
{
	if(multiselect == b)
		return *this;
	multiselect = b;
	drag_selecting = false;
	drag_moved = false;
	drag_base_selection.Clear();
	if(!multiselect) {
		selected_rows.Clear();
		select_anchor = -1;
	}
	else if(selected_rows.IsEmpty() && IsSelectableRow(currow)) {
		selected_rows.Add(currow);
		select_anchor = currow;
	}
	Refresh();
	return *this;
}

bool GridEz::IsSelected(int row) const
{
	if(!IsSelectableRow(row))
		return false;
	if(multiselect)
		return selected_rows.Find(row) >= 0;
	return IsCurRow(row);
}

GridEz& GridEz::Select(int row, bool sel)
{
	if(!IsSelectableRow(row))
		return *this;
	if(!multiselect) {
		if(sel)
			SetCursor(row);
		else if(currow == row) {
			currow = -1;
			Refresh();
		}
		return *this;
	}
	bool changed = false;
	if(sel) {
		if(selected_rows.Find(row) < 0) {
			selected_rows.Add(row);
			changed = true;
		}
		select_anchor = row;
	}
	else {
		int k = selected_rows.Find(row);
		if(k >= 0) {
			selected_rows.Remove(k);
			changed = true;
		}
	}
	if(changed) {
		Refresh();
		if(WhenSelection)
			WhenSelection();
	}
	return *this;
}

GridEz& GridEz::SelectRange(int from, int to, bool sel)
{
	if(GetCount() <= 0)
		return *this;
	if(from > to)
		std::swap(from, to);
	from = max(0, from);
	to = min(GetCount() - 1, to);
	if(!multiselect) {
		if(sel && IsSelectableRow(to))
			SetCursor(to);
		return *this;
	}
	bool changed = false;
	for(int r = from; r <= to; ++r) {
		if(!IsSelectableRow(r))
			continue;
		int k = selected_rows.Find(r);
		if(sel && k < 0) {
			selected_rows.Add(r);
			changed = true;
		}
		else if(!sel && k >= 0) {
			selected_rows.Remove(k);
			changed = true;
		}
	}
	if(changed) {
		Refresh();
		if(WhenSelection)
			WhenSelection();
	}
	return *this;
}

GridEz& GridEz::SelectAll(bool sel)
{
	if(!sel)
		return ClearSelection();
	if(!multiselect)
		return *this;
	int first = IsFixedRowWantCursor() ? 0 : GetIndexOfFirstNonfixedRow();
	int last = IsFixedRowWantCursor() ? GetCount() - 1 : GetIndexOfLastNonfixedRow();
	if(first > last)
		return *this;
	return SelectRange(first, last, true);
}

GridEz& GridEz::ClearSelection()
{
	bool changed = !selected_rows.IsEmpty();
	selected_rows.Clear();
	select_anchor = -1;
	drag_selecting = false;
	drag_moved = false;
	drag_base_selection.Clear();
	if(changed) {
		Refresh();
		if(WhenSelection)
			WhenSelection();
	}
	return *this;
}

int GridEz::GetSelectedCount() const
{
	if(!multiselect)
		return IsSelectableRow(currow) ? 1 : 0;
	int cnt = 0;
	for(int i = 0; i < selected_rows.GetCount(); ++i)
		if(IsSelectableRow(selected_rows[i]))
			++cnt;
	return cnt;
}

Vector<int> GridEz::GetSelectedRows() const
{
	Vector<int> out;
	if(!multiselect) {
		if(IsSelectableRow(currow))
			out.Add(currow);
		return out;
	}
	for(int i = 0; i < selected_rows.GetCount(); ++i) {
		int r = selected_rows[i];
		if(IsSelectableRow(r))
			out.Add(r);
	}
	Upp::Sort(out);
	return out;
}

void GridEz::ShiftSelectionOnInsert(int index)
{
	if(select_anchor >= index)
		++select_anchor;
	if(selected_rows.IsEmpty())
		return;
	Upp::Index<int> shifted;
	for(int i = 0; i < selected_rows.GetCount(); ++i) {
		int r = selected_rows[i];
		shifted.Add(r >= index ? r + 1 : r);
	}
	selected_rows = std::move(shifted);
}

void GridEz::ShiftSelectionOnRemove(int index)
{
	if(select_anchor == index)
		select_anchor = -1;
	else if(select_anchor > index)
		--select_anchor;
	if(selected_rows.IsEmpty())
		return;
	Upp::Index<int> shifted;
	bool removed = false;
	for(int i = 0; i < selected_rows.GetCount(); ++i) {
		int r = selected_rows[i];
		if(r == index) {
			removed = true;
			continue;
		}
		shifted.Add(r > index ? r - 1 : r);
	}
	selected_rows = std::move(shifted);
	if(removed && WhenSelection)
		WhenSelection();
}

void GridEz::UpdateSelectionAfterMove(int old_row, dword mod_flags)
{
	if(!multiselect || !IsSelectableRow(currow))
		return;
	bool shift = (mod_flags & Upp::K_SHIFT) != 0;
	bool ctrl = (mod_flags & Upp::K_CTRL) != 0;

	if(ctrl && !shift)
		return;
	if(shift) {
		if(!IsSelectableRow(select_anchor))
			select_anchor = IsSelectableRow(old_row) ? old_row : currow;
		if(!ctrl)
			selected_rows.Clear();
		int lo = min(select_anchor, currow);
		int hi = max(select_anchor, currow);
		for(int r = lo; r <= hi; ++r) {
			if(IsSelectableRow(r) && selected_rows.Find(r) < 0)
				selected_rows.Add(r);
		}
	}
	else {
		selected_rows.Clear();
		selected_rows.Add(currow);
		select_anchor = currow;
	}
	Refresh();
	if(WhenSelection)
		WhenSelection();
}

void GridEz::ApplyDragRange(int target_row)
{
	if(!IsSelectableRow(target_row))
		return;
	if(!IsSelectableRow(select_anchor))
		select_anchor = target_row;

	Upp::Index<int> next;
	if(drag_add_mode) {
		for(int i = 0; i < drag_base_selection.GetCount(); ++i)
			next.Add(drag_base_selection[i]);
	}
	int lo = min(select_anchor, target_row);
	int hi = max(select_anchor, target_row);
	for(int r = lo; r <= hi; ++r) {
		if(!IsSelectableRow(r))
			continue;
		int k = next.Find(r);
		if(!drag_add_mode || drag_toggle_val) {
			if(k < 0)
				next.Add(r);
		}
		else if(k >= 0) {
			next.Remove(k);
		}
	}
	selected_rows = std::move(next);
}

} // namespace lz
