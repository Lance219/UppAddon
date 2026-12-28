#include "../CtrlLibExt.h"
#define LTIMING RTIMING

#include <algorithm>

namespace lz {
GridEz::CachedData GridEz::cached_data;

GridEz::GridEz()
	: fixedtoprows(0)
	, fixedbtmrows(0)
	, fixedleftcols(0)
	, fixedrightcols(0)
{
	scrollx.Horz().WhenScroll = [this] {
		cached_data.scrollx_changed = true;
		Refresh();
	};
	scrolly.WhenScroll = [this] {
		cached_data.scrolly_changed = true;
		Refresh();
	};
	scrollx.SetLine(5);
	scrolly.SetLine(10);
	scrollx.NoAutoHide();
	scrolly.NoAutoHide();
	AddFrame(scrolly);
	AddFrame(scrollx);
	currow = -1;
	curcol = -1;
	fixedrowwantcursor = false;
	fixedcolwantcursor = false;
	fitcolumns = false;
	fitrows = false;
	highlightcurrow = true;
	rowcanresize = true; // to default to false
	colcanresize = true;
	oneclickedit = false;
	enterliketab = false;
	accepting_edit = false;
	multiselect = false;
	drag_selecting = false;
	drag_moved = false;
	drag_add_mode = false;
	drag_toggle_val = true;
	autohidesbs = true;
	SetPaintAsFocused(*this, false);
	
	DefaultRowHeightFromFont().DefaultColWidthFromFont();
}

GridEz::~GridEz()
{
	Ctrl* c = editctrl;
	editrow = -1;
	editcol = -1;
	editctrl = nullptr;
	if(c) {
		Unbox(*c);
		c->Remove();
	}
}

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
	if(cached_data.who == this) {
		cached_data.who = nullptr;
		cached_data.resizing_rc = -1;
	}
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
			selected_rows = pick(kept);
			if(WhenSelection)
				WhenSelection();
		}
	}
	Refresh();
}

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
	selected_rows = pick(shifted);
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
	selected_rows = pick(shifted);
	if(removed && WhenSelection)
		WhenSelection();
}

void GridEz::UpdateSelectionAfterMove(int old_row, dword mod_flags)
{
	if(!multiselect || !IsSelectableRow(currow))
		return;
	bool shift = (mod_flags & Upp::K_SHIFT) != 0;
	bool ctrl = (mod_flags & Upp::K_CTRL) != 0;

	if(ctrl && !shift) {
		// Ctrl + navigation moves focus cursor only; selection stays intact.
		return;
	}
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
		else {
			if(k >= 0)
				next.Remove(k);
		}
	}
	selected_rows = pick(next);
}

void GridEz::PlaceEditCtrl()
{
	if(!IsEditing())
		return;
	const auto& map = CellMap();
	Rect cellrect(map.Left(editcol), map.Top(editrow), map.Right(editcol), map.Bottom(editrow));
	Rect visible = cellrect;
	map.translateRect(cellrect, visible,
	                  IsFixedTopRow(editrow) ? 0 : IsFixedBtmRow(editrow) ? 2 : 1,
	                  IsFixedLeftCol(editcol) ? 0 : IsFixedRightCol(editcol) ? 2 : 1);

	CellFormat fmt(nullptr);
	fmt.Compose(rows[editrow].GetFormat(editcol), cols[editcol], format);
	Rect r(cellrect);
	r.left += fmt.MarginLeft();
	r.right -= fmt.MarginRight();
	r.top += fmt.MarginTop();
	r.bottom -= fmt.MarginBottom();
	if(editcol == treecol && IsTreeRow(editrow))
		r.left += TreeButtonRect(editrow).right;
	r.left += fmt.PaddingLeft();
	r.right -= fmt.PaddingRight();
	r.top += fmt.PaddingTop();
	r.bottom -= fmt.PaddingBottom();

	if(r.IsEmpty() || visible.IsEmpty()) {
		if(IsBoxed(*editctrl))
			Unbox(*editctrl);
		editctrl->SetRect(0, 0, 0, 0);
	}
	else if(cellrect != visible) {
		CheckBox(*editctrl, r, visible);
	}
	else {
		if(IsBoxed(*editctrl))
			Unbox(*editctrl);
		editctrl->SetRect(r);
	}
}

void GridEz::EndEdit()
{
	Ctrl* c = editctrl;
	bool had_focus = c && c->HasFocusDeep();
	editrow = -1;
	editcol = -1;
	editctrl = nullptr;
	if(c) {
		Unbox(*c);
		c->Remove();
	}
	if(had_focus && IsWantFocus())
		SetFocus();
	Refresh();
	if(WhenEndEdit)
		WhenEndEdit();
}

bool GridEz::StartEdit(int row, int col)
{
	if(row < 0 || row >= GetCount() || col < 0 || col >= GetColCount())
		return false;
	if(IsFixedRow(row) || IsFixedCol(col) || cols[col].IsHidden())
		return false;
	if(rows[row].DataStorage() == DT_EXTERNAL || rows[row].GetCell(col).GetCtrl() != nullptr)
		return false;
	if(VisibleAncestor(row) != row)
		return false;

	Ctrl* ctrl = cols[col].Edit();
	if(!ctrl)
		return false;

	if(IsEditing()) {
		if(editrow == row && editcol == col && editctrl == ctrl) {
			ctrl->SetFocus();
			return true;
		}
		if(!AcceptEdit())
			return false;
	}

	if(WhenBeforeEdit && !WhenBeforeEdit(row, col))
		return false;

	currow = row;
	curcol = (int16)col;
	if(multiselect && (selected_rows.GetCount() != 1 || selected_rows.Find(row) < 0)) {
		selected_rows.Clear();
		selected_rows.Add(row);
		select_anchor = row;
		if(WhenSelection)
			WhenSelection();
	}
	ScrollInto(row);
	if(!IsFitColumns())
		scrollx.Set(CellMap().col.MakeVisible(col));

	editrow = row;
	editcol = (int16)col;
	editctrl = ctrl;

	ctrl->SetData(Get0(row, col));
	ctrl->ClearModify();
	if(!HasChildDeep(ctrl))
		Add(*ctrl);
	PlaceEditCtrl();
	ctrl->Show();
	ctrl->SetFocus();
	if(auto* ef = dynamic_cast<EditField*>(ctrl))
		ef->SelectAll();
	Refresh();
	return true;
}

