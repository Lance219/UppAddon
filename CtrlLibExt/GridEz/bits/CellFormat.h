static constexpr int
	BORDER_NULL   = 0,
	BORDER_NONE   = 1,
	BORDER_SINGLE = 2,
	BORDER_THICK  = 3,
	BORDER_DOUBLE = 4;

static constexpr int
	DEFAULT_COL_WIDTH  = -1,
	DEFAULT_ROW_HEIGHT = -1;

class CellFormat : public Moveable<CellFormat> {
	using Self = CellFormat;

public:
	static constexpr uint8 NULL_METRIC = 0xFF;

	CellFormat();
	CellFormat(std::nullptr_t)
		: paddingLeft(NULL_METRIC), paddingRight(NULL_METRIC),
		  paddingTop(NULL_METRIC), paddingBottom(NULL_METRIC),
		  marginLeft(NULL_METRIC), marginRight(NULL_METRIC),
		  marginTop(NULL_METRIC), marginBottom(NULL_METRIC),
		  bg(Null), fg(Null), bordercolor(Null)
	{
	}

	Upp::Font Font() const { return font; }
	Self&     Font(Upp::Font f) { font = f; return FontSetAll(); }
	Color     Paper() const { return bg; }
	Self&     Paper(Color c) { bg = c; return *this; }
	Color     Ink() const { return fg; }
	Self&     Ink(Color c) { fg = c; return *this; }
	Color     BorderColor() const { return bordercolor; }
	Self&     BorderColor(Color c) { bordercolor = c; return *this; }

	Self& Padding(int value)
	{
		uint8 v = ClampMetric(value);
		paddingLeft = paddingRight = paddingTop = paddingBottom = v;
		return *this;
	}
	Self& PaddingLeft(int value)   { paddingLeft = ClampMetric(value); return *this; }
	Self& PaddingRight(int value)  { paddingRight = ClampMetric(value); return *this; }
	Self& PaddingTop(int value)    { paddingTop = ClampMetric(value); return *this; }
	Self& PaddingBottom(int value) { paddingBottom = ClampMetric(value); return *this; }

	int PaddingLeft() const   { return paddingLeft == NULL_METRIC ? int(Null) : int(paddingLeft); }
	int PaddingRight() const  { return paddingRight == NULL_METRIC ? int(Null) : int(paddingRight); }
	int PaddingTop() const    { return paddingTop == NULL_METRIC ? int(Null) : int(paddingTop); }
	int PaddingBottom() const { return paddingBottom == NULL_METRIC ? int(Null) : int(paddingBottom); }

	Self& Margin(int value)
	{
		uint8 v = ClampMetric(value);
		marginLeft = marginRight = marginTop = marginBottom = v;
		return *this;
	}
	Self& MarginLeft(int value)   { marginLeft = ClampMetric(value); return *this; }
	Self& MarginRight(int value)  { marginRight = ClampMetric(value); return *this; }
	Self& MarginTop(int value)    { marginTop = ClampMetric(value); return *this; }
	Self& MarginBottom(int value) { marginBottom = ClampMetric(value); return *this; }

	int MarginLeft() const   { return marginLeft == NULL_METRIC ? int(Null) : int(marginLeft); }
	int MarginRight() const  { return marginRight == NULL_METRIC ? int(Null) : int(marginRight); }
	int MarginTop() const    { return marginTop == NULL_METRIC ? int(Null) : int(marginTop); }
	int MarginBottom() const { return marginBottom == NULL_METRIC ? int(Null) : int(marginBottom); }

	int   BorderLeft() const   { return int(flags.borderLeft); }
	Self& BorderLeft(int border)   { ASSERT(border >= BORDER_NULL && border <= BORDER_DOUBLE); flags.borderLeft = border; return *this; }
	int   BorderRight() const  { return int(flags.borderRight); }
	Self& BorderRight(int border)  { ASSERT(border >= BORDER_NULL && border <= BORDER_DOUBLE); flags.borderRight = border; return *this; }
	int   BorderTop() const    { return int(flags.borderTop); }
	Self& BorderTop(int border)    { ASSERT(border >= BORDER_NULL && border <= BORDER_DOUBLE); flags.borderTop = border; return *this; }
	int   BorderBottom() const { return int(flags.borderBottom); }
	Self& BorderBottom(int border) { ASSERT(border >= BORDER_NULL && border <= BORDER_DOUBLE); flags.borderBottom = border; return *this; }
	Self& Border(int border)       { ASSERT(border >= BORDER_NULL && border <= BORDER_DOUBLE); flags.Border(border); return *this; }

	int   HorzAlign() const { return int(flags.halign); }
	Self& HorzAlign(int align)
	{
		static_assert(static_cast<int>(Alignment::ALIGN_NULL) == 0);
		ASSERT(align >= ALIGN_NULL && align <= ALIGN_CENTER);
		flags.halign = align;
		return *this;
	}
	int   VertAlign() const { return int(flags.valign); }
	Self& VertAlign(int align)
	{
		static_assert(static_cast<int>(Alignment::ALIGN_NULL) == 0);
		ASSERT(align >= ALIGN_NULL && align <= ALIGN_CENTER);
		flags.valign = align;
		return *this;
	}

