#include "ReportEz.h"
#include "TextBox.h"
#include <PdfDraw/PdfDraw.h>
#include <cmath>

NAMESPACE_UPP

String ReportEz::FormatAccounting(double val, int decimals, bool blankZero)
{
	if(IsNull(val) || std::isnan(val) || std::isinf(val))
		return String();
	decimals = clamp(decimals, 0, 10);

	double scale = std::pow(10.0, decimals);
	if(std::fabs(val) < 1e15) {
		val = std::round(val * scale) / scale;
	}
	if(std::fabs(val) < 0.5 / scale) {
		if(blankZero)
			return String();
		val = 0.0;
	}
	bool neg = val < 0.0;
	double av = std::fabs(val);
	String raw = Format(String().Cat() << "%." << decimals << "f", av);

	bool allZero = true;
	for(int i = 0; i < raw.GetCount(); ++i) {
		if(raw[i] >= '1' && raw[i] <= '9') {
			allZero = false;
			break;
		}
	}
	if(allZero) {
		if(blankZero)
			return String();
		neg = false;
	}

	int dot = raw.Find('.');
	String intPart = dot >= 0 ? raw.Left(dot) : raw;
	String fracPart = dot >= 0 ? raw.Mid(dot) : String();

	String grouped;
	int n = intPart.GetCount();
	for(int i = 0; i < n; ++i) {
		if(i > 0 && (n - i) % 3 == 0)
			grouped.Cat(',');
		grouped.Cat(intPart[i]);
	}

	String out;
	if(neg)
		out << '(' << grouped << fracPart << ')';
	else
		out << grouped << fracPart;
	return out;
}

String ReportEz::FormatPercent(double val, int decimals)
{
	if(IsNull(val) || std::isnan(val) || std::isinf(val))
		return String();
	decimals = clamp(decimals, 0, 10);
	double scale = std::pow(10.0, decimals);
	if(std::fabs(val) < 1e15)
		val = std::round(val * scale) / scale;
	if(std::fabs(val) < 0.5 / scale)
		val = 0.0;
	return Format(String().Cat() << "%." << decimals << "f%%", val);
}

ReportEz::ReportEz()
{
	LetterPortrait();
	SetMarginsInInch(0.6, 0.55, 0.6, 0.55);
}

// ---- Line ----

void ReportEz::Line::Draw(Upp::Draw& w) const
{
	w.DrawLine(x1, y1, x2, y2, width, color);
	if(isDouble) {
		if(abs(y2 - y1) <= abs(x2 - x1))
			w.DrawLine(x1, y1 + doubleGap, x2, y2 + doubleGap, width, color);
		else
			w.DrawLine(x1 + doubleGap, y1, x2 + doubleGap, y2, width, color);
	}
}

Rect ReportEz::Line::GetBoundRect() const
{
	Rect r(x1, y1, x2, y2);
	if(r.left > r.right)
		Swap(r.left, r.right);
	if(r.top > r.bottom)
		Swap(r.top, r.bottom);
	if(isDouble) {
		if(abs(y2 - y1) <= abs(x2 - x1))
			r.bottom += doubleGap + width;
		else
			r.right += doubleGap + width;
	}
	else {
		r.bottom += width;
	}
	return r;
}

One<ReportEz::Item> ReportEz::Line::Clone() const
{
	One<Item> p;
	p.Create<Line>(*this);
	return p;
}

// ---- Box ----

void ReportEz::Box::Draw(Upp::Draw& w) const
{
	if(rect.Width() <= 0 || rect.Height() <= 0)
		return;
	if(!IsNull(fillColor))
		w.DrawRect(rect, fillColor);
	if(!IsNull(borderColor) && borderWidth > 0) {
		w.DrawLine(rect.left,  rect.top,    rect.right, rect.top,    borderWidth, borderColor);
		w.DrawLine(rect.left,  rect.bottom, rect.right, rect.bottom, borderWidth, borderColor);
		w.DrawLine(rect.left,  rect.top,    rect.left,  rect.bottom, borderWidth, borderColor);
		w.DrawLine(rect.right, rect.top,    rect.right, rect.bottom, borderWidth, borderColor);
	}
}

