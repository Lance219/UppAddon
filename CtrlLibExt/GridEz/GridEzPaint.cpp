#include "../CtrlLibExt.h"

namespace lz {

bool GridEz::DetermineCellPosition(int screenr, int screenc, int region_index, int r,
                                   CellPainter& di)
{
	int c = cached_data.map.col.visibles[screenc];

	switch(region_index) {
	case -2:
		return false;

	case -1:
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

	default:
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

			// Covered cells are skipped via the per-frame mask in Paint() so
			// cached_data.map.joined stays intact across repaints.
		}
	}
	return true;
}

void GridEz::DetermineCellFormat(const CellFormat& rowf, const CellFormat& colf,
                                 const CellFormat& gridf, CellPainter& di)
{
	di.Compose(rowf, colf, gridf);

	bool focused = HasFocus() || IsPaintAsFocused();
	bool row_selected = multiselect ? IsSelected(di.row) : IsCurRow(di.row);
	bool cur_unselected = multiselect && IsCurRow(di.row) && !row_selected && IsSelectableRow(di.row);

	if(row_selected && IsHighlightCurRow()) {
		di.Ink(focused ? SColorHighlightText() : SBlack());
		di.Paper(focused ? SColorHighlight() : Blend(SColorDisabled, SColorPaper));
	}
	else if(cur_unselected && IsHighlightCurRow()) {
		di.Paper(Blend(SColorHighlight(), SColorPaper(), focused ? 185 : 220));
	}
	else if(IsFixedRow(di.row) || IsFixedCol(di.col)) {
		di.Paper(SColorFace());
	}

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
	Rect rect(GetSize());
	w.DrawRect(rect, SColorPaper());

	if(GetColCount() <= 0 || GetRowCount() == 0 ||
	   GetRowCount() < GetFixedRowCount() ||
	   GetColCount() < fixedleftcols + fixedrightcols) {
		return;
	}

	PreparePainter();

	CellPainter di(w, this);
	Upp::Index<Ctrl*> visiblectrls;
	const int nsr = cached_data.map.row.visibles.GetCount();
	const int nsc = cached_data.map.col.visibles.GetCount();
	Vector<uint8> covered;
	covered.SetCount(nsr * nsc, 0);

	for(int screenr = 0; screenr < nsr; ++screenr) {
		int r = cached_data.map.row.visibles[screenr];
		for(int screenc = 0; screenc < nsc; ++screenc) {
			if(covered[screenr * nsc + screenc])
				continue;
			int region_index = cached_data.map.joined[screenr][screenc];
			di.Clear();

			if(!DetermineCellPosition(screenr, screenc, region_index, r, di))
				continue;
			if(region_index >= 0) {
				Rect region = joinedCells[region_index];
				for(int k = screenr; k < nsr && cached_data.map.row.visibles[k] < region.bottom; ++k)
					for(int m = screenc; m < nsc && cached_data.map.col.visibles[m] < region.right; ++m)
						covered[k * nsc + m] = 1;
			}

			Row& row = rows[di.row];
			Column& col = cols[di.col];
			DetermineCellFormat(row.GetFormat(di.col), col, format, di);

			di.datacol = col.DataColumn();
			di.datarow = -1;

			switch(row.DataStorage()) {
			case DT_EXTERNAL:
				di.datarow = row.RowDataId();
				break;
			case DT_NODATA:
				break;
			default:
				if(IsEditing() && di.row == editrow && di.col == editcol)
					di.ctrl = editctrl;
				else
					di.ctrl = row.GetCell(di.col).GetCtrl();
				if(di.ctrl) {
					Ctrl& c = *di.ctrl;
					if(!HasChildDeep(&c))
						Add(c);
					visiblectrls.Add(&c);
				}
				else if(!IsFixedRow(di.row) && col.GetConvert()) {
					di.text = Upp::AsString(col.GetConvert()->Format(row.GetData(di.col)));
				}
				else {
					di.text = row.GetText(di.col);
				}
			}
			if(!WhenPaintingCell(di))
				di.Paint();
		}
	}

	for(Ctrl* c : cellctrls) {
		if(c && visiblectrls.Find(c) < 0 && HasChildDeep(c)) {
			Unbox(*c);
			c->Remove();
		}
	}
	cellctrls.Clear();
	for(Ctrl* c : visiblectrls)
		cellctrls.Add(c);
}

} // namespace lz
