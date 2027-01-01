#include "../CtrlLibExt.h"

namespace lz {

GridEz::GridEz()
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

GridEz& GridEz::SetRowCount(int n)
{
	if(n != GetRowCount() && n >= fixedtoprows + fixedbtmrows) {
		if(IsEditing() && editrow >= n)
			CancelEdit();
		if(n < GetRowCount())
			joinedCells.RemoveRows(n, GetRowCount() - n);
		rows.SetCount(n);
		SyncOrderTokens();
		if(currow >= n)
			currow = -1;
		if(multiselect && !selected_rows.IsEmpty()) {
			Upp::Index<int> kept;
			for(int i = 0; i < selected_rows.GetCount(); ++i)
				if(selected_rows[i] < n)
					kept.Add(selected_rows[i]);
			selected_rows = std::move(kept);
			if(select_anchor >= n)
				select_anchor = -1;
		}
		InvalidateLayout();
		Refresh();
	}
	return *this;
}

GridEz& GridEz::SetColCount(int n)
{
	if(n != GetColCount() && n >= fixedleftcols + fixedrightcols) {
		if(IsEditing() && editcol >= n)
			CancelEdit();
		cols.SetCount(n);
		if(curcol >= n)
			curcol = -1;
		for(int i = sort_keys.GetCount() - 1; i >= 0; --i)
			if(sort_keys[i].col >= n)
				sort_keys.Remove(i);
		if(sort_press_col >= n) {
			sort_press_col = -1;
			sort_press_ctrl = false;
		}
		InvalidateLayout();
		Refresh();
	}
	return *this;
}

GridEz& GridEz::SetFixedLeftColCount(int n)
{
	ASSERT(n >= 0);
	if(n != fixedleftcols) {
		fixedleftcols = static_cast<uint8>(n);
		InvalidateLayout();
		Refresh();
	}
	return *this;
}

GridEz& GridEz::SetFixedRightColCount(int n)
{
	ASSERT(n >= 0);
	if(n != fixedrightcols) {
		fixedrightcols = static_cast<uint8>(n);
		InvalidateLayout();
		Refresh();
	}
	return *this;
}

GridEz& GridEz::SetFixedTopRowCount(int n)
{
	ASSERT(n >= 0);
	if(n != fixedtoprows) {
		fixedtoprows = static_cast<uint8>(n);
		InvalidateLayout();
		Refresh();
	}
	return *this;
}

GridEz& GridEz::SetFixedBottomRowCount(int n)
{
	ASSERT(n >= 0);
	if(n != fixedbtmrows) {
		fixedbtmrows = static_cast<uint8>(n);
		InvalidateLayout();
		Refresh();
	}
	return *this;
}

GridEz::Column& GridEz::AddColumn(int width, int dataid)
{
	Column& c = cols.Add();
	c.DataColumn(dataid);
	c.Width(width);
	InvalidateLayout();
	return c;
}

GridEz::Column& GridEz::AddColumn(String name, int width, int dataid)
{
	Column& c = cols.Add();
	c.DataColumn(dataid);
	c.Width(width);

	if(GetFixedTopRowCount() < 1)
		SetFixedTopRowCount(1);

	if(GetRowCount() == 0)
		AddRow(name).GetRowFormat().Bold(tribool::True);
	else
		rows[0].At(cols.GetCount() - 1) = name;

	InvalidateLayout();
	return c;
}

GridEz::Column& GridEz::AddColumn(StrLiteral name, int width, int dataid)
{
	Column& c = cols.Add();
	c.DataColumn(dataid);
	c.Width(width);

	if(GetFixedTopRowCount() < 1)
		SetFixedTopRowCount(1);

	if(GetRowCount() == 0)
		AddRow(name).GetRowFormat().Bold(tribool::True);
	else
		rows[0].At(cols.GetCount() - 1) = name;

	InvalidateLayout();
	return c;
}

GridEz::Row& GridEz::AddExternalRow(uint64 rowdataid, int height)
{
	ASSERT(height >= DEFAULT_ROW_HEIGHT);
	ASSERT(rowdataid != uint64(-1));
	Row& r = rows.Add().StoreDataIDAndHeight(rowdataid, height);
	AppendOrderToken();
	InvalidateLayout();
	return r;
}

GridEz::Row& GridEz::InsertRow(int index, int height)
{
	ASSERT(height >= DEFAULT_ROW_HEIGHT);
	Row* p = index >= GetCount() ? &rows.At(index) : &rows.Insert(index);
	InsertOrderToken(index);
	if(index < GetCount() - 1) {
		if(currow >= index)
			++currow;
		if(IsEditing() && editrow >= index)
			++editrow;
		ShiftSelectionOnInsert(index);
	}
	if(height != DEFAULT_ROW_HEIGHT)
		p->Height(height);
	InvalidateLayout();
	return *p;
}

GridEz::Row& GridEz::InsertExternalRow(int index, uint64 rowid, int height)
{
	ASSERT(height >= DEFAULT_ROW_HEIGHT);
	ASSERT(rowid != uint64(-1));
	Row* p = index >= GetCount() ? &rows.At(index) : &rows.Insert(index);
	InsertOrderToken(index);
	if(index < GetCount() - 1) {
		if(currow >= index)
			++currow;
		if(IsEditing() && editrow >= index)
			++editrow;
		ShiftSelectionOnInsert(index);
	}
	InvalidateLayout();
	return p->StoreDataIDAndHeight(rowid, height);
}

GridEz& GridEz::JoinCells(int startcol, int startrow, int countcol, int countrow)
{
	joinedCells.Add(startcol, startrow, startcol + countcol, startrow + countrow);
	cached_data.joined_cell_changed = true;
	return *this;
}

GridEz& GridEz::UnjoinCells(int col, int row)
{
	joinedCells.RemoveRegionContainsCell(col, row);
	cached_data.joined_cell_changed = true;
	return *this;
}

Value GridEz::Get0(int row, int col) const
{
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
	case DT_NODATA:
		return Null;
	default:
		return r.GetData(col);
	}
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
	row_order_tokens.Clear();
	next_order_token = 0;
	sort_press_col = -1;
	sort_press_ctrl = false;
	joinedCells.Clear();
	scrollx.Set(0);
	scrolly.Set(0);
	scrolly.SetTotal(0);
	scrollx.SetTotal(0);
	if(columns) {
		cols.Clear();
		sort_keys.Clear();
	}
	InvalidateLayout();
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
	row_order_tokens.Clear();
	next_order_token = 0;
	sort_press_col = -1;
	sort_press_ctrl = false;
	if(GetCount() > GetFixedRowCount()) {
		int n = GetCount() - GetFixedRowCount();
		joinedCells.RemoveRows(fixedtoprows, n);
		rows.Remove(fixedtoprows, n);
	}
	InvalidateLayout();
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

void GridEz::Copy()
{
	String s;
	const int startRow = GetFixedTopRowCount();
	const int endRow = GetRowCount() - GetFixedBottomRowCount();
	for(int i = startRow; i < endRow; ++i) {
		if(i != startRow)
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

} // namespace lz
