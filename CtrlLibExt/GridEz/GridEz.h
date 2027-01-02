#pragma once

BEGIN_NAMESPACE_LZ

#include "bits/CellFormat.h"
#include "bits/GridCell.h"
#include "bits/UseCellFormatMethod.h"

class GridEz : public Ctrl, public CellFormatMixin {
public:
	void  LeftDown(Point p, dword) override;
	void  LeftUp(Point p, dword) override;
	void  LeftDouble(Point p, dword) override;
	void  RightDown(Point p, dword flags) override;
	void  MouseMove(Point p, dword) override;
	void  CancelMode() override;
	Image CursorImage(Point p, dword) override;
	void  MouseWheel(Point p, int zdelta, dword keyflags) override;

	void Paint(Draw& w) override;
	void State(int reason) override;
	bool Key(dword key, int) override;

public:
	static constexpr int DT_NODATA = 0, DT_EXTERNAL = 1, DT_LOCAL = 2;

	enum SortOrder : uint8 {
		SORT_NONE = 0,
		SORT_ASC  = 1,
		SORT_DESC = 2,
	};

	struct SortKey : Moveable<SortKey> {
		int       col = -1;
		SortOrder order = SORT_NONE;

		SortKey() = default;
		SortKey(int col, SortOrder order) : col(col), order(order) {}

		bool IsAscending() const  { return order == SORT_ASC; }
		bool IsDescending() const { return order == SORT_DESC; }
		bool operator==(const SortKey& rhs) const { return col == rhs.col && order == rhs.order; }
	};

	using ValueCompare = Upp::Function<int(const Value& a, const Value& b)>;

#include "bits/Column.h"
#include "bits/Row.h"
#include "bits/JoinedCellManager.h"
#include "bits/ClientAreaManager.h"
#include "bits/CachedData.h"

	struct CellPoint {
		int   row, col;
		Point point;
	};
	struct CellPointWithCtrl : public CellPoint {
		Ctrl* ctrl;
	};

public:
	using Self = GridEz;

	GridEz();
	~GridEz() override;

	Column& AddColumn(int width = DEFAULT_COL_WIDTH, int dataColumnId = -1);
	Column& AddColumn(String name, int width = DEFAULT_COL_WIDTH, int dataColumnId = -1);
	Column& AddColumn(StrLiteral name, int width = DEFAULT_COL_WIDTH, int dataColumnId = -1);
	Row&    InsertRow(int index, int height = DEFAULT_ROW_HEIGHT);

	template <typename... Types>
	Row& AddHeightedRow(int height, Types&&... args);

	template <typename... Types>
	Row& AddRow(Types&&... args)
	{
		return AddHeightedRow(DEFAULT_ROW_HEIGHT, std::forward<Types>(args)...);
	}

	template <typename... Types>
	Row& InsertHeightedRow(int index, int height, Types&&... args);

	template <typename... Types>
	Row& InsertRow(int index, Types&&... args)
	{
		return InsertHeightedRow(index, DEFAULT_ROW_HEIGHT, std::forward<Types>(args)...);
	}

	Row& AddExternalRow(uint64 rowid, int height = DEFAULT_ROW_HEIGHT);
	Row& InsertExternalRow(int index, uint64 rowid, int height = DEFAULT_ROW_HEIGHT);

	template <typename... Types>
	Row& AddNonfixedRow(Types&&... args)
	{
		return InsertRow(GetCount() - GetFixedBottomRowCount(), std::forward<Types>(args)...);
	}

	template <typename... Types>
	Row& AddHeightedNonfixedRow(int height, Types&&... args)
	{
		return InsertHeightedRow(GetCount() - GetFixedBottomRowCount(), height,
		                         std::forward<Types>(args)...);
	}

	bool IsColResizable(int col_index) const
	{
		return colcanresize && col_index >= 0 && col_index < cols.GetCount() &&
		       cols[col_index].IsResizable();
	}
	GridEz& SetColResizable(int col_index, bool b = true)
	{
		cols[col_index].SetResizable(b);
		return *this;
	}
	bool IsRowResizable(int row_index) const
	{
		return rowcanresize && row_index >= 0 && row_index < rows.GetCount() &&
		       rows[row_index].IsResizable();
	}
	GridEz& SetRowResizable(int row_index, bool b = true)
	{
		rows[row_index].SetResizable(b);
		return *this;
	}

