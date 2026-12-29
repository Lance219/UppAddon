#include "ReportPreview.h"

NAMESPACE_UPP

ReportPreviewCtrl::PageCanvas::PageCanvas(ReportPreviewCtrl& owner)
	: owner(owner)
{
	AddFrame(sb);
	sb.WhenScroll = [this] { Refresh(); };
	sb.SetLine(DPI(32));
}

Size ReportPreviewCtrl::PageCanvas::ComputeScaledPageSize() const
{
	Size pg = owner.document.GetPageSize();
	if(pg.cx <= 0 || pg.cy <= 0)
		return Size(0, 0);

	Size view = GetSize();
	const int pad = DPI(24);
	int availW = max(DPI(100), view.cx - pad * 2);
	int availH = max(DPI(100), view.cy - pad * 2);

	double scale = 1.0;
	// Screen reference: 96 DPI (scaled by U++ DPI factor) vs 600 DPI virtual device
	double base100 = (96.0 * (double)DPI(100) / 100.0) / (double)ReportEz::DPI_UNIT;

	switch(owner.zoomMode) {
	case ZOOM_FIT_WIDTH:
		scale = (double)availW / (double)pg.cx;
		break;
	case ZOOM_FIT_PAGE:
		scale = min((double)availW / (double)pg.cx, (double)availH / (double)pg.cy);
		break;
	case ZOOM_75:  scale = base100 * 0.75; break;
	case ZOOM_100: scale = base100 * 1.00; break;
	case ZOOM_125: scale = base100 * 1.25; break;
	case ZOOM_150: scale = base100 * 1.50; break;
	default:       scale = base100; break;
	}
	scale = clamp(scale, 0.05, 4.0);
	return Size(max(1, int(pg.cx * scale + 0.5)), max(1, int(pg.cy * scale + 0.5)));
}

void ReportPreviewCtrl::PageCanvas::SyncScrollbars()
{
	Size view = GetSize();
	if(!owner.HasDocument()) {
		sb.SetTotal(0, 0);
		sb.SetPage(view);
		Refresh();
		return;
	}
	const int pad = DPI(24);
	Size sz = ComputeScaledPageSize();
	sb.SetTotal(sz.cx + pad * 2, sz.cy + pad * 2);
	sb.SetPage(view);
	Refresh();
}

void ReportPreviewCtrl::PageCanvas::Layout()
{
	SyncScrollbars();
}

void ReportPreviewCtrl::PageCanvas::MouseWheel(Point, int zdelta, dword keyflags)
{
	if(keyflags & K_CTRL) {
		int z = owner.zoomMode;
		if(zdelta > 0 && z < ZOOM_150)
			owner.SetZoomMode(z + 1);
		else if(zdelta < 0 && z > ZOOM_FIT_WIDTH)
			owner.SetZoomMode(z - 1);
		return;
	}
	sb.WheelY(zdelta);
}

void ReportPreviewCtrl::PageCanvas::Paint(Draw& w)
{
	Size view = GetSize();
	w.DrawRect(view, Color(216, 220, 226));

	if(!owner.HasDocument()) {
		String msg = t_("No report generated.");
		Size ts = GetTextSize(msg, StdFont());
		w.DrawText((view.cx - ts.cx) / 2, (view.cy - ts.cy) / 2, msg, StdFont(), SColorDisabled());
		return;
	}

	const int pad = DPI(24);
	Size sz = ComputeScaledPageSize();
	Point off = sb;

	int x = (sz.cx + pad * 2 < view.cx) ? (view.cx - sz.cx) / 2 : (pad - off.x);
	int y = (sz.cy + pad * 2 < view.cy) ? (view.cy - sz.cy) / 2 : (pad - off.y);

	Rect pageRect(x, y, x + sz.cx, y + sz.cy);

	// Subtle drop shadow + border
	int sh = DPI(4);
	w.DrawRect(pageRect.left + sh, pageRect.top + sh, pageRect.Width(), pageRect.Height(),
	           Color(170, 176, 184));
	w.DrawRect(pageRect, White());
	w.DrawDrawing(pageRect, owner.document.GetPageDrawing(owner.curPage));
	DrawFrame(w, pageRect, Color(140, 146, 154));
}

// ---- ReportPreviewCtrl ----

