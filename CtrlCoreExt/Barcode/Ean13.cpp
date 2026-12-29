#include "Barcode.h"
#include <cstring>

namespace lz {

using namespace Upp;

struct EanRenderer {
	struct DrawInfo {
		Draw& draw;
		int left = 0;
		int width = 0;
		Size textSize{0, 0};
		Upp::Font digitFont;
		int digitY = 0;
		int guardCY = 0;
		int regularCY = 0;
		int actualType = 0;

		DrawInfo(Draw& w, int left) : draw(w), left(left) {}
	};

	static constexpr int lg[10][6] = {
		{0, 0, 0, 0, 0, 0}, {0, 0, 1, 0, 1, 1}, {0, 0, 1, 1, 0, 1}, {0, 0, 1, 1, 1, 0},
		{0, 1, 0, 0, 1, 1}, {0, 1, 1, 0, 0, 1}, {0, 1, 1, 1, 0, 0}, {0, 1, 0, 1, 0, 1},
		{0, 1, 0, 1, 1, 0}, {0, 1, 1, 0, 1, 0}
	};

	static int DigitCountNoLeadingZero(const EAN& e)
	{
		if(e.digits[0] == '\0')
			return 0;
		int cnt = 0;
		for(int i = 0; i < 5; ++i) {
			if(e.digits[i] == '0')
				++cnt;
			else
				break;
		}
		return 13 - cnt;
	}

	static void DrawBar(const EAN& e, DrawInfo& di, int width, int height)
	{
		if(height > 0)
			di.draw.DrawRect(di.left, 0, width, height, e.color);
		di.left += width;
	}

	static void Draw101(const EAN& e, DrawInfo& di, int h)
	{
		DrawBar(e, di, 1, h);
		DrawBar(e, di, 1, 0);
		DrawBar(e, di, 1, h);
	}

	static void Draw01010(const EAN& e, DrawInfo& di, int h)
	{
		DrawBar(e, di, 1, 0);
		DrawBar(e, di, 1, h);
		DrawBar(e, di, 1, 0);
		DrawBar(e, di, 1, h);
		DrawBar(e, di, 1, 0);
	}

	static void DrawDigit(const EAN& e, DrawInfo& di, int index, int lgr)
	{
		int number = e.digits[index] - '0';
		static constexpr int stroke[10][4] = {
			{3, 2, 1, 1}, {2, 2, 2, 1}, {2, 1, 2, 2}, {1, 4, 1, 1}, {1, 1, 3, 2},
			{1, 2, 3, 1}, {1, 1, 1, 4}, {1, 3, 1, 2}, {1, 2, 1, 3}, {3, 1, 1, 2}
		};
		switch(lgr) {
		case 0: // L
			DrawBar(e, di, stroke[number][0], 0);
			DrawBar(e, di, stroke[number][1], di.regularCY);
			DrawBar(e, di, stroke[number][2], 0);
			DrawBar(e, di, stroke[number][3], di.regularCY);
			break;
		case 1: // G
			DrawBar(e, di, stroke[number][3], 0);
			DrawBar(e, di, stroke[number][2], di.regularCY);
			DrawBar(e, di, stroke[number][1], 0);
			DrawBar(e, di, stroke[number][0], di.regularCY);
			break;
		case 2: // R
			DrawBar(e, di, stroke[number][0], di.regularCY);
			DrawBar(e, di, stroke[number][1], 0);
			DrawBar(e, di, stroke[number][2], di.regularCY);
			DrawBar(e, di, stroke[number][3], 0);
			break;
		}
	}

