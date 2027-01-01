#include "../CtrlLibExt.h"

namespace lz {

void GridEz::MouseWheel(Point, int zdelta, dword)
{
	scrolly.Wheel(zdelta);
}

void GridEz::LeftDown(Point p, dword flags)
{
	auto cp = GridToCell(p);
	sort_press_col = -1;
	sort_press_ctrl = false;
	if(IsEditing() && (cp.row != editrow || cp.col != editcol)) {
		if(!AcceptEdit())
			return;
	}
	if(IsTreeButton(cp)) {
		if(IsWantFocus())
			SetFocus();
		curcol = static_cast<int16>(treecol);
		SetCursor(cp.row).Toggle(cp.row);
		return;
	}

	bool resizing = (cached_data.resizing_rc != -1);
	if(!resizing && IsSortableHeaderCell(cp.row, cp.col)) {
		if(IsWantFocus())
			SetFocus();
		sort_press_col = static_cast<int16>(cp.col);
		sort_press_ctrl = (flags & Upp::K_CTRL) != 0;
		if(WhenLeftClick)
			WhenLeftClick(p, flags);
		return;
	}
	if(resizing) {
		SetCapture();
		if(cached_data.is_row) {
			cached_data.orig_position = p.y;
			cached_data.orig_dimension = static_cast<unsigned short>(GetRowHeight(cached_data.resizing_rc));
		}
		else {
			cached_data.orig_position = p.x;
			cached_data.orig_dimension = static_cast<unsigned short>(GetColFullWidth(cached_data.resizing_rc));
			if(IsFitColumns()) {
				cached_data.orig_dimensions.SetCount(GetColCount() - cached_data.resizing_rc - 1);
				for(int i = cached_data.resizing_rc + 1, j = 0; i < GetColCount(); ++i, ++j)
					cached_data.orig_dimensions[j] = static_cast<short>(GetColFullWidth(i));
			}
		}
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
		curcol = static_cast<int16>(cp.col);
		Refresh();
	}

	if(IsWantFocus())
		SetFocus();

	bool ctrl = (flags & Upp::K_CTRL) != 0;
	bool shift = (flags & Upp::K_SHIFT) != 0;
	bool sel_changed = false;

	if(multiselect && !resizing && IsSelectableRow(cp.row)) {
		drag_start_row = cp.row;
		drag_start_col = static_cast<int16>(cp.col);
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

	if(WhenLeftClick)
		WhenLeftClick(p, flags);
}

void GridEz::LeftUp(Point p, dword flags)
{
	if(sort_press_col >= 0) {
		int col = sort_press_col;
		bool multi = sort_press_ctrl || ((flags & Upp::K_CTRL) != 0);
		sort_press_col = -1;
		sort_press_ctrl = false;
		auto cp = GridToCell(p);
		if(cp.col == col && IsSortableHeaderCell(cp.row, cp.col))
			ToggleSortColumn(col, multi);
		if(HasCapture())
			ReleaseCapture();
		return;
	}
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
	sort_press_col = -1;
	sort_press_ctrl = false;
	drag_selecting = false;
	drag_moved = false;
	drag_base_selection.Clear();
	Ctrl::CancelMode();
}

void GridEz::LeftDouble(Point p, dword flags)
{
	auto cp = GridToCell(p);
	if(cached_data.resizing_rc == -1 && IsSortableHeaderCell(cp.row, cp.col)) {
		if(IsEditing() && (cp.row != editrow || cp.col != editcol) && !AcceptEdit())
			return;
		sort_press_col = static_cast<int16>(cp.col);
		sort_press_ctrl = (flags & Upp::K_CTRL) != 0;
		return;
	}
	if(multiselect && (flags & (Upp::K_CTRL | Upp::K_SHIFT)))
		return;
	if(cp.col == treecol && HasChildren(cp.row)) {
		if(IsTreeButton(cp))
			return;
		if(StartEdit(cp.row, cp.col))
			return;
		Toggle(cp.row);
		return;
	}
	if(StartEdit(cp.row, cp.col))
		return;
	if(WhenLeftDouble)
		WhenLeftDouble(p, flags);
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

void GridEz::MouseMove(Point p, dword flags)
{
	if(HasCapture()) {
		if(cached_data.resizing_rc != -1) {
			if(cached_data.is_row) {
				int new_position = p.y;
				if(IsFixedBtmRow(cached_data.resizing_rc)) {
					ResizeRow(cached_data.resizing_rc,
					          cached_data.orig_dimension - cached_data.orig_position + new_position);
				}
				else {
					ResizeRow(cached_data.resizing_rc,
					          cached_data.orig_dimension + new_position - cached_data.orig_position);
				}
			}
			else {
				int new_position = p.x;
				if(IsFixedRightCol(cached_data.resizing_rc))
					ResizeCol(cached_data.resizing_rc, cached_data.orig_position - new_position);
				else
					ResizeCol(cached_data.resizing_rc, new_position - cached_data.orig_position);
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
		else [[likely]] {
			cached_data.resizing_rc = -1;
			auto cp = GridToCell(p);
			if(IsSortableHeaderCell(cp.row, cp.col))
				return Image::Hand();
		}
	}
	return cached_data.resizing_rc == -1 ? Image::Arrow()
	       : cached_data.is_row          ? Image::SizeVert()
	                                     : Image::SizeHorz();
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
			case K_DOWN:      handled = NextRow(); break;
			case K_UP:        handled = PrevRow(); break;
			case K_PAGEUP:    handled = PageUp(); break;
			case K_PAGEDOWN:  handled = PageDown(); break;
			case Upp::K_HOME: handled = MoveEdge(-1); break;
			case Upp::K_END:  handled = MoveEdge(1); break;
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
	case K_LEFT:  return PrevColumn();
	case K_RIGHT: return NextColumn();
	default: break;
	}

	return Ctrl::Key(key, flags);
}

static bool NextRC(int rc_cnt, int fixedTop, int fixedBtm, int32& curRow, bool fixedWantCursor)
{
	int fixed = fixedTop + fixedBtm;
	if(curRow < 0) {
		if(!fixedWantCursor) {
			if(rc_cnt > fixed) { curRow = fixedTop; return true; }
		}
		else if(rc_cnt > 0) {
			curRow = 0; return true;
		}
	}
	else if((!fixedWantCursor && curRow < rc_cnt - fixedBtm - 1) ||
	        (fixedWantCursor && curRow < rc_cnt - 1)) {
		++curRow;
		return true;
	}
	return false;
}

static bool PrevRC(int rc_cnt, int fixedTop, int fixedBtm, int32& curRow, bool fixedWantCursor)
{
	int fixed = fixedTop + fixedBtm;
	if(curRow < 0) {
		if(!fixedWantCursor) {
			if(rc_cnt > fixed) { curRow = rc_cnt - fixedBtm - 1; return true; }
		}
		else if(rc_cnt > 0) {
			curRow = rc_cnt - 1; return true;
		}
	}
	else if((!fixedWantCursor && curRow > fixedTop) || (fixedWantCursor && curRow > 0)) {
		--curRow;
		return true;
	}
	return false;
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
	return true;
}

bool GridEz::NextColumn()
{
	int32 col = curcol;
	if(NextRC(GetColCount(), GetFixedLeftColCount(), GetFixedRightColCount(), col,
	          IsFixedColWantCursor())) {
		curcol = static_cast<int16>(col);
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
		curcol = static_cast<int16>(col);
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
	if(currow < 0 || currow >= GetCount())
		return true;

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

} // namespace lz
