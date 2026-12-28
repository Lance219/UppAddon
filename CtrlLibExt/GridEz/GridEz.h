#ifndef _GridEz_GridEz_h
#define _GridEz_GridEz_h

// #include <type_traits>
// #include <CtrlLibExt/CtrlLibExt.h>

BEGIN_NAMESPACE_LZ

#include "bits/CellFormat.h"
#include "bits/GridCell.h"
#include "bits/UseCellFormatMethod.h"

class GridEz : public Ctrl {
public:
//	Image  MouseEvent(int event, Point p, int zdelta, dword keyflags)override;
	void LeftDown(Point p, dword) override;
	void LeftUp(Point p, dword) override;
	void LeftDouble(Point p, dword) override;
	void RightDown(Point p, dword flags) override;
	void MouseMove(Point p, dword) override;
	void CancelMode() override;
	Image CursorImage(Point p, dword) override;
	void MouseWheel(Point p, int zdelta, dword keyflags) override;

	void Paint(Draw& w) override;
	void State(int reason) override;

	bool Key(dword key, int) override;

public:
	static constexpr int DT_NODATA = 0, DT_EXTERNAL = 1, DT_LOCAL = 2;

#include "bits/Column.h"
#include "bits/Row.h"
#include "bits/JoinedCellManager.h"
#include "bits/ClientAreaManager.h"
#include "bits/CachedData.h"

	struct CellPoint {
		int row, col;
		Point point;
	};
	struct CellPointWithCtrl : public CellPoint{
		Ctrl * ctrl;
	};

public:
	typedef GridEz Self;

	GridEz();
	~GridEz() override;

	Column& AddColumn(int width = DEFAULT_COL_WIDTH, int dataColumnId = -1);
	Column& AddColumn(String name, int width = DEFAULT_COL_WIDTH, int dataColumnId = -1);
	Column& AddColumn(StrLiteral name, int width = DEFAULT_COL_WIDTH, int dataColumnId = -1);
	Row& InsertRow(int index, int height = DEFAULT_ROW_HEIGHT);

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

	GridEz& ResizingCols(bool b = true)
	{
		colcanresize = b;
		return *this;
	}
	GridEz& NoResizingCols() { return ResizingCols(false); }
	bool IsResizingCols() const { return colcanresize; }

	GridEz& ResizingRows(bool b = true)
	{
		rowcanresize = b;
		return *this;
	}
	GridEz& NoResizingRows() { return ResizingRows(false); }
	bool IsResizingRows() const { return rowcanresize; }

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

	// Rows are in preorder. A branch ends at the next row of equal or lower level.
	// Fixed rows stay outside the tree. Use TreeColumn(-1) to return to a flat grid.
	GridEz& TreeColumn(int col = 0);
	int GetTreeColumn() const { return treecol; }
	bool HasChildren(int row) const;
	int GetParentRow(int row) const;
	using Ctrl::IsOpen;
	using Ctrl::Close;
	bool IsOpen(int row) const;
	GridEz& Open(int row, bool open = true);
	GridEz& Close(int row) { return Open(row, false); }
	GridEz& Toggle(int row) { return Open(row, !IsOpen(row)); }

	bool StartEdit(int row, int col);
	bool AcceptEdit();
	void CancelEdit();
	bool IsEditing() const { return editrow >= 0 && editcol >= 0 && static_cast<Ctrl*>(editctrl) != nullptr; }
	int GetEditRow() const { return editrow; }
	int GetEditCol() const { return editcol; }
	Ctrl* GetEditCtrl() const { return editctrl; }

	GridEz& OneClickEdit(bool b = true)
	{
		oneclickedit = b;
		return *this;
	}
	bool IsOneClickEdit() const { return oneclickedit; }

	GridEz& EnterLikeTab(bool b = true)
	{
		enterliketab = b;
		return *this;
	}
	bool IsEnterLikeTab() const { return enterliketab; }