bool GridEz::AcceptEdit()
{
	if(!IsEditing() || accepting_edit)
		return true;
	struct AcceptGuard {
		GridEz& g;
		~AcceptGuard() { g.accepting_edit = false; }
	};
	accepting_edit = true;
	AcceptGuard guard{*this};
	int r = editrow;
	int c = editcol;
	Ctrl* ctrl = editctrl;
	if(ctrl->IsModified()) {
		Value v = ctrl->GetData();
		if(WhenAcceptEdit) {
			if(!WhenAcceptEdit(r, c, v)) {
				if(IsEditing() && editctrl == ctrl)
					ctrl->SetFocus();
				return false;
			}
		}
		else {
			Set(r, c, v);
		}
		SetModify();
	}
	if(IsEditing() && editrow == r && editcol == c && editctrl == ctrl) {
		ctrl->ClearModify();
		EndEdit();
	}
	return true;
}

void GridEz::CancelEdit()
{
	if(!IsEditing())
		return;
	editctrl->ClearModify();
	EndEdit();
}

bool GridEz::MoveEdit(int direction)
{
	int r = editrow;
	int c = editcol;
	if(!AcceptEdit())
		return false;
	if(r < GetIndexOfFirstNonfixedRow() || r > GetIndexOfLastNonfixedRow())
		return false;
	for(int next = c + direction; next >= 0 && next < GetColCount(); next += direction) {
		if(StartEdit(r, next))
			return true;
	}

	// Wrap to the next/previous visible row's first/last editable column.
	const auto& axis = CellMap().row;
	int first = GetIndexOfFirstNonfixedRow();
	int last = GetIndexOfLastNonfixedRow();
	int target_row = -1;
	for(int nr = r + direction; nr >= first && nr <= last; nr += direction) {
		if(axis.width(nr) > 0) {
			target_row = nr;
			break;
		}
	}
	if(target_row < 0 && direction > 0 && WhenAppendRow) {
		int before = GetCount();
		WhenAppendRow();
		if(GetCount() > before)
			target_row = GetIndexOfLastNonfixedRow();
	}
	if(target_row >= 0) {
		int start_col = direction > 0 ? 0 : GetColCount() - 1;
		for(int nc = start_col; nc >= 0 && nc < GetColCount(); nc += direction) {
			if(StartEdit(target_row, nc))
				return true;
		}
	}
	return false;
}

GridEz& GridEz::Open(int row, bool open)
{
	if(!HasChildren(row) || IsOpen(row) == open)
		return *this;

	rows[row].AllocRowFormat();
	rows[row].info->closed = !open;
	TreeChanged();
	return *this;
}

GridEz& GridEz::SetCursor(int row)
{
	if(row >= 0 && row < GetCount()) {
		currow = VisibleAncestor(row);
		if(multiselect && selected_rows.IsEmpty() && IsSelectableRow(currow)) {
			selected_rows.Add(currow);
			select_anchor = currow;
		}
		Refresh();
	}
	return *this;
}

GridEz& GridEz::ScrollInto(int row)
{
	if(row >= 0 && row < GetCount())
		scrolly.Set(CellMap().row.MakeVisible(VisibleAncestor(row)));
	return *this;
}

// Cell-relative geometry is shared by drawing and hit testing, including scrolled cells.
Rect GridEz::TreeButtonRect(int row) const
{
	int step = Upp::DPI(20);
	return Upp::RectC(rows[row].Level() * step, (GetRowHeight(row) - step) / 2, step, step);
}

bool GridEz::IsTreeButton(const CellPoint& cp) const
{
	return cp.col == treecol && HasChildren(cp.row) && TreeButtonRect(cp.row).Contains(cp.point);
}

bool GridEz::DetermineCellPosition(int screenr, int screenc, int region_index, int r,
                                   CellPainter& di)
{
	int c = cached_data.map.col.visibles[screenc];

	switch(region_index) {
	case -2: // part of a region but not leading Cell, skip drawing
		return false;

	case -1: // non-joined cell
		di.cellrect.left = cached_data.map.Left(c);
		di.cellrect.right = cached_data.map.Right(c);
		di.cellrect.top = cached_data.map.Top(r);
		di.cellrect.bottom = cached_data.map.Bottom(r);
		di.row = r;
		di.col = c;
		cached_data.map.translateRect(di.cellrect, di.visible_rect,
		                              IsFixedTopRow(di.row)   ? 0
		                              : IsFixedBtmRow(di.row) ? 2
		                                                      : 1,
		                              IsFixedLeftCol(di.col)    ? 0
		                              : IsFixedRightCol(di.col) ? 2
		                                                        : 1);

		break;

	default: // first visible Cell in a region.
		ASSERT(region_index >= 0 && region_index < joinedCells.size());
		{
			Rect region = joinedCells[region_index];

			di.cellrect.left = cached_data.map.Left(region.left);
			di.cellrect.top = cached_data.map.Top(region.top);
			di.cellrect.right = cached_data.map.Right(region.right - 1);
			di.cellrect.bottom = cached_data.map.Bottom(region.bottom - 1);

			di.row = region.top;
			di.col = region.left;

			cached_data.map.translateRect(di.cellrect, di.visible_rect,
			                              IsFixedTopRow(region.top)   ? 0
			                              : IsFixedBtmRow(region.top) ? 2
			                                                          : 1,
			                              IsFixedLeftCol(region.left)    ? 0
			                              : IsFixedRightCol(region.left) ? 2
			                                                             : 1,
			                              IsFixedTopRow(region.bottom - 1)   ? 0
			                              : IsFixedBtmRow(region.bottom - 1) ? 2
			                                                                 : 1,
			                              IsFixedLeftCol(region.right - 1)    ? 0
			                              : IsFixedRightCol(region.right - 1) ? 2
			                                                                  : 1);

			// mark cells in the region painted
			for(int k = screenr; k < cached_data.map.row.visibles.size() &&
			                     cached_data.map.row.visibles[k] < region.bottom;
			    ++k)
				for(int m = screenc; m < cached_data.map.col.visibles.size() &&
				                     cached_data.map.col.visibles[m] < region.right;
				    ++m)
					cached_data.map.joined[k][m] = -2; // mark the region as painted
		}
	}
	return true;
}