One<ReportEz::Item> ReportEz::Box::Clone() const
{
	One<Item> p;
	p.Create<Box>(*this);
	return p;
}

// ---- Band ----

TextBox& ReportEz::Band::AddText()
{
	return items.Create<TextBox>();
}

ReportEz::Line& ReportEz::Band::AddLine()
{
	return items.Create<Line>();
}

ReportEz::Box& ReportEz::Band::AddBox()
{
	return items.Create<Box>();
}

int ReportEz::Band::GetHeight() const
{
	int h = explicitHeight;
	for(int i = 0; i < items.GetCount(); ++i) {
		Rect r = items[i].GetBoundRect();
		if(r.bottom > h)
			h = r.bottom;
	}
	return max(0, h);
}

void ReportEz::Band::Draw(Upp::Draw& w) const
{
	for(int i = 0; i < items.GetCount(); ++i)
		items[i].Draw(w);
}

ReportEz::Band ReportEz::Band::Clone() const
{
	Band out;
	out.explicitHeight  = explicitHeight;
	out.keepWithNext    = keepWithNext;
	out.pageBreakBefore = pageBreakBefore;
	out.items.Reserve(items.GetCount());
	for(int i = 0; i < items.GetCount(); ++i) {
		One<Item> c = items[i].Clone();
		if(c)
			out.items.Add(c.Detach());
	}
	return out;
}

// ---- Document ----

void ReportEz::Document::Clear()
{
	pages.Clear();
}

void ReportEz::Document::Print(Upp::Draw& w) const
{
	Size dst = w.GetPageSize();
	if(dst.cx <= 0 || dst.cy <= 0)
		dst = pageSize;
	Rect target(0, 0, dst.cx, dst.cy);
	if(pageSize.cx > 0 && pageSize.cy > 0) {
		double sx = (double)dst.cx / (double)pageSize.cx;
		double sy = (double)dst.cy / (double)pageSize.cy;
		double s = min(sx, sy);
		int tw = max(1, int(pageSize.cx * s + 0.5));
		int th = max(1, int(pageSize.cy * s + 0.5));
		target = RectC((dst.cx - tw) / 2, (dst.cy - th) / 2, tw, th);
	}
	for(int i = 0; i < pages.GetCount(); ++i) {
		w.StartPage();
		w.DrawDrawing(target, pages[i]);
		w.EndPage();
	}
}

String ReportEz::Document::ToPdf() const
{
	PdfDraw pdf(pageSize);
	Print(pdf);
	return pdf.Finish();
}

// ---- ReportEz Page Setup & Two-Pass Builder ----

ReportEz& ReportEz::LetterPortrait()
{
	pageSize = Size(Inch(8.5), Inch(11.0));
	return *this;
}

ReportEz& ReportEz::LetterLandscape()
{
	pageSize = Size(Inch(11.0), Inch(8.5));
	return *this;
}

ReportEz& ReportEz::SetPageSize(int w, int h)
{
	pageSize = Size(max(600, w), max(600, h));
	return *this;
}

ReportEz& ReportEz::SetMargins(int left, int top, int right, int bottom)
{
	margin[LEFT]   = max(0, left);
	margin[TOP]    = max(0, top);
	margin[RIGHT]  = max(0, right);
	margin[BOTTOM] = max(0, bottom);
	return *this;
}

ReportEz& ReportEz::SetMarginsInInch(double left, double top, double right, double bottom)
{
	return SetMargins(Inch(left), Inch(top), Inch(right), Inch(bottom));
}

Size ReportEz::GetPrintAreaSize() const
{
	return Size(max(100, pageSize.cx - margin[LEFT] - margin[RIGHT]),
	            max(100, pageSize.cy - margin[TOP] - margin[BOTTOM]));
}

ReportEz::Band& ReportEz::AddBand()
{
	return bands.Add();
}

void ReportEz::ClearBands()
{
	bands.Clear();
}