	GridEz& AllowMultipleRowSelection(bool b = true);
	bool    IsMultipleRowSelectionAllowed() const { return multiselect; }
	bool    IsSelected(int row) const;
	GridEz& Select(int row, bool sel = true);
	GridEz& SelectRange(int from, int to, bool sel = true);
	GridEz& SelectAll(bool sel = true);
	GridEz& ClearSelection();
	int     GetSelectedCount() const;
	Vector<int> GetSelectedRows() const;

	GridEz& FitColumns(bool fit = true)
	{
		fitcolumns = fit;
		return *this;
	}
	GridEz& NoFitColumns() { return FitColumns(false); }
	bool IsFitColumns() const { return fitcolumns; }

	GridEz& FitRows(bool fit = true)
	{
		fitrows = fit;
		return *this;
	}
	GridEz& NoFitRows() { return FitRows(false); }
	bool IsFitRows() const { return fitrows; }
	
	Self&	HighlightCurRow(bool value = true){ highlightcurrow = value; return *this; }
	bool	HighligthCurRow()const{ return highlightcurrow; }

	GridEz& AutoHideSb(bool b = true)
	{
		autohidesbs = b;
		if(!b) {
			scrollx.Show();
			scrolly.Show();
		}
		Refresh();
		return *this;
	}
	bool IsAutoHideSb() const { return autohidesbs; }

	GridEz& DefaultColWidth(int w)
	{
		ASSERT(w > 0);
		defaultcolwidth = w;
		return *this;
	}

	GridEz& DefaultRowHeight(int h)
	{
		ASSERT(h > 0);
		defaultrowheight = h;
		return *this;
	}

	GridEz& DefaultColWidthFromFont()
	{
		defaultcolwidth = Font().GetAveWidth() * 20;
		return *this;
	}

	GridEz& DefaultRowHeightFromFont()
	{
		defaultrowheight = int(Font().GetHeight() * 1.5);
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

	int GetCount() const { return GetRowCount(); }

	int GetColCount() const { return cols.size(); }

	int GetRowHeight(int row_index) const
	{
		ASSERT(row_index >= 0 && row_index < rows.GetCount());
		return RowHeight(rows[row_index]);
	}

	int GetColWidth(int col_index)
	{
		ASSERT(col_index >= 0 && col_index < cols.GetCount());
		return cols[col_index].Width() == DEFAULT_COL_WIDTH ? defaultcolwidth
		                                                    : cols[col_index].Width();
	}

	int GetColFullWidth(int col_index)
	{
		ASSERT(col_index >= 0 && col_index < cols.GetCount());
		return cols[col_index].FullWidth() == DEFAULT_COL_WIDTH ? defaultcolwidth
		                                                        : cols[col_index].FullWidth();
	}

	int GetIndexOfFirstNonfixedRow() const { return GetFixedTopRowCount(); }

	int GetIndexOfLastNonfixedRow() const { return GetCount() - GetFixedBottomRowCount() - 1; }

	int GetNonfixedRowCount() const { return GetRowCount() - GetFixedRowCount(); }

	bool IsFixedRowWantCursor() const { return fixedrowwantcursor; }

	bool IsFixedColWantCursor() const { return fixedcolwantcursor; }

	GridEz& FixedRowWantCursor(bool b = true)
	{
		fixedrowwantcursor = b;
		return *this;
	}

	GridEz& FixedColWantCursor(bool b = true)
	{
		fixedcolwantcursor = b;
		return *this;
	}

	bool IsFixedTopRow(int r) const
	{
		ASSERT(r >= 0);
		return r < fixedtoprows;
	}

	bool IsFixedBtmRow(int r) const
	{
		ASSERT(r >= 0);
		return r >= GetRowCount() - fixedbtmrows;
	}

	bool IsFixedLeftCol(int col) const
	{
		ASSERT(col >= 0);
		return col < fixedleftcols;
	}

	bool IsFixedRightCol(int col) const
	{
		ASSERT(col >= 0);
		return col >= GetColCount() - fixedrightcols;
	}

	bool IsFixedRow(int r) const { return IsFixedTopRow(r) || IsFixedBtmRow(r); }

	bool IsFixedCol(int c) const { return IsFixedLeftCol(c) || IsFixedRightCol(c); }

	bool IsRowInA(int r) const { return IsFixedTopRow(r); }

	bool IsRowInE(int r) const { return !IsFixedTopRow(r) && !IsFixedBtmRow(r); }

	bool IsRowInI(int r) const { return IsFixedBtmRow(r); }

	int GetFixedLeftColCount() const { return fixedleftcols; }

	int GetFixedRightColCount() const { return fixedrightcols; }

	int GetFixedTopRowCount() const { return fixedtoprows; }

	int GetFixedBottomRowCount() const { return fixedbtmrows; }

	int GetFixedRowCount() const { return fixedtoprows + fixedbtmrows; }

	void GridToCell(Point p, CellPoint& cp);
	CellPoint GridToCell(Point p)
	{
		CellPoint q;
		GridToCell(p, q);
		return q;
	}

	CellPointWithCtrl GridPointToChildCtrl(Point p)
	{
		CellPointWithCtrl q;
		GridToCell(p,q);

		q.ctrl =  q.row>=0 && q.col>=0 ?
			rows[q.row].GetCell(q.col).GetCtrl() : nullptr;
		return q;
	}

	int GetColumnIndexAt(int x) const { return CellMap().GetColumnIndexAt(x); }

	int GetRowIndexAt(int y) const { return CellMap().GetRowIndexAt(y); }

	int GridToFPx(int x) const { return CellMap().col.GridToFullPicture(x); }

	int GridToFPy(int y) const { return CellMap().row.GridToFullPicture(y); }

	Point GridToFP(Point p) const { return {GridToFPx(p.x), GridToFPy(p.y)}; }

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
		const_cast<GridEz*>(this)->CheckUpdateCache();

		ASSERT(cached_data.who == this && cached_data.map.row.ends.GetCount() == GetCount());

		return cached_data.map.row.end(GetCount() - 1);
	}

