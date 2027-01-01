#include <CtrlLibExt/CtrlLibExt.h>

BEGIN_NAMESPACE_LZ

CellFormat::CellFormat()
	: font(StdFont())
	, paddingLeft(1), paddingRight(1), paddingTop(1), paddingBottom(1)
	, marginLeft(0), marginRight(0), marginTop(0), marginBottom(0)
	, bg(Null)
	, fg(Null)
	, bordercolor(Null)
{
	Ink(SColorText())
		.Paper(SColorPaper())
		.Font(StdFont())
		.BorderTop(BORDER_SINGLE)
		.BorderLeft(BORDER_SINGLE)
		.BorderRight(BORDER_SINGLE)
		.BorderBottom(BORDER_SINGLE)
		.BorderColor(SLtGray())
		.HorzAlign(ALIGN_LEFT)
		.VertAlign(ALIGN_CENTER)
		.Padding(1)
		.Margin(0);
}

const CellFormat& CellFormat::NullCellFormat()
{
	static const CellFormat f(nullptr);
	return f;
}

CellFormat& CellFormat::DefaultCellFormat()
{
	static CellFormat f;
	return f;
}

bool CellFormat::AllPropertiesSet() const
{
	return !IsNull(bg) && !IsNull(fg) && !IsNull(bordercolor) &&
	       paddingLeft != NULL_METRIC && paddingRight != NULL_METRIC &&
	       paddingTop != NULL_METRIC && paddingBottom != NULL_METRIC &&
	       marginLeft != NULL_METRIC && marginRight != NULL_METRIC &&
	       marginTop != NULL_METRIC && marginBottom != NULL_METRIC &&
	       flags.borderLeft != BORDER_NULL && flags.borderRight != BORDER_NULL &&
	       flags.borderTop != BORDER_NULL && flags.borderBottom != BORDER_NULL &&
	       flags.halign != ALIGN_NULL && flags.valign != ALIGN_NULL && AllFontPropertiesSet();
}

bool CellFormat::NoPropertiesSet() const
{
	return IsNull(bg) && IsNull(fg) && IsNull(bordercolor) &&
	       paddingLeft == NULL_METRIC && paddingRight == NULL_METRIC &&
	       paddingTop == NULL_METRIC && paddingBottom == NULL_METRIC &&
	       marginLeft == NULL_METRIC && marginRight == NULL_METRIC &&
	       marginTop == NULL_METRIC && marginBottom == NULL_METRIC &&
	       flags.AllPropertiesNull();
}

bool CellFormat::operator==(const Self& rhs) const
{
	return fg == rhs.fg && bg == rhs.bg && bordercolor == rhs.bordercolor &&
	       paddingLeft == rhs.paddingLeft && paddingRight == rhs.paddingRight &&
	       paddingTop == rhs.paddingTop && paddingBottom == rhs.paddingBottom &&
	       marginLeft == rhs.marginLeft && marginRight == rhs.marginRight &&
	       marginTop == rhs.marginTop && marginBottom == rhs.marginBottom &&
	       flags == rhs.flags &&
	       FaceName() == rhs.FaceName() && FontHeight() == rhs.FontHeight() &&
	       FontWidth() == rhs.FontWidth() && Bold() == rhs.Bold() &&
	       Italic() == rhs.Italic() && Underline() == rhs.Underline() &&
	       Strikeout() == rhs.Strikeout();
}

