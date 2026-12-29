#include "../CtrlLibExt.h"

namespace lz {

GridEz& GridEz::TreeColumn(int col)
{
	treecol = col;
	TreeChanged();
	return *this;
}

bool GridEz::IsTreeRow(int row) const
{
	return treecol >= 0 && treecol < GetColCount() &&
	       row >= GetIndexOfFirstNonfixedRow() && row <= GetIndexOfLastNonfixedRow();
}

bool GridEz::HasChildren(int row) const
{
	return IsTreeRow(row) && row < GetIndexOfLastNonfixedRow() &&
	       rows[row + 1].Level() > rows[row].Level();
}

int GridEz::GetParentRow(int row) const
{
	if(!IsTreeRow(row) || rows[row].Level() == 0)
		return -1;
	int level = rows[row].Level();
	for(int i = row - 1; i >= GetIndexOfFirstNonfixedRow(); --i)
		if(rows[i].Level() < level)
			return i;
	return -1;
}

bool GridEz::IsOpen(int row) const
{
	return HasChildren(row) && !rows[row].IsClosed();
}

int GridEz::VisibleAncestor(int row) const
{
	for(int i = GetParentRow(row); i >= 0; i = GetParentRow(i))
		if(rows[i].IsClosed())
			row = i;
	return row;
}

void GridEz::TreeChanged()
{
	if(IsEditing() && VisibleAncestor(editrow) != editrow) {
		if(!AcceptEdit())
			CancelEdit();
	}
	InvalidateLayout();
	cached_data.resizing_rc = -1;

	int visible = VisibleAncestor(currow);
	if(visible != currow) {
		currow = visible;
		ScrollInto(currow);
	}
	if(multiselect && !selected_rows.IsEmpty()) {
		Upp::Index<int> kept;
		bool changed = false;
		for(int i = 0; i < selected_rows.GetCount(); ++i) {
			int r = selected_rows[i];
			if(IsSelectableRow(r))
				kept.Add(r);
			else
				changed = true;
		}
		if(changed) {
			selected_rows = std::move(kept);
			if(WhenSelection)
				WhenSelection();
		}
	}
	Refresh();
}

GridEz& GridEz::Open(int row, bool open)
{
	if(!HasChildren(row) || IsOpen(row) == open)
		return *this;
	rows[row].AllocRowFormat();
	rows[row].InfoPtr()->closed = !open;
	TreeChanged();
	return *this;
}

Rect GridEz::TreeButtonRect(int row) const
{
	int step = Upp::DPI(20);
	return Upp::RectC(rows[row].Level() * step, (GetRowHeight(row) - step) / 2, step, step);
}

bool GridEz::IsTreeButton(const CellPoint& cp) const
{
	return cp.col == treecol && HasChildren(cp.row) && TreeButtonRect(cp.row).Contains(cp.point);
}

} // namespace lz