	int GetTotalCx() const
	{
		const_cast<GridEz*>(this)->CheckUpdateCache();
		ASSERT(cached_data.who == this && cached_data.map.col.ends.GetCount() == GetColCount());

		return cached_data.map.col.end(GetColCount() - 1);
	}

	bool IsCurRow(int row) const { return row == currow; }

	int GetCurRowNo() const { return currow; }

	GridEz& SetCursor(int row);

	bool IsCursor() const { return currow >= 0; }

	int GetCursor() const { return GetCurRowNo(); }

	void ResizeRow(int index, int delta);

	void ResizeCol(int index, int delta);

	void Copy();

	CELL_FORMAT_ITEMS(format)

private:
	friend struct CellPainter;
	int treecol = -1;
	int32 editrow = -1;
	int16 editcol = -1;
	Upp::Ptr<Ctrl> editctrl;
	Vector<Upp::Ptr<Ctrl>> cellctrls;
	const CAManager& CellMap() const;
	void TreeChanged();
	bool IsTreeRow(int row) const;
	Rect TreeButtonRect(int row) const;
	bool IsTreeButton(const CellPoint& cp) const;
	int VisibleAncestor(int row) const;
	void PlaceEditCtrl();
	void EndEdit();
	bool MoveEdit(int direction);
	bool IsSelectableRow(int row) const;
	void UpdateSelectionAfterMove(int old_row, dword mod_flags);
	void ApplyDragRange(int target_row);
	void ShiftSelectionOnInsert(int index);
	void ShiftSelectionOnRemove(int index);
	bool MoveEdge(int direction);

	void AddRowHelper(Vector<Cell>&) {}

	template <typename T, typename... Types>
	void AddRowHelper(Vector<Cell>& vc, T t, Types&&... args)
	{
		vc.Add(Cell(t));
		AddRowHelper(vc, std::forward<Types>(args)...);
	}

	int ColWidth(const Column& col) const;
	int RowHeight(const Row& row) const;