void GridEz::DetermineCellFormat(const CellFormat& rowf, const CellFormat& colf,
                                 const CellFormat& gridf, CellPainter& di)
{
	di.Compose(rowf, colf, gridf);

	bool focused = HasFocus() || IsPaintAsFocused(*this);
	bool row_selected = multiselect ? IsSelected(di.row) : IsCurRow(di.row);
	bool cur_unselected = multiselect && IsCurRow(di.row) && !row_selected && IsSelectableRow(di.row);

	if(row_selected && HighligthCurRow()) {
		di.Ink(focused ? SColorHighlightText() : SBlack());
		di.Paper(focused ? SColorHighlight()
		                 : Blend(SColorDisabled, SColorPaper));
	}
	else if(cur_unselected && HighligthCurRow()) {
		di.Paper(Blend(SColorHighlight(), SColorPaper(), focused ? 185 : 220));
	}
	else if(IsFixedRow(di.row) || IsFixedCol(di.col))
		di.Paper(SColorFace());

	if(WhenRowColor && IsRowInE(di.row) && !row_selected && !cur_unselected) {
		Color ink = di.Ink();
		Color paper = di.Paper();
		WhenRowColor(di.row - GetFixedTopRowCount(), ink, paper, 0);
		di.Ink(ink);
		di.Paper(paper);
	}
}

void GridEz::Paint(Draw& w)
{
	LTIMING("GridEz::Paint");
	LOG("GridEz::Paint");
	Rect rect(GetSize());
	w.DrawRect(rect, SColorPaper());

	if(GetColCount() <= 0 || GetRowCount() == 0 ||
	   GetRowCount() < GetFixedRowCount() ||
	   GetColCount() < fixedleftcols + fixedrightcols)
		return;

	PreparePainter();

	CellPainter di(w, this);
	Upp::Index<Ctrl *> visiblectrls;

	// screenr: screen row index; r: full picture row index. screenc, c similar to these.
	for(int screenr = 0; screenr < cached_data.map.row.visibles.GetCount(); ++screenr) {
		auto& vr = cached_data.map.joined[screenr];
		int r = cached_data.map.row.visibles[screenr];
		for(int screenc = 0; screenc < cached_data.map.col.visibles.GetCount(); ++screenc) {
			di.Clear();

			if(!DetermineCellPosition(screenr, screenc, vr[screenc], r, di))
				continue;

			Row& row = rows[di.row];
			Column& col = cols[di.col];

			DetermineCellFormat(row.GetFormat(di.col), col, format, di);

			di.datacol = col.DataColumn();

			di.datarow = -1;

			switch(row.DataStorage()) {

			case DT_EXTERNAL:
				di.datarow = row.RowDataId();

			case DT_NODATA: // now action
				break;

			default:
				if(IsEditing() && di.row == editrow && di.col == editcol)
					di.ctrl = editctrl;
				else
					di.ctrl = row.GetCell(di.col).GetCtrl();
				if(di.ctrl) {
					Ctrl& c = *di.ctrl;

					if(!HasChildDeep(&c)){
						Add(c);
					}
					visiblectrls.Add(&c);
				}
				else if(!IsFixedRow(di.row) && col.GetConvert())
					di.text = Upp::AsString(col.GetConvert()->Format(row.GetData(di.col)));
				else
					di.text = row.GetText(di.col);
			}
			if(!WhenPaintingCell(di))
				di.Paint();
		}
	}

	// A collapsed or scrolled-out cell no longer receives Paint. Detach its editor
	// until the cell is visible again, keeping its value and ownership intact.
	for(Ctrl *c : cellctrls)
		if(c && visiblectrls.Find(c) < 0 && HasChildDeep(c)) {
			Unbox(*c);
			c->Remove();
		}
	cellctrls.Clear();
	for(Ctrl *c : visiblectrls)
		cellctrls.Add(c);
}

void GridEz::CheckUpdateCache() const
{
	// to be optimized
	const_cast<GridEz*>(this)->PreparePainter();
}

const GridEz::CAManager& GridEz::CellMap() const
{
	// The layout cache is shared. Input may arrive before the next Paint.
	const auto& map = cached_data.map;
	if(cached_data.who != this || cached_data.orig_size != GetSize() ||
	   map.row.ends.GetCount() != GetCount() || map.col.ends.GetCount() != GetColCount() ||
	   map.row.scroll != scrolly || map.col.scroll != scrollx)
		CheckUpdateCache();
	return map;
}

void GridEz::PreparePainter()
{
	Size sz = GetSize();
	//	DUMP(cached_data.who);
	//	DUMP(sz);
	//	DUMP(cached_data.orig_size);

	if(cached_data.who == this && cached_data.orig_size == sz && cached_data.NoFlagIsSet()) {
		LOG(Upp::Format("GridEz::PreparePainter(), cache hit! Who = %p",
		                (void*)cached_data.who));
		return;
	}
	else {
		if(cached_data.who != this)
			cached_data.resizing_rc = -1;
		cached_data.who = this;
		cached_data.FlagMarkAll();
	}

	DoRowAccumulator();
	DoColWidthNSbs(sz);
	DoColAccumulator();
	cached_data.orig_size = GetSize();

	auto& map = cached_data.map;
	map.Set(sz, scrollx, scrolly, fixedleftcols, fixedrightcols, fixedtoprows, fixedbtmrows);
	// Collapsing a branch can put the old scroll position past the new last row.
	// Clamp before looking up the first visible cell, even if the scrollbar disappeared.
	scrollx.Set(scrollx, map.WidthOfEInGrid(), map.WidthOfEInFullPicture());
	scrolly.Set(scrolly, map.HeightOfEInGrid(), map.HeightOfEInFullPicture());
	map.col.scroll = scrollx;
	map.row.scroll = scrolly;
	map.col.UpdateVisibles(fixedleftcols, fixedrightcols, sz.cx);
	map.row.UpdateVisibles(fixedtoprows, fixedbtmrows, sz.cy);

	// construct the cached_data.map.joined matrix. see help file for
	// the meaning of the member var 'joined'.
	ConstructJoinedMatrix();
	//	cached_data.FlagClearAll();
}