	GridEz& ResizingCols(bool b = true) { colcanresize = b; return *this; }
	GridEz& NoResizingCols() { return ResizingCols(false); }
	bool    IsResizingCols() const { return colcanresize; }

	GridEz& ResizingRows(bool b = true) { rowcanresize = b; return *this; }
	GridEz& NoResizingRows() { return ResizingRows(false); }
	bool    IsResizingRows() const { return rowcanresize; }

	GridEz&                Sorting(bool b = true);
	GridEz&                NoSorting() { return Sorting(false); }
	bool                   IsSorting() const { return allsorting; }
	GridEz&                MultiSort(bool b = true) { multisort = b; return *this; }
	GridEz&                NoMultiSort() { return MultiSort(false); }
	bool                   IsMultiSort() const { return multisort; }
	bool                   IsColSortable(int col_index) const;
	GridEz&                SetColSortable(int col_index, bool b = true);
	GridEz&                SetSortHeaderRow(int row) { sort_header_row = static_cast<int16>(row); Refresh(); return *this; }
	int                    GetSortHeaderRow() const;
	GridEz&                SetSortColumn(int col, SortOrder order = SORT_ASC, bool append = false);
	GridEz&                SetSortColumn(int col, bool descending, bool append = false) { return SetSortColumn(col, descending ? SORT_DESC : SORT_ASC, append); }
	GridEz&                ToggleSortColumn(int col, bool multi = false);
	GridEz&                SetSortColumns(const Vector<SortKey>& keys);
	GridEz&                ClearSort(bool restore_original = true);
	GridEz&                DoSort();
	const Vector<SortKey>& GetSortColumns() const { return sort_keys; }
	int                    GetSortColumn() const { return sort_keys.IsEmpty() ? -1 : sort_keys[0].col; }
	bool                   IsSortDescending() const { return !sort_keys.IsEmpty() && sort_keys[0].order == SORT_DESC; }
	SortOrder              GetColumnSortOrder(int col) const;
	int                    GetColumnSortPriority(int col) const;
	bool                   IsSorted() const { return !sort_keys.IsEmpty(); }

	GridEz& Remove(int row_index);
	GridEz& Clear(bool columns = true);
	GridEz& ClearNonfixedRows();

	GridEz& Set(int row, int col);

	template <typename T>
	GridEz& Set(int row, int col, T value);

	Value Get0(int row, int col) const;
	Value Get(int col) const { return Get0(currow, col); }

	GridEz& SetRowCount(int n);
	GridEz& SetColCount(int n);
	GridEz& SetFixedLeftColCount(int n);
	GridEz& SetFixedRightColCount(int n);
	GridEz& SetFixedTopRowCount(int n);
	GridEz& SetFixedBottomRowCount(int n);
	GridEz& JoinCells(int startcol, int startrow, int countcol, int countrow);
	GridEz& UnjoinCells(int col, int row);

	// Tree grid API (rows stored in preorder; fixed rows stay outside the tree).
	GridEz& TreeColumn(int col = 0);
	int     GetTreeColumn() const { return treecol; }
	bool    HasChildren(int row) const;
	int     GetParentRow(int row) const;
	using Ctrl::IsOpen;
	using Ctrl::Close;
	bool    IsOpen(int row) const;
	GridEz& Open(int row, bool open = true);
	GridEz& Close(int row) { return Open(row, false); }
	GridEz& Toggle(int row) { return Open(row, !IsOpen(row)); }

	bool  StartEdit(int row, int col);
	bool  AcceptEdit();
	void  CancelEdit();
	bool  IsEditing() const { return editrow >= 0 && editcol >= 0 && static_cast<Ctrl*>(editctrl) != nullptr; }
	int   GetEditRow() const { return editrow; }
	int   GetEditCol() const { return editcol; }
	Ctrl* GetEditCtrl() const { return editctrl; }

	GridEz& OneClickEdit(bool b = true) { oneclickedit = b; return *this; }
	bool    IsOneClickEdit() const { return oneclickedit; }