	tribool Bold() const { return flags.boldNotNull ? static_cast<tribool>(font.IsBold()) : tribool::Null; }
	Self&   Bold(tribool v)
	{
		if(v == tribool::Null)
			flags.boldNotNull = false;
		else {
			flags.boldNotNull = true;
			font.Bold(static_cast<bool>(v));
		}
		return *this;
	}

	String FaceName() const { return flags.faceNotNull ? font.GetFaceName() : String(Null); }
	Self&  FaceName(String face)
	{
		int n = Font::FindFaceNameIndex(face);
		if(n != -1) {
			font.Face(n);
			flags.faceNotNull = true;
		}
		else {
			flags.faceNotNull = false;
		}
		return *this;
	}

	tribool Underline() const { return flags.underlineNotNull ? static_cast<tribool>(font.IsUnderline()) : tribool::Null; }
	Self&   Underline(tribool v)
	{
		if(v == tribool::Null)
			flags.underlineNotNull = false;
		else {
			flags.underlineNotNull = true;
			font.Underline(static_cast<bool>(v));
		}
		return *this;
	}

	tribool Strikeout() const { return flags.strikeoutNotNull ? static_cast<tribool>(font.IsStrikeout()) : tribool::Null; }
	Self&   Strikeout(tribool v)
	{
		if(v == tribool::Null)
			flags.strikeoutNotNull = false;
		else {
			flags.strikeoutNotNull = true;
			font.Strikeout(static_cast<bool>(v));
		}
		return *this;
	}

	int   FontHeight() const { return flags.heightNotNull ? font.GetHeight() : int(Null); }
	Self& FontHeight(int h)
	{
		if(IsNull(h))
			flags.heightNotNull = false;
		else {
			font.Height(h);
			flags.heightNotNull = true;
		}
		return *this;
	}

	int   FontWidth() const { return flags.widthNotNull ? font.GetWidth() : int(Null); }
	Self& FontWidth(int w)
	{
		if(IsNull(w))
			flags.widthNotNull = false;
		else {
			font.Width(w);
			flags.widthNotNull = true;
		}
		return *this;
	}

	tribool Italic() const { return flags.italicNotNull ? static_cast<tribool>(font.IsItalic()) : tribool::Null; }
	Self&   Italic(tribool v)
	{
		if(v == tribool::Null)
			flags.italicNotNull = false;
		else {
			flags.italicNotNull = true;
			font.Italic(static_cast<bool>(v));
		}
		return *this;
	}

	void  Compose(const CellFormat& row, const CellFormat& col, const CellFormat& grid);
	Self& ClearFont() { return FontClearAll(); }

	bool AllPropertiesSet() const;
	bool NoPropertiesSet() const;
	bool AllFontPropertiesSet() const { return flags.AllFontPropertiesSet(); }
	bool NoFontPropertiesSet() const  { return flags.NoFontPropertiesSet(); }

	bool operator==(const Self& rhs) const;

	static CellFormat&       DefaultCellFormat();
	static const CellFormat& NullCellFormat();

	String ToString() const
	{
		String s;
		using Upp::Format;
		s << "Font:" << FaceName() << ',' << FontHeight() << ',' << FontWidth() << ',' << Bold() << ','
		  << Italic() << ',' << Underline() << ',' << Strikeout() << "; paper:" << bg << "; ink:" << fg
		  << ", line color:" << bordercolor
		  << Format("\npadding:%d,%d,%d,%d", paddingLeft, paddingRight, paddingTop, paddingBottom)
		  << Format("\nborder:%d,%d,%d,%d", int(flags.borderLeft), int(flags.borderRight),
		            int(flags.borderTop), int(flags.borderBottom))
		  << Format("\nalignment:%d,%d", int(flags.halign), int(flags.valign));
		return s;
	}

#include "CellFormatBitfields.h"
	Upp::Font font;
	uint8     paddingLeft, paddingRight, paddingTop, paddingBottom;
	uint8     marginLeft, marginRight, marginTop, marginBottom;
	Color     bg, fg, bordercolor;
	Flags     flags;

private:
	static uint8 ClampMetric(int value)
	{
		if(value < 0 || IsNull(value))
			return NULL_METRIC;
		ASSERT(value <= NULL_METRIC);
		return static_cast<uint8>(value);
	}

	CellFormat& FontSetAll()   { flags.SetAllFontProperties(); return *this; }
	CellFormat& FontClearAll() { flags.ClearAllFontProperties(); return *this; }
};

class GridEz;

struct CellPainter : public CellFormat {
	GridEz* p;
	Draw&   w;
	Ctrl*   ctrl = nullptr;
	String  text;
	Rect    cellrect;
	Rect    visible_rect;
	int64   datarow = -1;
	int     datacol = -1;
	int     col = -1;
	int     row = -1;

	CellPainter(Draw& w, GridEz* p) : CellFormat(nullptr), p(p), w(w) { Clear(); }

	void Clear()
	{
		*static_cast<CellFormat*>(this) = CellFormat(nullptr);
		ctrl = nullptr;
		text.Clear();
	}

	void Paint();
	void DrawBorders();
	bool RequestingData() const { return datacol != -1 && datarow != -1; }
};