void GridEz::ConstructJoinedMatrix()
{
	cached_data.map.joined.SetCount(cached_data.map.row.visibles.size());
	for(auto& r : cached_data.map.joined) {
		r.Clear();
		r.SetCount(cached_data.map.col.visibles.size(), -1);
	}

	for(int i = 0; i < joinedCells.size(); ++i) {
		Rect region = joinedCells[i];
		// A hidden anchor must not paint its value over a visible sibling.
		if(IsTreeRow(region.top) && cached_data.map.row.width(region.top) == 0)
			continue;
		--region.bottom;
		--region.right;

		for(int j = 0; j < cached_data.map.row.visibles.size(); ++j) {
			if(cached_data.map.row.visibles[j] < region.top)
				continue;

			if(cached_data.map.row.visibles[j] > region.bottom)
				break;

			for(int k = 0; k < cached_data.map.col.visibles.size(); ++k) {
				if(cached_data.map.col.visibles[k] < region.left)
					continue;

				if(cached_data.map.col.visibles[k] > region.right)
					break;

				cached_data.map.joined[j][k] = i; // i is the index of a region
			}
		}
	}
}

void GridEz::DoColAccumulator()
{
	int t = 0, w;
	CAManager::Accum& _colacc = cached_data.map.col;

	_colacc.ends.SetCount(GetColCount());

	for(int i = 0; i < GetColCount(); ++i) {
		w = cols[i].Width();
		t += w;
		_colacc.ends[i] = t;
	}
}

void GridEz::DoRowAccumulator()
{
	auto& ends = cached_data.map.row.ends;
	ends.SetCount(GetRowCount());
	int total = 0, closedLevel = INT_MAX;
	for(int i = 0; i < GetRowCount(); ++i) {
		const Row& row = rows[i];
		bool inTree = IsTreeRow(i);
		int level = inTree ? row.Level() : 0;
		// Equal ends give hidden rows zero layout height without changing their data.
		if(level <= closedLevel) {
			total += RowHeight(row);
			closedLevel = inTree && row.IsClosed() ? level : INT_MAX;
		}
		ends[i] = total;
	}
}

GridEz& GridEz::SetRowCount(int n)
{
	if(n != GetRowCount() && n >= fixedtoprows + fixedbtmrows) {
		if(n < GetRowCount())
			joinedCells.RemoveRows(n, GetRowCount() - n);
		rows.SetCount(n);
		if(currow >= n)
			currow = -1;
		if(cached_data.who == this)
			cached_data.who = nullptr;
		Refresh();
	}

	return *this;
}

GridEz& GridEz::SetColCount(int n)
{
	if(n != GetColCount() && n >= fixedleftcols + fixedrightcols) {
		cols.SetCount(n);
		Refresh();
	}

	return *this;
}

GridEz& GridEz::SetFixedLeftColCount(int n)
{
	ASSERT(n >= 0);

	if(n != fixedleftcols) {
		fixedleftcols = n;
		Refresh();
	}

	return *this;
}

GridEz& GridEz::SetFixedRightColCount(int n)
{
	ASSERT(n >= 0);

	if(n != fixedrightcols) {
		fixedrightcols = n;
		Refresh();
	}

	return *this;
}

GridEz& GridEz::SetFixedTopRowCount(int n)
{
	ASSERT(n >= 0);

	if(n != fixedtoprows) {
		fixedtoprows = n;
		Refresh();
	}

	return *this;
}

GridEz& GridEz::SetFixedBottomRowCount(int n)
{
	ASSERT(n >= 0);

	if(n != fixedbtmrows) {
		fixedbtmrows = n;
		Refresh();
	}

	return *this;
}

GridEz::Column& GridEz::AddColumn(int width, int dataid)
{
	Column& c = cols.Add();
	c.DataColumn(dataid);
	c.Width(width);
	return c;
}

GridEz::Column& GridEz::AddColumn(String name, int width, int dataid)
{
	Column& c = cols.Add();
	c.DataColumn(dataid);
	c.Width(width);

	if(GetFixedTopRowCount() < 1)
		SetFixedTopRowCount(1);

	if(GetRowCount() == 0) {
		AddRow(name).GetRowFormat().Bold(tribool::True);
	}

	else
		rows[0].At(cols.GetCount() - 1) = name;

	return c;
}

GridEz::Column& GridEz::AddColumn(StrLiteral name, int width, int dataid)
{
	Column& c = cols.Add();
	c.DataColumn(dataid);
	c.Width(width);

	if(GetFixedTopRowCount() < 1)
		SetFixedTopRowCount(1);

	if(GetRowCount() == 0) {
		AddRow(name).GetRowFormat().Bold(tribool::True);
	}

	else
		rows[0].At(cols.GetCount() - 1) = name;

	return c;
}

// GridEz::Row& GridEz::AddRow ( int height )
//{
// }

GridEz::Row& GridEz::AddExternalRow(uint64 rowdataid, int height)
{
	ASSERT(height >= DEFAULT_ROW_HEIGHT);
	ASSERT(rowdataid != uint64(-1));
	return rows.Add().StoreDataIDAndHeight(rowdataid, height);
}

GridEz::Row& GridEz::InsertRow(int index, int height)
{
	ASSERT(height >= DEFAULT_ROW_HEIGHT);
	Row* p = index >= GetCount() ? &rows.At(index) : &rows.Insert(index);
	if(index < GetCount() - 1) {
		if(currow >= index)
			++currow;
		ShiftSelectionOnInsert(index);
	}
	if(height != DEFAULT_ROW_HEIGHT)
		p->Height(height);
	return *p;
}

GridEz::Row& GridEz::InsertExternalRow(int index, uint64 rowid, int height)
{
	ASSERT(height >= DEFAULT_ROW_HEIGHT);
	ASSERT(rowid != uint64(-1));
	Row* p = index >= GetCount() ? &rows.At(index) : &rows.Insert(index);
	if(index < GetCount() - 1) {
		if(currow >= index)
			++currow;
		ShiftSelectionOnInsert(index);
	}
	return (*p).StoreDataIDAndHeight(rowid, height);
}

// joined regions are ordered by
// top, left (One cell cannot belong to more than 1 block of joined cells)
//
// user to guarantee joined regions don't overlap
//
GridEz& GridEz::JoinCells(int startcol, int startrow, int countcol, int countrow)
{
	joinedCells.Add(startcol, startrow, startcol + countcol, startrow + countrow);

	return *this;
}

GridEz& GridEz::UnjoinCells(int col, int row)
{
	joinedCells.RemoveRegionContainsCell(col, row);
	return *this;
}