	bool DetermineCellPosition(int screenr, int screenc, int region_index, int r,
	                           CellPainter& di);
	void DetermineCellFormat(const CellFormat& rowf, const CellFormat& colf,
	                         const CellFormat& gridf, CellPainter& di);

public:
	Gate1<CellPainter&> WhenPaintingCell;
	Upp::Gate<int, int> WhenBeforeEdit;
	Upp::Gate<int, int, const Value&> WhenAcceptEdit;
	Event<> WhenEndEdit;
	Event<> WhenCursor;
	Event<> WhenSelection;
	Event<> WhenAppendRow;
	Event<Point&, dword> WhenLeftClick;
	Event<Point&, dword> WhenLeftDouble;
	Event<Point&, dword> WhenMouseMove;
	Event<int, Color&, Color&, dword> WhenRowColor;
	Event<Bar&> WhenBar;

protected:
	Vector<Column> cols;
	Vector<Row> rows;

	JoinedCellManager joinedCells; // size=16
	ScrollBar scrollx, scrolly;    // size = 200each
	                               // sizeof(GridEz) = 760 as of 2024/10/12
	CellFormat format;             // size = 32

	int32 currow;
	int16 curcol;
	int32 select_anchor = -1;
	int32 drag_start_row = -1;
	int16 drag_start_col = -1;
	Upp::Index<int> selected_rows;
	Upp::Index<int> drag_base_selection;
	uint8 defaultrowheight, defaultcolwidth;
	uint8 fixedtoprows, fixedbtmrows, fixedleftcols, fixedrightcols;

	bool fixedrowwantcursor : 1;
	bool fixedcolwantcursor : 1;
	bool highlightcurrow : 1;
	bool autohidesbs : 1;
	bool fitrows : 1;
	bool fitcolumns : 1;
	bool colinnaturalorder : 1;
	bool rowinnaturalorder : 1;
	bool colcanresize : 1;
	bool rowcanresize : 1;
	bool oneclickedit : 1;
	bool enterliketab : 1;
	bool accepting_edit : 1;
	bool multiselect : 1;
	bool drag_selecting : 1;
	bool drag_moved : 1;
	bool drag_add_mode : 1;
	bool drag_toggle_val : 1;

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

	static CachedData cached_data;
	//		void GetResizingInfo(OUT int32& index, OUT bool& isRow)
	//		{
	// #ifdef _DEBUG
	//			if(this != who)
	//				index = -1;
	//			else
	// #endif
	//			{
	//				index = resizing_rc;
	//				isRow = is_row;
	//			}
	//		}
	//		static void SetResizingInfo(int32 index, bool isRow
	// #ifdef _DEBUG
	//				, GridEz * _who
	// #endif
	//		){
	//			resizing_rc = index;
	//			is_row = isRow;
	// #ifdef _DEBUG
	//			who = _who;
	// #endif
	//		}
	// static CAManager map;
	// static	int32 resizing_rc; // index of the col/row in the full picture that's be resized
	// or
	//						   // can potentially be resized if left mouse button is down.
	// static	int32 position; // remember the last position during continous resizing.
	// static  bool  is_row;
	// #ifdef _DEBUG
	// static  GridEz* who;
	// #endif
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
		Vector<Cell> vc;

		r.info = new Row::RowData;
		r.info->data_type = DT_LOCAL;
		r.info->data_cnt = sizeof...(args);
		r.info->Height(height);
		r.info->cells.Reserve(sizeof...(args));

		(..., r.info->cells.Add(std::forward<Types>(args)));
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
		r.info = new Row::RowData;
		r.info->data_type = DT_LOCAL;
		r.info->data_cnt = sizeof...(args);
		r.info->Height(height);
		r.info->cells.Reserve(sizeof...(args));

		(..., r.info->cells.Add(std::forward<Types>(args)));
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
	if(currow >= r)
		currow = currow == r ? -1 : currow - 1;
	ShiftSelectionOnRemove(r);
	if(cached_data.who == this)
		cached_data.who = nullptr;
	Refresh();
	return *this;
}

inline GridEz& GridEz::Set(int row, int col)
{
	rows.At(row).At(col);
	return *this;
}

template <typename T>
inline GridEz& GridEz::Set(int row, int col, T value)
{
	rows.At(row).At(col) = Cell(value);
	return *this;
}

END_NAMESPACE

#endif


