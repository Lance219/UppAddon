#include "../CtrlLibExt.h"

namespace lz {

void GridEz::CheckUpdateCache() const
{
	const_cast<GridEz*>(this)->PreparePainter();
}

const GridEz::CAManager& GridEz::CellMap() const
{
	const auto& map = cached_data.map;
	if(cached_data.IsAnyFlagSet() || cached_data.orig_size != GetSize() ||
	   map.row.ends.GetCount() != GetCount() || map.col.ends.GetCount() != GetColCount() ||
	   map.row.scroll != scrolly || map.col.scroll != scrollx) {
		CheckUpdateCache();
	}
	return map;
}

void GridEz::PreparePainter()
{
	Size sz = GetSize();
	if(cached_data.orig_size == sz && cached_data.NoFlagIsSet() &&
	   cached_data.map.row.ends.GetCount() == GetCount() &&
	   cached_data.map.col.ends.GetCount() == GetColCount() &&
	   cached_data.map.row.scroll == scrolly &&
	   cached_data.map.col.scroll == scrollx) {
		return;
	}

	DoRowAccumulator();
	DoColWidthNSbs(sz);
	DoColAccumulator();
	cached_data.orig_size = GetSize();

	auto& map = cached_data.map;
	map.Set(sz, scrollx, scrolly, fixedleftcols, fixedrightcols, fixedtoprows, fixedbtmrows);
	scrollx.Set(scrollx, map.WidthOfEInGrid(), map.WidthOfEInFullPicture());
	scrolly.Set(scrolly, map.HeightOfEInGrid(), map.HeightOfEInFullPicture());
	map.col.scroll = scrollx;
	map.row.scroll = scrolly;
	map.col.UpdateVisibles(fixedleftcols, fixedrightcols, sz.cx);
	map.row.UpdateVisibles(fixedtoprows, fixedbtmrows, sz.cy);

	ConstructJoinedMatrix();
	cached_data.FlagClearAll();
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
		if(IsTreeRow(region.top) && cached_data.map.row.width(region.top) == 0)
			continue;
		--region.bottom;
		--region.right;

		int srow = -1, scol = -1;
		for(int k = region.top; k <= region.bottom; ++k) {
			if((srow = cached_data.map.row.IndexFullPictureToGrid(k)) != -1)
				break;
		}
		if(srow == -1)
			continue;

		for(int k = region.left; k <= region.right; ++k) {
			if((scol = cached_data.map.col.IndexFullPictureToGrid(k)) != -1)
				break;
		}
		if(scol == -1)
			continue;

		cached_data.map.joined[srow][scol] = i;
	}
}

void GridEz::DoColAccumulator()
{
	Vector<int>& ends = cached_data.map.col.ends;
	ends.SetCount(cols.size());
	int total = 0;
	for(int i = 0; i < cols.size(); ++i) {
		total += cols[i].IsHidden() ? 0 : GetColWidth(i);
		ends[i] = total;
	}
}

void GridEz::DoRowAccumulator()
{
	Vector<int>& ends = cached_data.map.row.ends;
	ends.SetCount(rows.size());
	int total = 0;
	int hidden_level = -1;
	for(int i = 0; i < rows.size(); ++i) {
		if(IsTreeRow(i)) {
			int level = rows[i].Level();
			if(hidden_level >= 0 && level > hidden_level) {
				ends[i] = total;
				continue;
			}
			hidden_level = rows[i].IsClosed() ? level : -1;
		}
		else {
			hidden_level = -1;
		}
		total += RowHeight(rows[i]);
		ends[i] = total;
	}
}