Value GridEz::Get0(int row, int col) const
{
	Value v;

	if(row < 0) {
		if(currow >= 0)
			row = currow;
		else
			return Null;
	}

	if(row >= GetCount() || col < 0)
		return Null;

	const Row& r = rows[row];

	switch(r.DataStorage()) {

	case DT_EXTERNAL:
		// di.datarow = row.RowDataId();
		return Null; // for now

	case DT_NODATA:  // now action
		return Null; // fow now
		break;

	default:
		v = r.GetData(col);
	}

	return v;
}

GridEz& GridEz::Clear(bool columns)
{
	CancelEdit();
	currow = -1;
	curcol = -1;
	selected_rows.Clear();
	select_anchor = -1;
	drag_selecting = false;
	drag_moved = false;
	drag_base_selection.Clear();
	rows.Clear();
	joinedCells.Clear();
	scrollx.Set(0);
	scrolly.Set(0);
	scrolly.SetTotal(0);
	scrollx.SetTotal(0);
	// cached_data.map.Clear();

	if(columns)
		cols.Clear();

	if(cached_data.who == this)
		cached_data.who = nullptr;
	Refresh();
	return *this;
}

GridEz& GridEz::ClearNonfixedRows()
{
	CancelEdit();
	currow = -1;
	selected_rows.Clear();
	select_anchor = -1;
	drag_selecting = false;
	drag_moved = false;
	drag_base_selection.Clear();
	if(GetCount() > GetFixedRowCount()) {
		int n = GetCount() - GetFixedRowCount();
		joinedCells.RemoveRows(fixedtoprows, n);
		rows.Remove(fixedtoprows, n);
	}

	if(cached_data.who == this)
		cached_data.who = nullptr;
	scrolly.Set(0);
	scrolly.SetTotal(0);
	Refresh();
	return *this;
}

void GridEz::State(int reason)
{
	if(reason == FOCUS)
		Refresh();
}

void GridEz::MouseWheel(Point, int zdelta, dword) { scrolly.Wheel(zdelta); }

void GridEz::LeftDown(Point p, dword flags)
{
	auto cp = GridToCell(p);
	if(IsEditing() && (cp.row != editrow || cp.col != editcol)) {
		if(!AcceptEdit())
			return;
	}
	if(IsTreeButton(cp)) {
		if(IsWantFocus())
			SetFocus();
		curcol = treecol;
		SetCursor(cp.row).Toggle(cp.row);
		return;
	}

	bool resizing = (cached_data.resizing_rc != -1);
	if(resizing) {
		SetCapture();
		if(cached_data.is_row) {
			cached_data.orig_position = p.y;
			cached_data.orig_dimension = GetRowHeight(cached_data.resizing_rc);
		}
		else {
			cached_data.orig_position = p.x;
			cached_data.orig_dimension = GetColFullWidth(cached_data.resizing_rc);
			if(IsFitColumns()) {
				cached_data.orig_dimensions.SetCount(GetColCount() - cached_data.resizing_rc -
				                                     1);
				for(int i = cached_data.resizing_rc + 1, j = 0; i < GetColCount(); ++i, ++j)
					cached_data.orig_dimensions[j] = GetColFullWidth(i);
			}
		}
		cached_data.orig_position = cached_data.is_row ? p.y : p.x;
	}

	int old_currow = currow;
	bool row_changed = false;
	if(cp.row != -1 && cp.row != currow && (IsFixedRowWantCursor() || !IsFixedRow(cp.row))) {
		currow = cp.row;
		row_changed = true;
		Refresh();
	}

	if(cp.col != -1 && cp.col != curcol &&
	   (cp.col == treecol || IsFixedColWantCursor() || !IsFixedCol(cp.col))) {
		curcol = cp.col;
		Refresh();
	}

	if(IsWantFocus())
		SetFocus();

	bool ctrl = (flags & Upp::K_CTRL) != 0;
	bool shift = (flags & Upp::K_SHIFT) != 0;
	bool sel_changed = false;

	if(multiselect && !resizing && IsSelectableRow(cp.row)) {
		drag_start_row = cp.row;
		drag_start_col = (int16)cp.col;
		drag_moved = false;
		drag_base_selection.Clear();

		if(ctrl && shift) {
			for(int i = 0; i < selected_rows.GetCount(); ++i)
				drag_base_selection.Add(selected_rows[i]);
			if(!IsSelectableRow(select_anchor))
				select_anchor = IsSelectableRow(old_currow) ? old_currow : cp.row;
			drag_add_mode = true;
			drag_toggle_val = true;
			drag_moved = true;
			ApplyDragRange(cp.row);
			sel_changed = true;
		}
		else if(shift) {
			if(!IsSelectableRow(select_anchor))
				select_anchor = IsSelectableRow(old_currow) ? old_currow : cp.row;
			drag_add_mode = false;
			drag_toggle_val = true;
			drag_moved = true;
			ApplyDragRange(cp.row);
			sel_changed = true;
		}
		else if(ctrl) {
			for(int i = 0; i < selected_rows.GetCount(); ++i)
				drag_base_selection.Add(selected_rows[i]);
			bool now_sel = selected_rows.Find(cp.row) < 0;
			select_anchor = cp.row;
			drag_add_mode = true;
			drag_toggle_val = now_sel;
			ApplyDragRange(cp.row);
			sel_changed = true;
		}
		else {
			if(selected_rows.GetCount() != 1 || selected_rows.Find(cp.row) < 0)
				sel_changed = true;
			selected_rows.Clear();
			selected_rows.Add(cp.row);
			select_anchor = cp.row;
			drag_add_mode = false;
			drag_toggle_val = true;
		}

		drag_selecting = true;
		SetCapture();
		Refresh();
	}

	if(row_changed && WhenCursor)
		WhenCursor();
	if(sel_changed && WhenSelection)
		WhenSelection();

	if(!multiselect && oneclickedit && !HasCapture() && cp.row >= 0 && cp.col >= 0)
		StartEdit(cp.row, cp.col);

	if(WhenLeftClick) {
		WhenLeftClick(p, flags);
	}
}

void GridEz::LeftUp(Point p, dword flags)
{
	if(drag_selecting) {
		bool should_edit = oneclickedit && !drag_moved &&
		                   !(flags & (Upp::K_CTRL | Upp::K_SHIFT)) &&
		                   drag_start_row >= 0 && drag_start_col >= 0;
		int er = drag_start_row;
		int ec = drag_start_col;
		drag_selecting = false;
		drag_moved = false;
		drag_base_selection.Clear();
		if(HasCapture())
			ReleaseCapture();
		if(should_edit)
			StartEdit(er, ec);
		return;
	}
	if(HasCapture())
		ReleaseCapture();
}