void CellPainter::Paint()
{
	Rect r(cellrect);
	r.left += MarginLeft();
	r.right -= MarginRight();
	r.top += MarginTop();
	r.bottom -= MarginBottom();
	if(r.left >= r.right || r.top >= r.bottom)
		return;

	w.Clip(visible_rect);
	w.DrawRect(visible_rect, Paper());
	DrawBorders();
	bool treecell = p && col == p->treecol && p->IsTreeRow(row);
	if(treecell) {
		Rect button = p->TreeButtonRect(row) + cellrect.TopLeft();
		if(p->HasChildren(row)) {
			Image image = p->IsOpen(row) ? CtrlImg::treeminus() : CtrlImg::treeplus();
			Point pos = button.CenterPoint() - image.GetSize() / 2;
			w.DrawImage(pos.x, pos.y, image);
		}
		r.left += button.right - cellrect.left;
	}
	r.left += PaddingLeft();
	r.right -= PaddingRight();
	r.top += PaddingTop();
	r.bottom -= PaddingBottom();
	if(r.IsEmpty()) {
		if(ctrl)
			ctrl->SetRect(0, 0, 0, 0);
		w.End();
		return;
	}

	bool has_sort_ind = false;
	if(p && p->IsSortIndicatorCell(row, col)) {
		GridEz::SortOrder order = p->GetColumnSortOrder(col);
		if(order != GridEz::SORT_NONE) {
			int arrow_w = Upp::DPI(8);
			int arrow_h = Upp::DPI(5);
			int gap = Upp::DPI(4);
			String badge;
			Upp::Font badge_font = Font();
			Size bsz(0, 0);
			if(p->GetSortColumns().GetCount() > 1) {
				int prio = p->GetColumnSortPriority(col);
				if(prio > 0) {
					badge = Upp::AsString(prio);
					int fh = badge_font.GetHeight();
					if(fh <= 0)
						fh = Upp::StdFont().GetHeight();
					badge_font.Height(max(Upp::DPI(9), fh * 7 / 10));
					badge_font.Bold(false);
					bsz = Upp::GetTextSize(badge, badge_font);
				}
			}
			int badge_gap = badge.IsEmpty() ? 0 : Upp::DPI(2);
			int ind_w = arrow_w + badge_gap + bsz.cx;
			if(r.Width() >= ind_w) {
				int ix = r.right - ind_w;
				int cy = (r.top + r.bottom) / 2;
				Point pts[3];
				if(order == GridEz::SORT_ASC) {
					pts[0] = Point(ix + arrow_w / 2, cy - arrow_h / 2);
					pts[1] = Point(ix + arrow_w,     cy + arrow_h / 2);
					pts[2] = Point(ix,               cy + arrow_h / 2);
				}
				else {
					pts[0] = Point(ix,               cy - arrow_h / 2);
					pts[1] = Point(ix + arrow_w,     cy - arrow_h / 2);
					pts[2] = Point(ix + arrow_w / 2, cy + arrow_h / 2);
				}
				w.DrawPolygon(pts, 3, Ink());
				if(!badge.IsEmpty())
					w.DrawText(ix + arrow_w + badge_gap, cy - bsz.cy / 2, badge, badge_font,
					           Blend(Ink(), Paper(), 70));
				r.right = max(r.left, ix - gap);
				has_sort_ind = true;
			}
		}
	}

	if(ctrl != nullptr) {
		if(cellrect != visible_rect) {
			CheckBox(*ctrl, r, visible_rect);
		}
		else {
			if(IsBoxed(*ctrl))
				Unbox(*ctrl);
			ctrl->SetRect(r);
		}
	}
	else if(!text.IsEmpty()) {
		Size sz = Upp::GetSmartTextSize(text, Font(), r.GetWidth());
		int x = r.left, y = r.top;
		switch(HorzAlign()) {
		case ALIGN_CENTER: x += (r.Width() - sz.cx) / 2; break;
		case ALIGN_RIGHT:  x += r.Width() - sz.cx; break;
		default: break;
		}
		switch(VertAlign()) {
		case ALIGN_CENTER: y += (r.Height() - sz.cy) / 2; break;
		case ALIGN_BOTTOM: y += r.Height() - sz.cy; break;
		default: break;
		}
		if(treecell || has_sort_ind)
			w.IntersectClip(r);
		Upp::DrawSmartText(w, x, y, r.GetWidth(), text, Font(), Ink());
	}

	w.End();
}

void CellPainter::DrawBorders()
{
	int delta = col == 0 ? 1 : 0;
	int border = BorderLeft();
	switch(border) {
	case BORDER_DOUBLE:
		w.DrawLine(cellrect.left + 2 + delta, cellrect.top, cellrect.left + 2 + delta,
		           cellrect.bottom, 1, BorderColor());
		[[fallthrough]];
	case BORDER_SINGLE:
	case BORDER_THICK:
		w.DrawLine(cellrect.left + delta, cellrect.top, cellrect.left + delta, cellrect.bottom,
		           border == BORDER_THICK ? 2 : 1, BorderColor());
		break;
	}
	switch(border = BorderTop()) {
	case BORDER_DOUBLE:
		w.DrawLine(cellrect.left, cellrect.top + 2, cellrect.right, cellrect.top + 2, 1,
		           BorderColor());
		[[fallthrough]];
	case BORDER_SINGLE:
	case BORDER_THICK:
		w.DrawLine(cellrect.left, cellrect.top, cellrect.right, cellrect.top,
		           border == BORDER_THICK ? 2 : 1, BorderColor());
		break;
	}
	delta = -1;
	switch(border = BorderRight()) {
	case BORDER_DOUBLE:
		w.DrawLine(cellrect.right - 2 + delta, cellrect.top, cellrect.right - 2 + delta,
		           cellrect.bottom, 1, BorderColor());
		[[fallthrough]];
	case BORDER_SINGLE:
	case BORDER_THICK:
		w.DrawLine(cellrect.right + delta, cellrect.top, cellrect.right + delta,
		           cellrect.bottom, border == BORDER_THICK ? 2 : 1, BorderColor());
		break;
	}
	switch(border = BorderBottom()) {
	case BORDER_DOUBLE:
		w.DrawLine(cellrect.left, cellrect.bottom - 2 + delta, cellrect.right,
		           cellrect.bottom - 2 + delta, 1, BorderColor());
		[[fallthrough]];
	case BORDER_SINGLE:
	case BORDER_THICK:
		w.DrawLine(cellrect.left, cellrect.bottom + delta, cellrect.right,
		           cellrect.bottom + delta, border == BORDER_THICK ? 2 : 1, BorderColor());
		break;
	}
}