ReportPreviewCtrl::ReportPreviewCtrl()
	: canvas(*this)
{
	SizePos();
	const int tbH = max(DPI(32), StdFont().GetCy() + DPI(12));
	const int bh  = max(DPI(24), StdFont().GetCy() + DPI(6));
	const int top = (tbH - bh) / 2;

	Add(toolbar.HSizePos(0, 0).TopPos(0, tbH));
	Add(canvas.HSizePos(0, 0).VSizePos(tbH, 0));
	canvas.SetFrame(InsetFrame());

	int x = DPI(6);
	toolbar.Add(btnFirst.SetLabel("|<").LeftPos(x, DPI(32)).TopPos(top, bh)); x += DPI(35);
	toolbar.Add(btnPrev.SetLabel("<").LeftPos(x, DPI(32)).TopPos(top, bh));   x += DPI(38);
	toolbar.Add(lblPage.SetAlign(ALIGN_CENTER).LeftPos(x, DPI(96)).TopPos(top, bh)); x += DPI(100);
	toolbar.Add(btnNext.SetLabel(">").LeftPos(x, DPI(32)).TopPos(top, bh));   x += DPI(35);
	toolbar.Add(btnLast.SetLabel(">|").LeftPos(x, DPI(32)).TopPos(top, bh));  x += DPI(48);

	toolbar.Add(lblZoom.SetLabel(t_("Zoom:")).SetAlign(ALIGN_RIGHT).LeftPos(x, DPI(44)).TopPos(top, bh)); x += DPI(48);
	dlZoom.Add(ZOOM_FIT_WIDTH, t_("Fit Width"))
	      .Add(ZOOM_FIT_PAGE,  t_("Fit Page"))
	      .Add(ZOOM_75,        "75%")
	      .Add(ZOOM_100,       "100%")
	      .Add(ZOOM_125,       "125%")
	      .Add(ZOOM_150,       "150%");
	dlZoom <<= ZOOM_FIT_WIDTH;
	toolbar.Add(dlZoom.LeftPos(x, DPI(105)).TopPos(top, bh));

	toolbar.Add(btnPrint.SetLabel(t_("Print...")).RightPos(DPI(104), DPI(90)).TopPos(top, bh));
	toolbar.Add(btnPdf.SetLabel(t_("Save PDF...")).RightPos(DPI(6), DPI(92)).TopPos(top, bh));

	btnFirst.WhenPush = [this] { GoToPage(0); };
	btnPrev.WhenPush  = [this] { GoToPage(curPage - 1); };
	btnNext.WhenPush  = [this] { GoToPage(curPage + 1); };
	btnLast.WhenPush  = [this] { GoToPage(document.GetPageCount() - 1); };
	dlZoom.WhenAction = [this] { SetZoomMode((int)~dlZoom); };
	btnPrint.WhenPush = [this] { PrintDocument(); };
	btnPdf.WhenPush   = [this] { ExportPdf(); };

	SyncControls();
}

void ReportPreviewCtrl::SetDocument(ReportEz::Document&& doc)
{
	document = std::move(doc);
	curPage  = 0;
	SyncControls();
	canvas.SyncScrollbars();
}

void ReportPreviewCtrl::Clear()
{
	document.Clear();
	curPage = 0;
	SyncControls();
	canvas.SyncScrollbars();
}

void ReportPreviewCtrl::GoToPage(int pageIndex)
{
	int cnt = document.GetPageCount();
	if(cnt <= 0) {
		curPage = 0;
	}
	else {
		curPage = clamp(pageIndex, 0, cnt - 1);
	}
	SyncControls();
	canvas.SyncScrollbars();
}

void ReportPreviewCtrl::SetZoomMode(int mode)
{
	zoomMode = clamp(mode, (int)ZOOM_FIT_WIDTH, (int)ZOOM_150);
	dlZoom <<= zoomMode;
	canvas.SyncScrollbars();
}

void ReportPreviewCtrl::SyncControls()
{
	int cnt = document.GetPageCount();
	bool has = cnt > 0;
	btnFirst.Enable(has && curPage > 0);
	btnPrev.Enable(has && curPage > 0);
	btnNext.Enable(has && curPage + 1 < cnt);
	btnLast.Enable(has && curPage + 1 < cnt);
	btnPrint.Enable(has);
	btnPdf.Enable(has);
	lblPage.SetLabel(has ? Format(t_("Page %d / %d"), curPage + 1, cnt) : String(t_("No pages")));
}

void ReportPreviewCtrl::PrintDocument()
{
	if(!HasDocument())
		return;
	PrinterJob pd;
	Size sz = document.GetPageSize();
	if(sz.cx > sz.cy)
		pd.Landscape(true);
	if(pd.Execute())
		document.Print(pd);
}

void ReportPreviewCtrl::ExportPdf()
{
	if(!HasDocument())
		return;
	FileSel fs;
	fs.Type(t_("PDF files"), "*.pdf").AllFilesType().DefaultExt("pdf");
	if(!fs.ExecuteSaveAs(t_("Export Report to PDF")))
		return;
	if(!SaveFile(~fs, document.ToPdf()))
		Exclamation(t_("Failed to save PDF file."));
}

END_UPP_NAMESPACE