	static void Render(const EAN& e, Draw& draw, DrawInfo& di)
	{
		di.actualType = e.ActualType();
		di.left = e.noQuietZone ? 6 : 9;
		if(di.textSize.cx > e.BarcodeWidth())
			di.left += (di.textSize.cx - e.BarcodeWidth()) / 2;

		int effRatio = max<int>(e.barRatio, di.digitFont.GetHeight() + 8);
		di.digitY = effRatio - di.digitFont.GetHeight() - 2;
		di.guardCY = di.digitY + 6;
		di.regularCY = max(1, di.guardCY - 5);

		draw.DrawText(di.left - (e.noQuietZone ? 6 : 9), di.digitY,
		              String().Cat() << (di.actualType == EAN::EAN8   ? '<'
		                                 : di.actualType == EAN::UPCA ? e.digits[1]
		                                                              : e.digits[0]),
		              di.digitFont, e.color);

		Draw101(e, di, di.guardCY);
		if(di.actualType == EAN::EAN8) {
			for(int i = 5; i < 9; ++i) {
				di.draw.DrawText(di.left, di.digitY, String().Cat() << e.digits[i], di.digitFont, e.color);
				DrawDigit(e, di, i, 0);
			}
		}
		else {
			for(int i = 1; i < 7; ++i) {
				bool f = di.actualType == EAN::UPCA && i == 1;
				if(!f)
					di.draw.DrawText(di.left, di.digitY, String().Cat() << e.digits[i], di.digitFont, e.color);
				if(f)
					di.regularCY = di.guardCY;
				DrawDigit(e, di, i, lg[e.digits[0] - '0'][i - 1]);
				if(f)
					di.regularCY = max(1, di.guardCY - 5);
			}
		}

		Draw01010(e, di, di.guardCY);

		if(di.actualType == EAN::EAN8) {
			for(int i = 9; i < 13; ++i) {
				di.draw.DrawText(di.left, di.digitY, String().Cat() << e.digits[i], di.digitFont, e.color);
				DrawDigit(e, di, i, 2);
			}
		}
		else {
			for(int i = 7; i < 13; ++i) {
				bool f = di.actualType == EAN::UPCA && i == 12;
				if(!f)
					di.draw.DrawText(di.left, di.digitY, String().Cat() << e.digits[i], di.digitFont, e.color);
				if(f)
					di.regularCY = di.guardCY;
				DrawDigit(e, di, i, 2);
				if(f)
					di.regularCY = max(1, di.guardCY - 5);
			}
		}

		Draw101(e, di, di.guardCY);
		draw.DrawText(di.left + (e.noQuietZone ? 0 : 3), di.digitY,
		              String().Cat() << (di.actualType == EAN::UPCA ? e.digits[12] : '>'),
		              di.digitFont, e.color);

		if(di.textSize.cx != 0)
			draw.DrawText((di.width - di.textSize.cx) / 2, effRatio + 2, e.text, e.font, e.color);
	}
};

void EAN::SetText(const char* src, int length)
{
	if(!src || length == 0) {
		ClearData();
		return;
	}
	int len = length < 0 ? static_cast<int>(std::strlen(src)) : length;
	int maxLen = (type == EAN8) ? 7 : (type == UPCA) ? 11 : 12;
	if(len <= 0 || len > maxLen) {
		ClearData();
		return;
	}
	for(int i = 0; i < len; ++i) {
		if(src[i] < '0' || src[i] > '9') {
			ClearData();
			return;
		}
	}
	std::memset(digits, '0', 12);
	std::memcpy(digits + 12 - len, src, static_cast<size_t>(len));
	digits[12] = UpcCheckDigit(std::string_view(digits, 12));
	digits[13] = '\0';
	MarkAsDirty();
}

void EAN::Prepare() const
{
	DrawingDraw w(1, 1);
	if(digits[0] != '\0') {
		Upp::Font df = StdFont().Width(6).Height(9);
		int h = max<int>(barRatio, df.GetHeight() + 8);
		Size textSize(0, 0);
		if(!text.IsEmpty()) {
			textSize = GetTextSize(text, font);
			h += 2 + textSize.cy;
		}
		w.Create(GetWidth(), h);
		EanRenderer::DrawInfo di(w, 0);
		di.textSize = textSize;
		di.width = w.GetSize().cx;
		di.digitFont = df;
		EanRenderer::Render(*this, w, di);
	}
	draw.Create<Drawing>() = w;
}

int EAN::ActualType() const
{
	ASSERT_(type >= EAN13 && type <= EAN8EAN13, "Invalid EAN type");
	if(type < EAN8UPCAEAN13)
		return type;
	if(digits[0] == '\0')
		return EAN13;
	int dc = EanRenderer::DigitCountNoLeadingZero(*this);
	if(type == EAN8UPCAEAN13)
		return dc < 9 ? EAN8 : dc < 13 ? UPCA : EAN13;
	return dc < 9 ? EAN8 : EAN13;
}

EAN& EAN::Type(int upcvariant)
{
	if(type != upcvariant) {
		int oldtype = ActualType();
		type = upcvariant;
		switch(upcvariant) {
		case EAN8:
			if(digits[0] != '\0') {
				for(int i = 0; i < 5; ++i) {
					if(digits[i] != '0') {
						ClearData();
						break;
					}
				}
			}
			break;
		case UPCA:
			if(digits[0] != '\0' && digits[0] != '0')
				ClearData();
			break;
		default:
			break;
		}
		if(digits[0] == '\0' || oldtype != ActualType())
			MarkAsDirty();
	}
	return *this;
}

} // namespace lz