void GridEz::CancelMode()
{
	drag_selecting = false;
	drag_moved = false;
	drag_base_selection.Clear();
	Ctrl::CancelMode();
}

void GridEz::LeftDouble(Point p, dword flags)
{
	if(multiselect && (flags & (Upp::K_CTRL | Upp::K_SHIFT)))
		return;
	auto cp = GridToCell(p);
	if(cp.col == treecol && HasChildren(cp.row)) {
		// A double click starts with LeftDown, which already handles the button.
		if(IsTreeButton(cp))
			return;
		if(StartEdit(cp.row, cp.col))
			return;
		Toggle(cp.row);
		return;
	}
	if(StartEdit(cp.row, cp.col))
		return;
	if(WhenLeftDouble) {
		WhenLeftDouble(p, flags);
	}
}

void GridEz::RightDown(Point p, dword)
{
	auto cp = GridToCell(p);
	if(cp.row >= 0 && !IsFixedRow(cp.row)) {
		if(AcceptEdit()) {
			bool row_changed = (cp.row != currow);
			currow = cp.row;
			bool sel_changed = false;
			if(multiselect && !IsSelected(cp.row)) {
				selected_rows.Clear();
				selected_rows.Add(cp.row);
				select_anchor = cp.row;
				sel_changed = true;
			}
			Refresh();
			if(row_changed && WhenCursor)
				WhenCursor();
			if(sel_changed && WhenSelection)
				WhenSelection();
		}
	}
	if(WhenBar)
		MenuBar::Execute(WhenBar);
}
//#include <ctime>
//Image  GridEz::MouseEvent(int event, Point p, int zdelta, dword keyflags)
//{
//	auto cpc = GridPointToChildCtrl(p);
//	auto ret = cpc.ctrl ?
//		cpc.ctrl->MouseEvent(event, cpc.point, zdelta, keyflags)
//		:CursorImage(p,keyflags);
//	LOG(std::time(NULL));
//	Refresh();
//	return ret;
//}


void GridEz::MouseMove(Point p, dword flags)
{
	if(HasCapture()) {
		if(cached_data.resizing_rc != -1) {
			int new_position;

			if(cached_data.is_row) {
				new_position = p.y;
				if(IsFixedBtmRow(cached_data.resizing_rc)) {
					ResizeRow(cached_data.resizing_rc, cached_data.orig_dimension -
					                                       cached_data.orig_position +
					                                       new_position);
				}
				else {
					ResizeRow(cached_data.resizing_rc, cached_data.orig_dimension +
					                                       new_position -
					                                       cached_data.orig_position);
				}
			}
			else {
				new_position = p.x;
				if(IsFixedRightCol(cached_data.resizing_rc)) {
					ResizeCol(cached_data.resizing_rc,
					          cached_data.orig_position - new_position);
				}
				else {
					ResizeCol(cached_data.resizing_rc,
					          new_position - cached_data.orig_position);
				}
			}
		}
		else if(drag_selecting && multiselect) {
			const auto& map = CellMap();
			int target = map.GetRowIndexAt(p.y);
			int first = IsFixedRowWantCursor() ? 0 : GetIndexOfFirstNonfixedRow();
			int last = IsFixedRowWantCursor() ? GetCount() - 1 : GetIndexOfLastNonfixedRow();
			if(target < 0 || !IsSelectableRow(target)) {
				if(p.y < map.row.dimA && currow > first) {
					for(int r = currow - 1; r >= first; --r)
						if(IsSelectableRow(r)) { target = r; break; }
				}
				else if(p.y >= map.row.dimA + map.row.dimE && currow >= 0 && currow < last) {
					for(int r = currow + 1; r <= last; ++r)
						if(IsSelectableRow(r)) { target = r; break; }
				}
			}
			if(IsSelectableRow(target) && target != currow) {
				drag_moved = true;
				currow = target;
				ScrollInto(currow);
				ApplyDragRange(currow);
				Refresh();
				if(WhenCursor)
					WhenCursor();
				if(WhenSelection)
					WhenSelection();
			}
		}
	}
	else if(WhenMouseMove) {
		WhenMouseMove(p, flags);
	}
}

Image GridEz::CursorImage(Point p, dword)
{
	if(!HasCapture()) {
		if(treecol >= 0 && IsTreeButton(GridToCell(p))) {
			cached_data.resizing_rc = -1;
			return Image::Hand();
		}
		const auto& map = CellMap();
		int col = colcanresize ? map.AtRightBoundOfColumn(p.x) : -1;
		if(col != -1) {
			int target = IsFixedRightCol(col) && col < GetColCount() - 1 ? col + 1 : col;
			col = IsColResizable(target) ? target : -1;
		}
		if(col != -1) {
			cached_data.resizing_rc = col;
			cached_data.is_row = false;
		}
		else if(int row = rowcanresize ? map.AtBottomBoundOfRow(p.y) : -1;
		        row != -1 && IsRowResizable(row)) {
			cached_data.resizing_rc = row;
			cached_data.is_row = true;
		}
		else [[likely]]
			cached_data.resizing_rc = -1;
	}
	return cached_data.resizing_rc == -1 ? Image::Arrow()
	       : cached_data.is_row          ? Image::SizeVert()
	                                     : Image::SizeHorz();
}

void GridEz::GridToCell(Point p, GridEz::CellPoint& cp)
{
	const auto& map = CellMap();
	cp.row = map.GetRowIndexAt(p.y);
	cp.col = map.GetColumnIndexAt(p.x);

	if(cp.row != -1 && cp.col != -1) {
		cp.point.x = map.col.GridToFullPicture(p.x) - map.Left(cp.col);
		cp.point.y = map.row.GridToFullPicture(p.y) - map.Top(cp.row);
	}

	else
		cp.point = Null;

//	return cp;
}

