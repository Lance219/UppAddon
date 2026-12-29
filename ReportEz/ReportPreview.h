#pragma once

#include <CtrlLib/CtrlLib.h>
#include "ReportEz.h"

NAMESPACE_UPP

// Reusable paginated print-preview widget for ReportEz::Document.
class ReportPreviewCtrl : public ParentCtrl {
public:
	ReportPreviewCtrl();

	void SetDocument(ReportEz::Document&& doc);
	void Clear();

	const ReportEz::Document& GetDocument() const { return document; }
	bool HasDocument() const { return document.GetPageCount() > 0; }

	void GoToPage(int pageIndex);
	void SetZoomMode(int mode);

	void PrintDocument();
	void ExportPdf();

private:
	enum ZoomMode {
		ZOOM_FIT_WIDTH = 0,
		ZOOM_FIT_PAGE  = 1,
		ZOOM_75        = 2,
		ZOOM_100       = 3,
		ZOOM_125       = 4,
		ZOOM_150       = 5,
	};

	class PageCanvas : public Ctrl {
	public:
		PageCanvas(ReportPreviewCtrl& owner);
		void Paint(Draw& w) override;
		void Layout() override;
		void MouseWheel(Point p, int zdelta, dword keyflags) override;
		void SyncScrollbars();

	private:
		ReportPreviewCtrl& owner;
		ScrollBars         sb;
		Size               ComputeScaledPageSize() const;
	};

	void SyncControls();

	ParentCtrl toolbar;
	Button     btnFirst, btnPrev, btnNext, btnLast;
	Label      lblPage;
	Label      lblZoom;
	DropList   dlZoom;
	Button     btnPrint, btnPdf;

	PageCanvas canvas;

	ReportEz::Document document;
	int curPage  = 0;
	int zoomMode = ZOOM_FIT_WIDTH;
};

END_UPP_NAMESPACE