ReportEz::Document ReportEz::Build() const
{
	Document doc;
	doc.pageSize = pageSize;

	const Size area = GetPrintAreaSize();

	// Measure header/footer heights using a probe call (page 1 of 1).
	auto measureHeader = [&](int pageNo, int pageCount) -> int {
		if(!pageHeaderFn)
			return 0;
		Band b;
		pageHeaderFn(b, pageNo, pageCount);
		return b.GetHeight();
	};
	auto measureFooter = [&](int pageNo, int pageCount) -> int {
		if(!pageFooterFn)
			return 0;
		Band b;
		pageFooterFn(b, pageNo, pageCount);
		return b.GetHeight();
	};

	const int repHeaderH = repeatingHeader.IsEmpty() ? 0 : repeatingHeader.GetHeight();
	const int footerH    = measureFooter(1, 1);

	// Pass 1: paginate body band indices into pages, honoring PageBreakBefore & KeepWithNext.
	struct PagePlan : public Moveable<PagePlan> {
		Vector<int> bandIndices;
		int         headerH = 0;
	};
	Vector<PagePlan> plans;

	auto startNewPage = [&]() -> int {
		int pno = plans.GetCount() + 1;
		PagePlan& pp = plans.Add();
		pp.headerH = measureHeader(pno, max(pno, 1));
		return pp.headerH + repHeaderH;
	};

	int curY = startNewPage();
	const int bodyLimitY = max(curY + 100, area.cy - footerH);

	for(int i = 0; i < bands.GetCount(); ++i) {
		const Band& b = bands[i];
		int bh = b.GetHeight();

		// Compute keep-with-next lookahead height (capped so an overly tall chain doesn't infinite-loop)
		int groupH = bh;
		if(b.IsKeepWithNext()) {
			int j = i;
			while(j + 1 < bands.GetCount() && bands[j].IsKeepWithNext()) {
				++j;
				groupH += bands[j].GetHeight();
				if(groupH > (bodyLimitY - (plans.Top().headerH + repHeaderH)) / 2)
					break;
			}
		}

		bool hasItemsOnPage = !plans.Top().bandIndices.IsEmpty();
		bool forceBreak = hasItemsOnPage && b.IsPageBreakBefore();
		bool overflow   = hasItemsOnPage && (curY + groupH > bodyLimitY);

		if(forceBreak || overflow) {
			curY = startNewPage();
		}

		plans.Top().bandIndices.Add(i);
		curY += bh;
	}

	const int totalPages = max(1, plans.GetCount());

	// Pass 2: render every page into a crisp 600-DPI vector Drawing with exact pageNo/totalPages.
	doc.pages.Reserve(totalPages);
	for(int p = 0; p < totalPages; ++p) {
		DrawingDraw dw(pageSize);
		dw.DrawRect(0, 0, pageSize.cx, pageSize.cy, White());

		dw.Clipoff(margin[LEFT], margin[TOP], area.cx, area.cy);

		int y = 0;
		if(pageHeaderFn) {
			Band hdr;
			pageHeaderFn(hdr, p + 1, totalPages);
			hdr.Draw(dw);
			y += hdr.GetHeight();
		}

		if(!repeatingHeader.IsEmpty()) {
			dw.Offset(0, y);
			repeatingHeader.Draw(dw);
			dw.End();
			y += repHeaderH;
		}

		if(p < plans.GetCount()) {
			for(int idx : plans[p].bandIndices) {
				const Band& b = bands[idx];
				dw.Offset(0, y);
				b.Draw(dw);
				dw.End();
				y += b.GetHeight();
			}
		}

		if(pageFooterFn) {
			Band ftr;
			pageFooterFn(ftr, p + 1, totalPages);
			int fh = ftr.GetHeight();
			int fy = max(y, area.cy - fh);
			dw.Offset(0, fy);
			ftr.Draw(dw);
			dw.End();
		}

		dw.End(); // Clipoff
		doc.pages.Add(dw.GetResult());
	}

	return doc;
}

END_UPP_NAMESPACE