bool GridEz::Key(dword key, int flags)
{
	if(IsEditing()) {
		if(key == Upp::K_ENTER) {
			if(enterliketab)
				MoveEdit(1);
			else
				AcceptEdit();
			return true;
		}
		if(key == Upp::K_ESCAPE) {
			CancelEdit();
			return true;
		}
		if(key == Upp::K_TAB || key == Upp::K_SHIFT_TAB) {
			MoveEdit(key == Upp::K_TAB ? 1 : -1);
			return true;
		}
		if(key == K_UP || key == K_DOWN) {
			int col = editcol;
			int old_row = editrow;
			if(AcceptEdit()) {
				int dir = key == K_DOWN ? 1 : -1;
				MoveRow(dir);
				if(dir > 0 && currow == old_row && WhenAppendRow) {
					int before = GetCount();
					WhenAppendRow();
					if(GetCount() > before)
						MoveRow(1);
				}
				if(multiselect)
					UpdateSelectionAfterMove(old_row, 0);
				if(oneclickedit && currow >= 0 && col >= 0)
					StartEdit(currow, col);
			}
			return true;
		}
		return Ctrl::Key(key, flags);
	}

	if(key == Upp::K_F2 || key == Upp::K_ENTER) {
		if(currow >= 0) {
			if(curcol >= 0 && StartEdit(currow, curcol))
				return true;
			if(curcol < 0)
				for(int c = 0; c < GetColCount(); ++c)
					if(StartEdit(currow, c))
						return true;
		}
	}

	if(IsTreeRow(currow)) {
		if(key == Upp::K_SPACE && HasChildren(currow)) {
			Toggle(currow);
			return true;
		}
		if(curcol < 0 || curcol == treecol) {
			if(key == K_LEFT) {
				if(IsOpen(currow))
					Close(currow);
				else if(int parent = GetParentRow(currow); parent >= 0) {
					SetCursor(parent).ScrollInto(parent);
					if(WhenCursor)
						WhenCursor();
				}
				return true;
			}
			if(key == K_RIGHT) {
				if(IsOpen(currow))
					return NextRow();
				Open(currow);
				return true;
			}
		}
	}

	if(multiselect && key == Upp::K_CTRL_A) {
		SelectAll(true);
		return true;
	}

	if(multiselect && IsSelectableRow(currow) &&
	   (key == Upp::K_CTRL_SPACE ||
	    (key == Upp::K_SPACE && !IsTreeRow(currow) && (curcol < 0 || !cols[curcol].Edit())))) {
		Select(currow, !IsSelected(currow));
		return true;
	}

	if(currow >= 0 && curcol >= 0 &&
	   ((key >= ' ' && key < Upp::K_CHAR_LIM) || key == Upp::K_SHIFT_SPACE ||
	    key == Upp::K_BACKSPACE)) {
		if(StartEdit(currow, curcol)) {
			if(editctrl)
				editctrl->Key(key, flags);
			return true;
		}
	}

	if(!(key & Upp::K_ALT)) {
		dword mods = key & (Upp::K_SHIFT | Upp::K_CTRL);
		dword base = key & ~(Upp::K_SHIFT | Upp::K_CTRL);
		if(!mods || multiselect) {
			int old_row = currow;
			bool handled = false;
			switch(base) {
			case K_DOWN:       handled = NextRow(); break;
			case K_UP:         handled = PrevRow(); break;
			case K_PAGEUP:     handled = PageUp(); break;
			case K_PAGEDOWN:   handled = PageDown(); break;
			case Upp::K_HOME:  handled = MoveEdge(-1); break;
			case Upp::K_END:   handled = MoveEdge(1); break;
			default: break;
			}
			if(handled) {
				if(multiselect)
					UpdateSelectionAfterMove(old_row, mods);
				return true;
			}
		}
	}

	switch(key) {

	case K_LEFT:
		return PrevColumn();

	case K_RIGHT:
		return NextColumn();
	}

	return Ctrl::Key(key, flags);
}

static bool NextRC(int rc_cnt, int fixedTop, int fixedBtm, int32& curRow, bool fixedWantCursor)
{
	bool set = false;
	int fixed = fixedTop + fixedBtm;

	if(curRow < 0) {
		if(!fixedWantCursor) {
			if(rc_cnt > fixed) {
				curRow = fixedTop;
				set = true;
			}
		}

		else if(rc_cnt > 0) {
			curRow = 0;
			set = true;
		}
	}

	else {
		if((!fixedWantCursor && curRow < rc_cnt - fixedBtm - 1) ||
		   (fixedWantCursor && curRow < rc_cnt - 1)) {
			++curRow;
			set = true;
		}
	}

	return set;
}

static bool PrevRC(int rc_cnt, int fixedTop, int fixedBtm, int32& curRow, bool fixedWantCursor)
{
	bool set = false;
	int fixed = fixedTop + fixedBtm;

	if(curRow < 0) {
		if(!fixedWantCursor) {
			if(rc_cnt > fixed) {
				curRow = rc_cnt - fixedBtm - 1;
				set = true;
			}
		}

		else if(rc_cnt > 0) {
			curRow = rc_cnt - 1;
			set = true;
		}
	}

	else {
		if((!fixedWantCursor && curRow > fixedTop) || (fixedWantCursor && curRow > 0)) {
			--curRow;
			set = true;
		}
	}

	return set;
}

bool GridEz::MoveRow(int direction)
{
	const auto& axis = CellMap().row;
	auto step = direction > 0 ? NextRC : PrevRC;
	int32 row = currow;
	while(step(GetCount(), fixedtoprows, fixedbtmrows, row, IsFixedRowWantCursor())) {
		if(axis.width(row) > 0) {
			currow = row;
			scrolly.Set(axis.MakeVisible(currow));
			Refresh();
			if(WhenCursor)
				WhenCursor();
			return true;
		}
	}

	BeepError();
	return true; // Keep arrow navigation inside the grid.
}

bool GridEz::NextColumn()
{
	int32 col = curcol;

	if(NextRC(GetColCount(), GetFixedLeftColCount(), GetFixedRightColCount(), col,
	          IsFixedColWantCursor())) {
		curcol = (int16)col;
		scrollx.Set(CellMap().col.MakeVisible(col));
		Refresh();
		return true;
	}

	return false;
}

bool GridEz::PrevColumn()
{
	int32 col = curcol;

	if(PrevRC(GetColCount(), GetFixedLeftColCount(), GetFixedRightColCount(), col,
	          IsFixedColWantCursor())) {
		curcol = (int16)col;
		scrollx.Set(CellMap().col.MakeVisible(col));
		Refresh();
		return true;
	}

	return false;
}