	GridEz& EnterLikeTab(bool b = true) { enterliketab = b; return *this; }
	bool    IsEnterLikeTab() const { return enterliketab; }

	GridEz& PaintAsFocused(bool b = true)
	{
		if(paint_as_focused != b) {
			paint_as_focused = b;
			Refresh();
		}
		return *this;
	}
	bool IsPaintAsFocused() const { return paint_as_focused; }

	GridEz&     AllowMultipleRowSelection(bool b = true);
	bool        IsMultipleRowSelectionAllowed() const { return multiselect; }
	bool        IsSelected(int row) const;
	GridEz&     Select(int row, bool sel = true);
	GridEz&     SelectRange(int from, int to, bool sel = true);
	GridEz&     SelectAll(bool sel = true);
	GridEz&     ClearSelection();
	int         GetSelectedCount() const;
	Vector<int> GetSelectedRows() const;

	GridEz& FitColumns(bool fit = true)
	{
		fitcolumns = fit;
		InvalidateLayout();
		return *this;
	}
	GridEz& NoFitColumns() { return FitColumns(false); }
	bool    IsFitColumns() const { return fitcolumns; }

	Self& HighlightCurRow(bool value = true) { highlightcurrow = value; return *this; }
	bool  IsHighlightCurRow() const { return highlightcurrow; }
	bool  HighligthCurRow() const { return highlightcurrow; } // compatibility alias

	GridEz& AutoHideSb(bool b = true)
	{
		autohidesbs = b;
		if(!b) {
			scrollx.Show();
			scrolly.Show();
		}
		InvalidateLayout();
		Refresh();
		return *this;
	}
	bool IsAutoHideSb() const { return autohidesbs; }

	GridEz& DefaultColWidth(int w)
	{
		ASSERT(w > 0);
		defaultcolwidth = static_cast<int16>(Upp::clamp(w, 1, 32767));
		InvalidateLayout();
		return *this;
	}

	GridEz& DefaultRowHeight(int h)
	{
		ASSERT(h > 0);
		defaultrowheight = static_cast<int16>(Upp::clamp(h, 1, 32767));
		InvalidateLayout();
		return *this;
	}

	GridEz& DefaultColWidthFromFont()
	{
		defaultcolwidth = static_cast<int16>(Upp::clamp(Font().GetAveWidth() * 20, 1, 32767));
		InvalidateLayout();
		return *this;
	}

	GridEz& DefaultRowHeightFromFont()
	{
		defaultrowheight = static_cast<int16>(Upp::clamp(int(Font().GetHeight() * 1.5), 1, 32767));
		InvalidateLayout();
		return *this;
	}

	Row& operator[](int i)
	{
		ASSERT(i >= 0 && i < GetRowCount());
		return rows[i];
	}

	const Row& operator[](int i) const
	{
		return const_cast<const Row&>(const_cast<GridEz&>(*this)[i]);
	}

	int GetRowCount() const { return rows.size(); }
	int GetCount() const    { return GetRowCount(); }
	int GetColCount() const { return cols.size(); }

	int GetRowHeight(int row_index) const
	{
		ASSERT(row_index >= 0 && row_index < rows.GetCount());
		return RowHeight(rows[row_index]);
	}

	int GetColWidth(int col_index) const
	{
		ASSERT(col_index >= 0 && col_index < cols.GetCount());
		if(cols[col_index].IsHidden())
			return 0;
		return cols[col_index].Width() == DEFAULT_COL_WIDTH ? defaultcolwidth
		                                                    : cols[col_index].Width();
	}

	int GetColFullWidth(int col_index) const
	{
		ASSERT(col_index >= 0 && col_index < cols.GetCount());
		return cols[col_index].FullWidth() == DEFAULT_COL_WIDTH ? defaultcolwidth
		                                                        : cols[col_index].FullWidth();
	}

	int GetIndexOfFirstNonfixedRow() const { return GetFixedTopRowCount(); }
	int GetIndexOfLastNonfixedRow() const  { return GetCount() - GetFixedBottomRowCount() - 1; }
	int GetNonfixedRowCount() const        { return GetRowCount() - GetFixedRowCount(); }

