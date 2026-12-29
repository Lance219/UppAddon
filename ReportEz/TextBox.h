#pragma once

#include "ReportEz.h"
#include <Draw/Draw.h>

NAMESPACE_UPP

// For ReportEz, we use a virtual 600-DPI coordinate device.
class TextBox : public ReportEz::Item {
	enum { LEFT, TOP, BOTTOM, RIGHT, CENTER };

public:
	TextBox();
	TextBox(const TextBox&) = default;
	TextBox& operator=(const TextBox&) = default;

	TextBox& Rect(const Upp::Rect& r)
	{
		rect = r;
		return *this;
	}
	TextBox& Rect(int left, int top, int right, int bottom)
	{
		rect.left = left;
		rect.top = top;
		rect.right = right;
		rect.bottom = bottom;
		return *this;
	}
	TextBox& Rect(int left, int top, Size sz)
	{
		rect.left = left;
		rect.top = top;
		rect.right = rect.left + sz.cx;
		rect.bottom = rect.top + sz.cy;
		return *this;
	}
	TextBox& Left(int pos)          { rect.left = pos; return *this; }
	TextBox& LeftInInch(float pos)  { return Left(InchToPixel(pos)); }
	TextBox& LeftInMM(float pos)    { return Left(InchToPixel(pos / 25.4f)); }
	TextBox& Top(int pos)           { rect.top = pos; return *this; }
	TextBox& TopInInch(float pos)   { return Top(InchToPixel(pos)); }
	TextBox& TopInMM(float pos)     { return Top(InchToPixel(pos / 25.4f)); }
	TextBox& Right(int pos)         { rect.right = pos; return *this; }
	TextBox& RightInInch(float pos) { return Right(InchToPixel(pos)); }
	TextBox& RightInMM(float pos)   { return Right(InchToPixel(pos / 25.4f)); }
	TextBox& Bottom(int pos)        { rect.bottom = pos; return *this; }
	TextBox& BottomInInch(float pos){ return Bottom(InchToPixel(pos)); }
	TextBox& BottomInMM(float pos)  { return Bottom(InchToPixel(pos / 25.4f)); }

	const Upp::Rect& GetRect() const { return rect; }
	Upp::Rect&       GetRect()       { return rect; }

	TextBox& MarginLeft(int m)   { margin[LEFT] = m; return *this; }
	TextBox& MarginTop(int m)    { margin[TOP] = m; return *this; }
	TextBox& MarginRight(int m)  { margin[RIGHT] = m; return *this; }
	TextBox& MarginBottom(int m) { margin[BOTTOM] = m; return *this; }
	TextBox& Margin(int m)
	{
		margin[LEFT] = margin[TOP] = margin[BOTTOM] = margin[RIGHT] = m;
		return *this;
	}

	TextBox& AlignTopLeft()         { align = 0; return *this; }
	TextBox& AlignTopRight()        { align = 1; return *this; }
	TextBox& AlignTopCenter()       { align = 2; return *this; }
	TextBox& AlignTopJustified()    { align = 3; return *this; }
	TextBox& AlignBottomLeft()      { align = 4 + 0; return *this; }
	TextBox& AlignBottomRight()     { align = 4 + 1; return *this; }
	TextBox& AlignBottomCenter()    { align = 4 + 2; return *this; }
	TextBox& AlignBottomJustified() { align = 4 + 3; return *this; }
	TextBox& AlignCenterLeft()      { align = 8 + 0; return *this; }
	TextBox& AlignCenterRight()     { align = 8 + 1; return *this; }
	TextBox& AlignCenterCenter()    { align = 8 + 2; return *this; }
	TextBox& AlignCenterJustified() { align = 8 + 3; return *this; }

	TextBox& Text(const String& s)
	{
		text = s;
		return *this;
	}
	TextBox& Text(String&& s)
	{
		text = std::move(s);
		return *this;
	}
	TextBox& SetFont(Font f)
	{
		font = f;
		font.Height(f.GetHeight() * 600 / 72);
		return *this;
	}
	TextBox& Bold(bool bold = true)
	{
		font.Bold(bold);
		return *this;
	}
	TextBox& Italic(bool italic = true)
	{
		font.Italic(italic);
		return *this;
	}
	TextBox& FontHeight(int pt)
	{
		font.Height((pt * 600 + 36) / 72);
		return *this;
	}
	TextBox& Ink(Upp::Color c)   { inkColor = c; return *this; }
	TextBox& Paper(Upp::Color c) { paperColor = c; return *this; }
	TextBox& Wrap(bool w = true) { wordWrap = w; return *this; }

	Font GetFont() const { return Font(font).Height(font.GetHeight() * 72 / 600); }

	void Draw(Upp::Draw& w) const override;
	Upp::Rect GetBoundRect() const override { return rect; }
	One<ReportEz::Item> Clone() const override;

private:
	static int InchToPixel(float inch) { return int(inch * 600 + (inch >= 0.0f ? 0.5f : -0.5f)); }
	Vector<String> SplitWrappedLines(int maxWidth) const;

private:
	Upp::Rect  rect;
	int        margin[4];
	int        align;
	Font       font;
	Upp::Color inkColor = Black();
	Upp::Color paperColor = Null;
	bool       wordWrap = false;
	String     text;
};

END_UPP_NAMESPACE