void CellFormat::Compose(const CellFormat& row, const CellFormat& col, const CellFormat& grid)
{
	auto pickVal = [](auto rv, auto cv, auto gv) {
		return !IsNull(rv) ? rv : (!IsNull(cv) ? cv : gv);
	};
	auto pickBorder = [](int rb, int cb, int gb) {
		return rb != BORDER_NULL ? rb : (cb != BORDER_NULL ? cb : gb);
	};
	auto pickAlign = [](int ra, int ca, int ga) {
		return ra != ALIGN_NULL ? ra : (ca != ALIGN_NULL ? ca : ga);
	};

	Ink(pickVal(row.Ink(), col.Ink(), grid.Ink()));
	Paper(pickVal(row.Paper(), col.Paper(), grid.Paper()));
	BorderColor(pickVal(row.BorderColor(), col.BorderColor(), grid.BorderColor()));

	BorderLeft(pickBorder(row.BorderLeft(), col.BorderLeft(), grid.BorderLeft()));
	BorderRight(pickBorder(row.BorderRight(), col.BorderRight(), grid.BorderRight()));
	BorderTop(pickBorder(row.BorderTop(), col.BorderTop(), grid.BorderTop()));
	BorderBottom(pickBorder(row.BorderBottom(), col.BorderBottom(), grid.BorderBottom()));
	HorzAlign(pickAlign(row.HorzAlign(), col.HorzAlign(), grid.HorzAlign()));
	VertAlign(pickAlign(row.VertAlign(), col.VertAlign(), grid.VertAlign()));

	PaddingLeft(pickVal(row.PaddingLeft(), col.PaddingLeft(), grid.PaddingLeft()));
	PaddingRight(pickVal(row.PaddingRight(), col.PaddingRight(), grid.PaddingRight()));
	PaddingTop(pickVal(row.PaddingTop(), col.PaddingTop(), grid.PaddingTop()));
	PaddingBottom(pickVal(row.PaddingBottom(), col.PaddingBottom(), grid.PaddingBottom()));
	MarginLeft(pickVal(row.MarginLeft(), col.MarginLeft(), grid.MarginLeft()));
	MarginRight(pickVal(row.MarginRight(), col.MarginRight(), grid.MarginRight()));
	MarginTop(pickVal(row.MarginTop(), col.MarginTop(), grid.MarginTop()));
	MarginBottom(pickVal(row.MarginBottom(), col.MarginBottom(), grid.MarginBottom()));

	FaceName(row.flags.faceNotNull ? row.FaceName() : col.flags.faceNotNull ? col.FaceName() : grid.FaceName());
	Bold(row.flags.boldNotNull ? row.Bold() : col.flags.boldNotNull ? col.Bold() : grid.Bold());
	FontHeight(row.flags.heightNotNull ? row.FontHeight() : col.flags.heightNotNull ? col.FontHeight() : grid.FontHeight());
	FontWidth(row.flags.widthNotNull ? row.FontWidth() : col.flags.widthNotNull ? col.FontWidth() : grid.FontWidth());
	Underline(row.flags.underlineNotNull ? row.Underline() : col.flags.underlineNotNull ? col.Underline() : grid.Underline());
	Italic(row.flags.italicNotNull ? row.Italic() : col.flags.italicNotNull ? col.Italic() : grid.Italic());
	Strikeout(row.flags.strikeoutNotNull ? row.Strikeout() : col.flags.strikeoutNotNull ? col.Strikeout() : grid.Strikeout());
}

END_NAMESPACE