	bool    IsFixedRowWantCursor() const { return fixedrowwantcursor; }
	bool    IsFixedColWantCursor() const { return fixedcolwantcursor; }
	GridEz& FixedRowWantCursor(bool b = true) { fixedrowwantcursor = b; return *this; }
	GridEz& FixedColWantCursor(bool b = true) { fixedcolwantcursor = b; return *this; }

	bool IsFixedTopRow(int r) const     { ASSERT(r >= 0); return r < fixedtoprows; }
	bool IsFixedBtmRow(int r) const     { ASSERT(r >= 0); return r >= GetRowCount() - fixedbtmrows; }
	bool IsFixedLeftCol(int col) const  { ASSERT(col >= 0); return col < fixedleftcols; }
	bool IsFixedRightCol(int col) const { ASSERT(col >= 0); return col >= GetColCount() - fixedrightcols; }
	bool IsFixedRow(int r) const        { return IsFixedTopRow(r) || IsFixedBtmRow(r); }
	bool IsFixedCol(int c) const        { return IsFixedLeftCol(c) || IsFixedRightCol(c); }
	bool IsRowInA(int r) const          { return IsFixedTopRow(r); }
	bool IsRowInE(int r) const          { return !IsFixedTopRow(r) && !IsFixedBtmRow(r); }
	bool IsRowInI(int r) const          { return IsFixedBtmRow(r); }

	int GetFixedLeftColCount() const   { return fixedleftcols; }
	int GetFixedRightColCount() const  { return fixedrightcols; }
	int GetFixedTopRowCount() const    { return fixedtoprows; }
	int GetFixedBottomRowCount() const { return fixedbtmrows; }
	int GetFixedRowCount() const       { return fixedtoprows + fixedbtmrows; }

	void      GridToCell(Point p, CellPoint& cp);
	CellPoint GridToCell(Point p)
	{
		CellPoint q;
		GridToCell(p, q);
		return q;
	}

	CellPointWithCtrl GridPointToChildCtrl(Point p)
	{
		CellPointWithCtrl q;
		GridToCell(p, q);
		q.ctrl = q.row >= 0 && q.col >= 0 ? rows[q.row].GetCell(q.col).GetCtrl() : nullptr;
		return q;
	}

	int   GetColumnIndexAt(int x) const { return CellMap().GetColumnIndexAt(x); }
	int   GetRowIndexAt(int y) const    { return CellMap().GetRowIndexAt(y); }
	int   GridToFPx(int x) const        { return CellMap().col.GridToFullPicture(x); }
	int   GridToFPy(int y) const        { return CellMap().row.GridToFullPicture(y); }
	Point GridToFP(Point p) const       { return {GridToFPx(p.x), GridToFPy(p.y)}; }

	GridEz& ScrollInto(int row);
	int     GetScrollY() const { return scrolly; }
	GridEz& SetScrollY(int pos)
	{
		CellMap();
		scrolly.Set(pos);
		cached_data.scrolly_changed = true;
		Refresh();
		return *this;
	}

	int GetTotalCy() const
	{
		if(!GetCount())
			return 0;
		const auto& map = CellMap();
		ASSERT(map.row.ends.GetCount() == GetCount());
		return map.row.end(GetCount() - 1);
	}

	int GetTotalCx() const
	{
		if(!GetColCount())
			return 0;
		const auto& map = CellMap();
		ASSERT(map.col.ends.GetCount() == GetColCount());
		return map.col.end(GetColCount() - 1);
	}

	bool    IsCurRow(int row) const { return row == currow; }
	int     GetCurRowNo() const     { return currow; }
	GridEz& SetCursor(int row);
	bool    IsCursor() const        { return currow >= 0; }
	int     GetCursor() const       { return GetCurRowNo(); }

	void ResizeRow(int index, int new_height);
	void ResizeCol(int index, int change_in_new_width);
	void Copy();

	const CellFormat& GetCellFormat() const { return format; }
	CellFormat&       MutCellFormat() { return format; }

private:
	friend struct CellPainter;
	int                    treecol = -1;
	int32                  editrow = -1;
	int16                  editcol = -1;
	Upp::Ptr<Ctrl>         editctrl;
	Vector<Upp::Ptr<Ctrl>> cellctrls;