bool GridEz::MovePage(int direction)
{
	const auto& axis = CellMap().row;
	if(axis.dimE <= 0)
		return false;

	int old_currow = currow;
	if(currow < 0)
		currow = axis.IndexOf(axis.dimA + (direction > 0 ? 0 : axis.dimE - 1));

	auto edge = [&](int row) { return direction > 0 ? axis.end(row) : axis.start(row); };
	int origin = edge(currow);
	for(int i = currow + direction; i >= fixedtoprows && i < GetCount() - fixedbtmrows;
	    i += direction) {
		if(axis.width(i) == 0)
			continue;
		if(direction * (edge(i) - origin) > axis.dimE)
			break;
		currow = i;
	}
	scrolly.Set(axis.scroll + edge(currow) - origin);
	Refresh();
	if(currow != old_currow && WhenCursor)
		WhenCursor();
	return true;
}

bool GridEz::MoveEdge(int direction)
{
	const auto& axis = CellMap().row;
	int first = IsFixedRowWantCursor() ? 0 : fixedtoprows;
	int last = IsFixedRowWantCursor() ? GetCount() - 1 : GetCount() - fixedbtmrows - 1;
	if(first > last)
		return true;

	int target = -1;
	if(direction < 0) {
		for(int r = first; r <= last; ++r)
			if(axis.width(r) > 0) { target = r; break; }
	}
	else {
		for(int r = last; r >= first; --r)
			if(axis.width(r) > 0) { target = r; break; }
	}
	if(target >= 0 && target != currow) {
		currow = target;
		scrolly.Set(axis.MakeVisible(currow));
		Refresh();
		if(WhenCursor)
			WhenCursor();
	}
	return true;
}

void GridEz::Copy()
{
	String s;

	for(int i = GetFixedRowCount(); i < GetRowCount() - GetFixedBottomRowCount(); ++i) {
		if(i != 0)
			s << '\n';

		Row& r = (*this)[i];

		if(r.IsEmpty())
			continue;

		for(int j = 0; j < GetColCount(); ++j) {
			if(j != 0)
				s << '\t';

			s << r.GetText(j);
		}
	}

	WriteClipboardText(s);
}

void GridEz::DoColWidthNSbs(Size& sz)
{
	int tcx = 0, tcy = 0, total_weight = 0;
	bool fw = IsFitColumns();
	bool ahs = autohidesbs;

	if(ahs) {
		sz.cx += scrolly.GetSize().cx; // add back dimensions possibly taken by scrollbars
		sz.cy += scrollx.GetSize().cy;
	}

	for(const auto& col : cols) // sum up total width and total weight
	{
		if(!col.IsHidden()) {
			tcx += ColWidth(col);
			if(fw)
				total_weight += col.ScaleWeight();
		}
	}

	if(ahs) {
		tcy = cached_data.map.TotalHeight();
		DoAutoShowHideSbs(sz, tcx, tcy, fw);
	}

	for(int delta = sz.cx - tcx; auto& col : cols) {
		if(!fw || total_weight == 0)
			col.SetWidthInternal(ColWidth(col));
		else {
			auto w = ColWidth(col) + static_cast<int>(static_cast<double>(col.ScaleWeight()) /
			                                          total_weight * delta);
			if(w < 0)
				w = 0;
			col.SetWidthInternal(w);
		}
	}
	cached_data.map.col.total_weight = total_weight;
	// cached_data.width_changed = false;
	// cached_data.height_changed = false;
}

void GridEz::DoAutoShowHideSbs(Size& sz, int tcx, int tcy, bool fitwidth)
{
	bool showscrlx = false, showscrly = false;

	const int barsize = ScrollBarSize(); // scrollx.GetStyle().barsize;

	if(fitwidth) {
		if(tcy > sz.cy)
			showscrly = true;
	}
	else if(tcx > sz.cx && tcy <= sz.cy - barsize)
		showscrlx = true;
	else if(tcy > sz.cy && tcx <= sz.cx - barsize)
		showscrly = true;
	else if(tcx > sz.cx || tcy > sz.cy)
		showscrlx = showscrly = true;

	if(showscrlx)
		sz.cy -= barsize;

	if(showscrly)
		sz.cx -= barsize;

	scrollx.Show(showscrlx);
	scrolly.Show(showscrly);
}

void GridEz::ResizeRow(int index, int new_height)
{
	int h = GetRowHeight(index);

	if(new_height < 0)
		new_height = 0;

	if(index >= rows.GetCount() || index < 0 || new_height == h)
		return;

	if(!fitrows) {
		rows[index].Height(new_height);
	}
	else {
	}
	cached_data.y_dimension_recalculate = true;
	Refresh();
}

void GridEz::ResizeCol(int index, int change_in_new_width)
{
	int new_width = cached_data.orig_dimension + change_in_new_width;
	if(new_width < 0)
		new_width = 0;
	int h = GetColFullWidth(index);

	if(index >= cols.GetCount() || index < 0 || h == new_width)
		return;

	bool needrefresh = false;
	if(!fitcolumns || index != cols.GetCount() - 1) {
		cols[index].Width(new_width);

		needrefresh = true;
	}

	if(fitcolumns &&
	   index != cols.GetCount() - 1) // the very last column cannot be adjusted this way
	{
		int old_fullwidth = cached_data.orig_dimension;
		if(new_width < 0)
			new_width = 0;
		int delta = change_in_new_width;

		int total_weight = 0; // total weight of scaleweight of columns following this column;
		int total_width = 0;  // total naturalwidth of columns following this column
		int accum_weight = 0; // increase when each affected column is process;
		int accum_delta = 0;  //
		for(int i = index + 1; i < cols.GetCount(); ++i) {
			if(int sw = cols[i].ScaleWeight(); sw != 0) {
				total_weight += sw;
				total_width += GetColFullWidth(i);
			}
		}

		if(total_weight == 0) // none of following columns allows resizing
		{
			// change_in_new_width = 0;
			// request to change size vetoed
			return;
		}
		else if(delta > total_width) {
			delta = total_width; // maximum allowed
		}

		cols[index].FullWidth(old_fullwidth + delta);
		for(int i = index + 1; i < cols.GetCount(); ++i) {
			accum_weight += cols[i].ScaleWeight();
			int this_delta = delta * accum_weight / total_weight - accum_delta;
			new_width = cached_data.orig_dimensions[i - index - 1] - this_delta;
			if(new_width < 0) {
				this_delta -= new_width;
				new_width = 0;
			}
			cols[i].FullWidth(new_width);
			accum_delta += this_delta;
		}
		needrefresh = true;
	}
	if(needrefresh) {
		cached_data.x_dimension_recalculate = true;
		Refresh();
	}
}

END_NAMESPACE
