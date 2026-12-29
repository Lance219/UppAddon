#include "Barcode.h"
#include <algorithm>

namespace lz {

using namespace Upp;

void ITF::Prepare() const
{
	DrawingDraw w(1, 1);
	if(!data.IsEmpty()) {
		int h = barRatio;
		Size textSize = GetTextSize(text, font);
		if(!text.IsEmpty())
			h += 2 + textSize.cy;
		int width = std::max(BarcodeWidth(), textSize.cx);
		w.Create(width, h);
		DoDraw(w, width);
	}
	draw.Create<Drawing>() = w;
}

void ITF::SetText(const char* s, int len)
{
	if(!s) {
		data.Clear();
		text.Clear();
		MarkAsDirty();
		return;
	}
	data = len >= 0 ? String(s, len) : String(s);
	for(int i = 0; i < data.GetLength(); ++i) {
		if(data[i] > '9' || data[i] < '0') {
			data.Clear();
			break;
		}
	}
	if(data.GetLength() & 1)
		data = '0' + data;
	text = data;
	MarkAsDirty();
}

ITF& ITF::WideBarWidth(int width)
{
	ASSERT_(width == 2 || width == 3, "the only valid values for ITF wide bar width are 2 and 3");
	if(width != 3)
		width = 2;
	bool t = (width == 3);
	if(truncated != t) {
		truncated = t;
		MarkAsDirty();
	}
	return *this;
}

int ITF::BarcodeWidth() const
{
	int wide = WideBarWidth();
	return data.GetLength() * (3 + 2 * wide) + 8 + (noQuietZone ? 0 : 10);
}

ITF& ITF::AddCheckSum()
{
	if(!data.IsEmpty()) {
		char ck = UpcCheckDigit(data.Begin());
		if(ck != '\0') {
			data << ck;
			if(data.GetLength() & 1)
				data = '0' + data;
			text = data;
			MarkAsDirty();
		}
	}
	return *this;
}

namespace {

struct ItfDrawer {
	ItfDrawer(Draw& d, Color c, int left, int top, int height)
		: l(left), t(top), h(height), c(c), d(d) {}

	int l, t, h;
	Color c;
	Draw& d;

	ItfDrawer& Bar(int width = 1)
	{
		d.DrawRect(l, t, width, h, c);
		l += width;
		return *this;
	}
	ItfDrawer& Blank(int width = 1)
	{
		l += width;
		return *this;
	}
};

constexpr unsigned char stroke_map[10] = {
	(1 << 2) | (1 << 3),
	(1 << 0) | (1 << 4),
	(1 << 1) | (1 << 4),
	(1 << 0) | (1 << 1),
	(1 << 2) | (1 << 4),
	(1 << 0) | (1 << 2),
	(1 << 1) | (1 << 2),
	(1 << 3) | (1 << 4),
	(1 << 0) | (1 << 3),
	(1 << 1) | (1 << 3)
};

} // namespace

void ITF::DoDraw(Draw& w, int drawwidth) const
{
	Size textSize(0, 0);
	if(!text.IsEmpty()) {
		textSize = GetTextSize(text, font);
		textSize.cy += 2;
	}

	int left = 0;
	int width = textSize.cx - BarcodeWidth();
	if(width > 0)
		left += width / 2;
	if(!noQuietZone)
		left += 5;

	ItfDrawer dc(w, color, left, 0, barRatio);
	dc.Bar().Blank().Bar().Blank(); // start nnnn

	int ww = WideBarWidth();
	for(int i = 0; i + 1 < data.GetLength(); i += 2) {
		int m = data[i] - '0';
		int n = data[i + 1] - '0';
		if(m < 0 || m > 9 || n < 0 || n > 9)
			break;
		for(int j = 0; j < 5; ++j) {
			dc.Bar((stroke_map[m] & (1 << j)) ? ww : 1);
			dc.Blank((stroke_map[n] & (1 << j)) ? ww : 1);
		}
	}

	dc.Bar(ww).Blank().Bar(); // stop Wnn

	if(textSize.cy != 0)
		w.DrawText((drawwidth - textSize.cx) / 2, dc.h + 2, text, font, color);
}

} // namespace lz
