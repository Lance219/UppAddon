#pragma once

#include <Draw/Draw.h>

NAMESPACE_UPP

class TextBox;

// ReportEz: 600-DPI virtual coordinate reporting engine (Stage 0 foundation for
// Crystal-Reports-style banded reports, print, PDF export, and screen preview).
class ReportEz
{
public:
	static constexpr int DPI_UNIT = 600;
	static inline int Inch(double v) { return int(v * DPI_UNIT + (v >= 0 ? 0.5 : -0.5)); }
	static inline int MM(double v)   { return Inch(v / 25.4); }

	// Accounting number formatter: 1234.5 -> "1,234.50", -1234.5 -> "(1,234.50)"
	static String FormatAccounting(double val, int decimals = 2, bool blankZero = false);
	static String FormatPercent(double val, int decimals = 1);

	enum { LEFT, TOP, BOTTOM, RIGHT };

	ReportEz();

	class Item
	{
	public:
		virtual ~Item() = default;
		virtual void Draw(Upp::Draw& w) const = 0;
		virtual Rect GetBoundRect() const = 0;
		virtual One<Item> Clone() const { return One<Item>(); }
	};

	class Line : public Item
	{
	public:
		Line() : width(3), color(Black()) {}
		Line(int x1, int y1, int x2, int y2, int width, Upp::Color color = Black())
			: x1(x1), y1(y1), x2(x2), y2(y2), width(width), color(color)
		{
		}
		Line(const Point& p1, const Point& p2, int width)
			: x1(p1.x), y1(p1.y), x2(p2.x), y2(p2.y), width(width), color(Black())
		{
		}

		Line& Vert(int x, int y, int len)           { return Set(x, y, x, y + len); }
		Line& VertInInch(float x, float y, float l) { return Vert(Inch(x), Inch(y), Inch(l)); }
		Line& Horz(int x, int y, int len)           { return Set(x, y, x + len, y); }
		Line& HorzInInch(float x, float y, float l) { return Horz(Inch(x), Inch(y), Inch(l)); }
		Line& Width(int w)                          { width = w; return *this; }
		Line& WidthInInch(float w)                  { return Width(Inch(w)); }
		Line& Color(Upp::Color c)                   { color = c; return *this; }
		Line& Double(bool dbl = true, int gap = 16) { isDouble = dbl; doubleGap = gap; return *this; }

		void Draw(Upp::Draw& w) const override;
		Rect GetBoundRect() const override;
		One<Item> Clone() const override;

	private:
		int        x1 = 0, y1 = 0, x2 = 0, y2 = 0;
		int        width = 3;
		Upp::Color color;
		bool       isDouble = false;
		int        doubleGap = 16;

		Line& Set(int ax1, int ay1, int ax2, int ay2)
		{
			x1 = ax1; y1 = ay1; x2 = ax2; y2 = ay2;
			return *this;
		}
	};

	class Box : public Item
	{
	public:
		Box() = default;
		Box(const Upp::Rect& r, Upp::Color fill, Upp::Color border = Null, int borderWidth = 0)
			: rect(r), fillColor(fill), borderColor(border), borderWidth(borderWidth)
		{
		}

		Box& Rect(const Upp::Rect& r)          { rect = r; return *this; }
		Box& Rect(int l, int t, int r, int b)  { rect = Upp::Rect(l, t, r, b); return *this; }
		Box& Fill(Upp::Color c)                { fillColor = c; return *this; }
		Box& Border(Upp::Color c, int w = 4)   { borderColor = c; borderWidth = w; return *this; }

		void Draw(Upp::Draw& w) const override;
		Upp::Rect GetBoundRect() const override { return rect; }
		One<Item> Clone() const override;

	private:
		Upp::Rect  rect = Upp::Rect(0, 0, 0, 0);
		Upp::Color fillColor = Null;
		Upp::Color borderColor = Null;
		int        borderWidth = 0;
	};

	// Band: a horizontal slice of positioned Items (Header, Footer, Group, Detail).
	class Band : public Moveable<Band>
	{
	public:
		Band() = default;
		Band(Band&&) = default;
		Band& operator=(Band&&) = default;

		Band& SetHeight(int h)           { explicitHeight = h; return *this; }
		Band& KeepWithNext(bool v = true){ keepWithNext = v; return *this; }
		Band& PageBreakBefore(bool v = true) { pageBreakBefore = v; return *this; }

		TextBox& AddText();
		Line&    AddLine();
		Box&     AddBox();

		int  GetHeight() const;
		bool IsKeepWithNext() const      { return keepWithNext; }
		bool IsPageBreakBefore() const   { return pageBreakBefore; }
		bool IsEmpty() const             { return items.IsEmpty() && explicitHeight <= 0; }

		void Draw(Upp::Draw& w) const;
		Band Clone() const;

	private:
		int         explicitHeight = 0;
		bool        keepWithNext = false;
		bool        pageBreakBefore = false;
		Array<Item> items;
	};

	// Two-pass rendered document of 600-DPI vector pages (screen preview, print, PDF).
	class Document
	{
	public:
		Document() = default;
		Document(Document&&) = default;
		Document& operator=(Document&&) = default;

		void Clear();
		int  GetPageCount() const { return pages.GetCount(); }
		Size GetPageSize() const  { return pageSize; }

		const Drawing& GetPageDrawing(int index) const { return pages[index]; }

		// Replay all pages to PrinterJob or PdfDraw (automatically scales to target page size).
		void Print(Upp::Draw& w) const;

		// Build a PdfDraw document in memory and return raw PDF bytes.
		String ToPdf() const;

	private:
		friend class ReportEz;
		Size            pageSize = Size(Inch(8.5), Inch(11.0));
		Vector<Drawing> pages;
	};

	// Page setup
	ReportEz& LetterPortrait();
	ReportEz& LetterLandscape();
	ReportEz& SetPageSize(int w, int h);
	ReportEz& SetMargins(int left, int top, int right, int bottom);
	ReportEz& SetMarginsInInch(double left, double top, double right, double bottom);

	Size GetPageSize() const      { return pageSize; }
	Size GetPrintAreaSize() const;
	int  GetMargin(int side) const { return margin[side]; }

	// Header / Footer / Repeating Column Header / Body Bands
	using HeaderFooterFn = Function<void(Band&, int pageNo, int pageCount)>;

	ReportEz& SetPageHeader(HeaderFooterFn fn)       { pageHeaderFn = std::move(fn); return *this; }
	ReportEz& SetPageFooter(HeaderFooterFn fn)       { pageFooterFn = std::move(fn); return *this; }
	ReportEz& SetRepeatingHeader(Band&& band)        { repeatingHeader = std::move(band); return *this; }
	Band&     AddBand();

	void ClearBands();

	// Two-pass build: Pass 1 paginates bands & resolves total page count;
	// Pass 2 renders each page (including exact "Page X of N" headers/footers) to vector Drawing.
	Document Build() const;

private:
	Size            pageSize = Size(Inch(8.5), Inch(11.0));
	int             margin[4];
	HeaderFooterFn  pageHeaderFn;
	HeaderFooterFn  pageFooterFn;
	Band            repeatingHeader;
	Array<Band>     bands;
};

END_UPP_NAMESPACE