	void InvalidateLayout() { cached_data.FlagMarkAll(); }
	const CAManager& CellMap() const;
	void TreeChanged();
	bool IsTreeRow(int row) const;
	Rect TreeButtonRect(int row) const;
	bool IsTreeButton(const CellPoint& cp) const;
	int  VisibleAncestor(int row) const;
	void PlaceEditCtrl();
	void EndEdit();
	bool MoveEdit(int direction);
	bool IsSelectableRow(int row) const;
	void UpdateSelectionAfterMove(int old_row, dword mod_flags);
	void ApplyDragRange(int target_row);
	void ShiftSelectionOnInsert(int index);
	void ShiftSelectionOnRemove(int index);
	bool MoveEdge(int direction);
	int   FindSortKey(int col) const;
	bool  IsSortableHeaderCell(int row, int col) const;
	bool  IsSortIndicatorCell(int row, int col) const;
	Value GetSortValue(int row, int col) const;
	void  InitOrderTokens();
	void  SyncOrderTokens();
	void  AppendOrderToken();
	void  InsertOrderToken(int index);
	void  RemoveOrderToken(int index);
	void  ApplyRowPermutation(const Vector<int>& perm, int first, int last);

	int ColWidth(const Column& col) const;
	int RowHeight(const Row& row) const;

	bool DetermineCellPosition(int screenr, int screenc, int region_index, int r, CellPainter& di);
	void DetermineCellFormat(const CellFormat& rowf, const CellFormat& colf,
	                         const CellFormat& gridf, CellPainter& di);

public:
	Upp::Gate<CellPainter&>           WhenPaintingCell;
	Upp::Gate<int, int>               WhenBeforeEdit;
	Upp::Gate<int, int, const Value&> WhenAcceptEdit;
	Event<>                           WhenEndEdit;
	Event<>                           WhenCursor;
	Event<>                           WhenSelection;
	Event<>                           WhenAppendRow;
	Event<Point&, dword>              WhenLeftClick;
	Event<Point&, dword>              WhenLeftDouble;
	Event<Point&, dword>              WhenMouseMove;
	Event<int, Color&, Color&, dword> WhenRowColor;
	Event<Bar&>                       WhenBar;
	Upp::Gate<>                       WhenSort;
	Event<>                           WhenSorted;

protected:
	Vector<Column> cols;
	Vector<Row>    rows;

	JoinedCellManager joinedCells;
	ScrollBar         scrollx, scrolly;
	CellFormat        format;

	int32           currow = -1;
	int16           curcol = -1;
	int32           select_anchor = -1;
	int32           drag_start_row = -1;
	int16           drag_start_col = -1;
	Upp::Index<int> selected_rows;
	Upp::Index<int> drag_base_selection;
	Vector<SortKey> sort_keys;
	Vector<uint64>  row_order_tokens;
	uint64          next_order_token = 0;
	int16           sort_header_row = -1;
	int16           sort_press_col = -1;
	int16           defaultrowheight = 20, defaultcolwidth = 80;
	uint8           fixedtoprows = 0, fixedbtmrows = 0, fixedleftcols = 0, fixedrightcols = 0;

	bool fixedrowwantcursor : 1 = false;
	bool fixedcolwantcursor : 1 = false;
	bool highlightcurrow : 1    = true;
	bool autohidesbs : 1        = true;
	bool fitcolumns : 1         = false;
	bool colcanresize : 1       = true;
	bool rowcanresize : 1       = true;
	bool oneclickedit : 1       = false;
	bool enterliketab : 1       = false;
	bool accepting_edit : 1     = false;
	bool multiselect : 1        = false;
	bool drag_selecting : 1     = false;
	bool drag_moved : 1         = false;
	bool drag_add_mode : 1      = false;
	bool drag_toggle_val : 1    = true;
	bool paint_as_focused : 1   = false;
	bool allsorting : 1         = false;
	bool multisort : 1          = true;
	bool sort_press_ctrl : 1    = false;