void GridEz::DoColWidthNSbs(Size& sz)
{
	int tcx = 0, tcy = 0, total_weight = 0;
	bool fw = IsFitColumns();
	bool ahs = autohidesbs;

	if(ahs) {
		sz.cx += scrolly.GetSize().cx;
		sz.cy += scrollx.GetSize().cy;
	}

	for(const auto& col : cols) {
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

	int delta = sz.cx - tcx;
	int accum_weight = 0;
	int accum_delta = 0;
	for(auto& col : cols) {
		if(col.IsHidden()) {
			col.SetWidthInternal(0);
			continue;
		}
		if(!fw || total_weight == 0) {
			col.SetWidthInternal(static_cast<uint16>(ColWidth(col)));
		}
		else {
			accum_weight += col.ScaleWeight();
			int this_delta = static_cast<int>(
				static_cast<int64>(delta) * accum_weight / total_weight) - accum_delta;
			int w = ColWidth(col) + this_delta;
			if(w < 0) {
				this_delta -= w;
				w = 0;
			}
			col.SetWidthInternal(static_cast<uint16>(w));
			accum_delta += this_delta;
		}
	}
	cached_data.map.col.total_weight = total_weight;
}

void GridEz::DoAutoShowHideSbs(Size& sz, int tcx, int tcy, bool fitwidth)
{
	bool showscrlx = false, showscrly = false;
	const int barsize = ScrollBarSize();

	if(fitwidth) {
		if(tcy > sz.cy)
			showscrly = true;
	}
	else if(tcx > sz.cx && tcy <= sz.cy - barsize) {
		showscrlx = true;
	}
	else if(tcy > sz.cy && tcx <= sz.cx - barsize) {
		showscrly = true;
	}
	else if(tcx > sz.cx || tcy > sz.cy) {
		showscrlx = showscrly = true;
	}

	if(showscrlx)
		sz.cy -= barsize;
	if(showscrly)
		sz.cx -= barsize;

	scrollx.Show(showscrlx);
	scrolly.Show(showscrly);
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
	else {
		cp.point = Null;
	}
}

GridEz& GridEz::ScrollInto(int row)
{
	if(row >= 0 && row < GetCount())
		scrolly.Set(CellMap().row.MakeVisible(VisibleAncestor(row)));
	return *this;
}

void GridEz::ResizeRow(int index, int new_height)
{
	if(index < 0 || index >= rows.GetCount())
		return;
	if(new_height < 0)
		new_height = 0;
	if(new_height == GetRowHeight(index))
		return;

	rows[index].Height(new_height);
	cached_data.y_dimension_recalculate = true;
	Refresh();
}

void GridEz::ResizeCol(int index, int change_in_new_width)
{
	if(index < 0 || index >= cols.GetCount())
		return;
	int new_width = cached_data.orig_dimension + change_in_new_width;
	if(new_width < 0)
		new_width = 0;
	if(GetColFullWidth(index) == new_width)
		return;

	if(!fitcolumns) {
		cols[index].Width(new_width);
		cached_data.x_dimension_recalculate = true;
		Refresh();
		return;
	}

	if(index == cols.GetCount() - 1)
		return;

	int old_fullwidth = cached_data.orig_dimension;
	int delta = change_in_new_width;
	int total_weight = 0;
	int total_width = 0;
	for(int i = index + 1; i < cols.GetCount(); ++i) {
		if(int sw = cols[i].ScaleWeight(); sw != 0) {
			total_weight += sw;
			total_width += GetColFullWidth(i);
		}
	}
	if(total_weight == 0)
		return; // Veto before mutating cols[index].
	if(delta > total_width)
		delta = total_width;
	if(delta < -old_fullwidth)
		delta = -old_fullwidth;

	new_width = old_fullwidth + delta;
	cols[index].Width(new_width);
	int accum_weight = 0;
	int accum_delta = 0;
	for(int i = index + 1; i < cols.GetCount(); ++i) {
		accum_weight += cols[i].ScaleWeight();
		int this_delta = delta * accum_weight / total_weight - accum_delta;
		int nw = cached_data.orig_dimensions[i - index - 1] - this_delta;
		if(nw < 0) {
			this_delta -= nw;
			nw = 0;
		}
		cols[i].FullWidth(nw);
		accum_delta += this_delta;
	}
	cached_data.x_dimension_recalculate = true;
	Refresh();
}

} // namespace lz
