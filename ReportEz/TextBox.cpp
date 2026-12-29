#include "TextBox.h"

NAMESPACE_UPP

TextBox::TextBox()
	: rect(0, 0, 0, 0), margin{}, align(0), font(StdFont()),
	  inkColor(Black()), paperColor(Null), wordWrap(false)
{
}

One<ReportEz::Item> TextBox::Clone() const
{
	One<ReportEz::Item> p;
	p.Create<TextBox>(*this);
	return p;
}

Vector<String> TextBox::SplitWrappedLines(int maxWidth) const
{
	Vector<String> out;
	if(text.IsEmpty())
		return out;

	Vector<String> paras = Split(text, '\n', false);
	for(const String& para : paras) {
		if(!wordWrap || maxWidth <= 0) {
			out.Add(para);
			continue;
		}
		if(GetTextSize(para, font).cx <= maxWidth) {
			out.Add(para);
			continue;
		}
		Vector<String> words = Split(para, ' ', true);
		String line;
		for(const String& w : words) {
			String cand = line.IsEmpty() ? w : (line + " " + w);
			if(!line.IsEmpty() && GetTextSize(cand, font).cx > maxWidth) {
				out.Add(line);
				line = w;
			}
			else {
				line = cand;
			}
		}
		if(!line.IsEmpty() || words.IsEmpty())
			out.Add(line);
	}
	return out;
}

void TextBox::Draw(Upp::Draw& w) const
{
	if(!IsNull(paperColor) && rect.Width() > 0 && rect.Height() > 0)
		w.DrawRect(rect, paperColor);

	Upp::Rect r = rect;
	r.left   += margin[LEFT];
	r.top    += margin[TOP];
	r.bottom -= margin[BOTTOM];
	r.right  -= margin[RIGHT];
	if(r.left >= r.right || r.top >= r.bottom)
		return;

	w.Clipoff(r.left, r.top, r.Width(), r.Height());

	if(!wordWrap && text.Find('\n') < 0) {
		Size sz = GetTextSize(text, font);
		int x = 0, y = 0;
		switch(align & 0x3) {
		case 1: x = r.Width() - sz.cx; break;
		case 2: x = (r.Width() - sz.cx) / 2; break;
		default: break;
		}
		switch(align & 0xC) {
		case 4: y = r.Height() - sz.cy; break;
		case 8: y = (r.Height() - sz.cy) / 2; break;
		default: break;
		}
		w.DrawText(x, y, text, font, inkColor);
	}
	else {
		Vector<String> lines = SplitWrappedLines(r.Width());
		int lineH = max(1, font.GetCy());
		int totalH = lines.GetCount() * lineH;
		int y = 0;
		switch(align & 0xC) {
		case 4: y = r.Height() - totalH; break;
		case 8: y = (r.Height() - totalH) / 2; break;
		default: break;
		}
		for(const String& ln : lines) {
			Size sz = GetTextSize(ln, font);
			int x = 0;
			switch(align & 0x3) {
			case 1: x = r.Width() - sz.cx; break;
			case 2: x = (r.Width() - sz.cx) / 2; break;
			default: break;
			}
			w.DrawText(x, y, ln, font, inkColor);
			y += lineH;
		}
	}

	w.End();
}

END_UPP_NAMESPACE