	void DoColAccumulator();
	void DoRowAccumulator();
	void PreparePainter();
	void ConstructJoinedMatrix();
	bool MoveRow(int direction);
	bool NextRow() { return MoveRow(1); }
	bool PrevRow() { return MoveRow(-1); }
	bool NextColumn();
	bool PrevColumn();
	bool MovePage(int direction);
	bool PageUp() { return MovePage(-1); }
	bool PageDown() { return MovePage(1); }
	void DoAutoShowHideSbs(Size& sz, int cx, int cy, bool fitwidth);
	void DoColWidthNSbs(Size& sz);
	void CheckUpdateCache() const;

	mutable CachedData cached_data;
};

#include "bits/Box.h"

inline int GridEz::ColWidth(const GridEz::Column& col) const
{
	return col.HasDefaultWidth() ? defaultcolwidth : col.FullWidth();
}

inline int GridEz::RowHeight(const GridEz::Row& row) const
{
	return row.WithDefaultHeight() ? defaultrowheight : row.Height();
}

template <typename... Types>
GridEz::Row& GridEz::InsertHeightedRow(int index, int height, Types&&... args)
{
	if constexpr(sizeof...(args) == 0) {
		return InsertRow(index, height);
	}
	else {
		Row& r = InsertRow(index);
		Row::RowData* rd = new Row::RowData;
		rd->data_type = DT_LOCAL;
		rd->data_cnt = static_cast<uint16>(sizeof...(args));
		rd->Height(height);
		rd->cells.Reserve(static_cast<int>(sizeof...(args)));
		(..., rd->cells.Add(std::forward<Types>(args)));
		if(r.HasRowData())
			delete r.InfoPtr();
		r.SetInfoPtr(rd);
		InvalidateLayout();
		return r;
	}
}

template <typename... Types>
GridEz::Row& GridEz::AddHeightedRow(int height, Types&&... args)
{
	if constexpr(sizeof...(args) == 0) {
		return InsertRow(GetCount(), height);
	}
	else {
		Row& r = rows.Add();
		AppendOrderToken();
		Row::RowData* rd = new Row::RowData;
		rd->data_type = DT_LOCAL;
		rd->data_cnt = static_cast<uint16>(sizeof...(args));
		rd->Height(height);
		rd->cells.Reserve(static_cast<int>(sizeof...(args)));
		(..., rd->cells.Add(std::forward<Types>(args)));
		r.SetInfoPtr(rd);
		InvalidateLayout();
		return r;
	}
}

inline GridEz& GridEz::Remove(int r)
{
	ASSERT(r >= 0 && r < rows.GetCount());
	if(IsEditing()) {
		if(editrow == r)
			CancelEdit();
		else if(editrow > r)
			--editrow;
	}
	if(r + 1 < rows.GetCount() && rows[r].DataStorage() == DT_LOCAL &&
	   rows[r + 1].DataStorage() != DT_EXTERNAL) {
		for(const Rect& reg : joinedCells) {
			if(reg.top == r && reg.bottom > r + 1) {
				if(!rows[r].GetCell(reg.left).IsEmpty() &&
				   rows[r + 1].GetCell(reg.left).IsEmpty()) {
					rows[r + 1].At(reg.left) = std::move(rows[r].At(reg.left));
				}
			}
		}
	}
	joinedCells.RemoveRows(r, 1);
	rows.Remove(r);
	RemoveOrderToken(r);
	if(currow >= r)
		currow = currow == r ? -1 : currow - 1;
	ShiftSelectionOnRemove(r);
	InvalidateLayout();
	Refresh();
	return *this;
}

inline GridEz& GridEz::Set(int row, int col)
{
	rows.At(row).At(col);
	SyncOrderTokens();
	InvalidateLayout();
	return *this;
}

template <typename T>
inline GridEz& GridEz::Set(int row, int col, T value)
{
	rows.At(row).At(col) = Cell(std::move(value));
	SyncOrderTokens();
	InvalidateLayout();
	if(IsEditing() && !accepting_edit && row == editrow && col == editcol &&
	   !editctrl->HasFocusDeep()) {
		editctrl->SetData(Get0(row, col));
		editctrl->ClearModify();
		editctrl->Refresh();
	}
	return *this;
}

END_NAMESPACE
