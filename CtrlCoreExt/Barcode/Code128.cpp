#include "Barcode.h"
#include <cstring>

namespace lz {

using namespace Upp;

class Encoder128 {
public:
	explicit Encoder128(const char* text)
	{
		input = Unescape(text);
		Encode();
	}

	Vector<uint8>& GetEncoded() { return output; }

	static void Render(Draw& draw, const Rect& r, const Code128& c128);

	enum {
		CODE_A = 1,
		CODE_B = 2,
		CODE_C = 4,
		FNC1 = 256,
		FNC2,
		FNC3,
		FNC4
	};

private:
	struct DrawInfo {
		Draw& draw;
		int left = 0;
		int top = 0;
		int height = 0;
		Color color;

		explicit DrawInfo(Draw& _draw) : draw(_draw) {}
	};

	void Encode();
	int CheckDigit() const;
	static Vector<uint16> Unescape(const char* text);
	static void DrawValue(DrawInfo& di, int code128value);
	static void DrawBar(DrawInfo& di, int cnt, bool blank = false);

	Vector<uint16> input;
	Vector<uint8> output;
};

int Encoder128::CheckDigit() const
{
	ASSERT(!output.IsEmpty());
	int check = output[0];
	for(int i = 1; i < output.GetCount(); ++i) {
		check += i * output[i];
		check %= 103;
	}
	return check;
}

Vector<uint16> Encoder128::Unescape(const char* text)
{
	Vector<uint16> v;
	if(!text)
		return v;
	v.Reserve(2 * static_cast<int>(std::strlen(text)));
	int c;
	while((c = static_cast<unsigned char>(*text++)) != 0) {
		if(c == '&') {
			switch(*text++) {
			case '0': v << 0; continue;
			case '1': v << FNC1; continue;
			case '2': v << FNC2; continue;
			case '3': v << FNC3; continue;
			case '&': v << '&'; continue;
			default:
				v.Clear();
				return v;
			}
		}
		else {
			v << static_cast<uint16>(c);
		}
	}
	return v;
}

void Encoder128::Render(Draw& w, const Rect& r, const Code128& c)
{
	int width = c.GetWidth();
	if(width == 0)
		return;

	DrawInfo di(w);
	Size textSize(0, 0);
	if(!c.text.IsEmpty()) {
		textSize = GetTextSize(c.text, c.font);
		textSize.cy += 2;
	}

	di.left = (r.GetWidth() - c.BarCodeWidth()) / 2;
	if(!c.noQuietZone)
		di.left += 10;
	di.height = r.GetHeight() - textSize.cy;
	di.top = r.top;
	di.color = c.color;
	for(int i = 0; i < c.GetData().GetCount(); ++i)
		DrawValue(di, c.GetData()[i]);
	DrawBar(di, 2); // final stop bar
	if(textSize.cy != 0)
		di.draw.DrawText((r.GetWidth() - textSize.cx) / 2, di.height + 2, c.text, c.font, c.color);
}

void Encoder128::DrawValue(DrawInfo& di, int v)
{
	static constexpr char stroke[107][6] = {
		{2,1,2,2,2,2}, {2,2,2,1,2,2}, {2,2,2,2,2,1}, {1,2,1,2,2,3},
		{1,2,1,3,2,2}, {1,3,1,2,2,2}, {1,2,2,2,1,3}, {1,2,2,3,1,2},
		{1,3,2,2,1,2}, {2,2,1,2,1,3}, {2,2,1,3,1,2}, {2,3,1,2,1,2},
		{1,1,2,2,3,2}, {1,2,2,1,3,2}, {1,2,2,2,3,1}, {1,1,3,2,2,2},
		{1,2,3,1,2,2}, {1,2,3,2,2,1}, {2,2,3,2,1,1}, {2,2,1,1,3,2},
		{2,2,1,2,3,1}, {2,1,3,2,1,2}, {2,2,3,1,1,2}, {3,1,2,1,3,1},
		{3,1,1,2,2,2}, {3,2,1,1,2,2}, {3,2,1,2,2,1}, {3,1,2,2,1,2},
		{3,2,2,1,1,2}, {3,2,2,2,1,1}, {2,1,2,1,2,3}, {2,1,2,3,2,1},
		{2,3,2,1,2,1}, {1,1,1,3,2,3}, {1,3,1,1,2,3}, {1,3,1,3,2,1},
		{1,1,2,3,1,3}, {1,3,2,1,1,3}, {1,3,2,3,1,1}, {2,1,1,3,1,3},
		{2,3,1,1,1,3}, {2,3,1,3,1,1}, {1,1,2,1,3,3}, {1,1,2,3,3,1},
		{1,3,2,1,3,1}, {1,1,3,1,2,3}, {1,1,3,3,2,1}, {1,3,3,1,2,1},
		{3,1,3,1,2,1}, {2,1,1,3,3,1}, {2,3,1,1,3,1}, {2,1,3,1,1,3},
		{2,1,3,3,1,1}, {2,1,3,1,3,1}, {3,1,1,1,2,3}, {3,1,1,3,2,1},
		{3,3,1,1,2,1}, {3,1,2,1,1,3}, {3,1,2,3,1,1}, {3,3,2,1,1,1},
		{3,1,4,1,1,1}, {2,2,1,4,1,1}, {4,3,1,1,1,1}, {1,1,1,2,2,4},
		{1,1,1,4,2,2}, {1,2,1,1,2,4}, {1,2,1,4,2,1}, {1,4,1,1,2,2},
		{1,4,1,2,2,1}, {1,1,2,2,1,4}, {1,1,2,4,1,2}, {1,2,2,1,1,4},
		{1,2,2,4,1,1}, {1,4,2,1,1,2}, {1,4,2,2,1,1}, {2,4,1,2,1,1},
		{2,2,1,1,1,4}, {4,1,3,1,1,1}, {2,4,1,1,1,2}, {1,3,4,1,1,1},
		{1,1,1,2,4,2}, {1,2,1,1,4,2}, {1,2,1,2,4,1}, {1,1,4,2,1,2},
		{1,2,4,1,1,2}, {1,2,4,2,1,1}, {4,1,1,2,1,2}, {4,2,1,1,1,2},
		{4,2,1,2,1,1}, {2,1,2,1,4,1}, {2,1,4,1,2,1}, {4,1,2,1,2,1},
		{1,1,1,1,4,3}, {1,1,1,3,4,1}, {1,3,1,1,4,1}, {1,1,4,1,1,3},
		{1,1,4,3,1,1}, {4,1,1,1,1,3}, {4,1,1,3,1,1}, {1,1,3,1,4,1},
		{1,1,4,1,3,1}, {3,1,1,1,4,1}, {4,1,1,1,3,1}, {2,1,1,4,1,2},
		{2,1,1,2,1,4}, {2,1,1,2,3,2}, {2,3,3,1,1,1}
	};
	ASSERT(v >= 0 && v < 107);
	DrawBar(di, stroke[v][0]);
	DrawBar(di, stroke[v][1], true);
	DrawBar(di, stroke[v][2]);
	DrawBar(di, stroke[v][3], true);
	DrawBar(di, stroke[v][4]);
	DrawBar(di, stroke[v][5], true);
}

void Encoder128::DrawBar(DrawInfo& di, int width, bool blank)
{
	if(!blank)
		di.draw.DrawRect(di.left, di.top, width, di.height, di.color);
	di.left += width;
}

void Code128::Prepare() const
{
	DrawingDraw w(1, 1);
	if(!data.IsEmpty()) {
		int h = barRatio;
		if(!text.IsEmpty())
			h += 2 + GetTextSize(text, font).cy;
		w.Create(GetWidth(), h);
		Encoder128::Render(w, w.GetSize(), *this);
	}
	draw.Create<Drawing>() = w;
}

namespace {

bool AvailableInCodeA(unsigned v) { return v < 0x60 || v >= 0x100; }
bool AvailableInCodeB(unsigned v) { return v >= 0x20; }

class Stage {
public:
	using IChar = uint16;

	Stage() = default;
	Stage& operator=(Stage&& rhs) noexcept
	{
		if(this != &rhs) {
			p = rhs.p;
			for(int i = 0; i < 5; ++i) {
				encoded[i] = std::move(rhs.encoded[i]);
				rhs.encoded[i].Clear();
			}
		}
		return *this;
	}

	Stage& InitStage(const IChar* input)
	{
		p = input;
		for(int i = 0; i < 5; ++i)
			encoded[i].Clear();
		StartA(CODE_A).StartA(CODE_AL).Latin(CODE_AL).StartB(CODE_B).StartB(CODE_BL).Latin(CODE_BL).StartC(CODE_C);
		return *this;
	}

	Stage& Latin(int i)
	{
		ASSERT(i >= CODE_A && i <= CODE_BL);
		char c = i >= CODE_B ? B_FN4 : A_FN4;
		encoded[i] << c << c;
		return *this;
	}
	Stage& StartA(int i)  { encoded[i] << static_cast<char>(START_A); return *this; }
	Stage& StartB(int i)  { encoded[i] << static_cast<char>(START_B); return *this; }
	Stage& StartC(int i)  { encoded[i] << static_cast<char>(START_C); return *this; }
	Stage& ToA(int i)     { encoded[i] << static_cast<char>(TO_A); return *this; }
	Stage& ToB(int i)     { encoded[i] << static_cast<char>(TO_B); return *this; }
	Stage& ToC(int i)     { encoded[i] << static_cast<char>(TO_C); return *this; }
	Stage& Shift(int i)   { encoded[i] << static_cast<char>(SHIFT); return *this; }
	Stage& ShiftLatin(int i)
	{
		encoded[i] << static_cast<char>(i > CODE_AL ? B_FN4 : A_FN4);
		return *this;
	}

	void SetInput(const IChar* input) { p = input; }

	static char EncodeOne(unsigned ascii)
	{
		switch(ascii) {
		case FNC1: return 102;
		case FNC2: return 97;
		case FNC3: return 96;
		default:   return static_cast<char>(static_cast<int>(ascii) + (ascii <= 0x1fu ? 0x40 : -0x20));
		}
	}

	void AcceptInA(const String& prefix, int c, bool latin)
	{
		if(prefix.IsEmpty())
			return;
		int newLen = prefix.GetLength() + (AvailableInCodeA(c) ? 1 : 2) + (latin ? 1 : 0);
		if(encoded[CODE_A].IsEmpty() || encoded[CODE_A].GetLength() > newLen) {
			encoded[CODE_A].Clear();
			encoded[CODE_A] << prefix;
			if(latin)
				ShiftLatin(CODE_A);
			if(!AvailableInCodeA(c))
				Shift(CODE_A);
			encoded[CODE_A] << EncodeOne(c);

			if(encoded[CODE_AL].IsEmpty() || encoded[CODE_AL].GetLength() > encoded[CODE_A].GetLength() + 2) {
				encoded[CODE_AL] = encoded[CODE_A];
				Latin(CODE_AL);
			}
			if(encoded[CODE_B].IsEmpty() || encoded[CODE_B].GetLength() > encoded[CODE_A].GetLength() + 1) {
				encoded[CODE_B] = encoded[CODE_A];
				ToB(CODE_B);
				if(encoded[CODE_BL].IsEmpty() || encoded[CODE_BL].GetLength() > encoded[CODE_B].GetLength() + 2) {
					encoded[CODE_BL] = encoded[CODE_B];
					Latin(CODE_BL);
				}
			}
			if(encoded[CODE_C].IsEmpty() || encoded[CODE_C].GetLength() > encoded[CODE_A].GetLength() + 1) {
				encoded[CODE_C] = encoded[CODE_A];
				ToC(CODE_C);
			}
		}
	}

	void AcceptInAL(const String& prefix, int c, bool latin)
	{
		if(prefix.IsEmpty())
			return;
		int newLen = prefix.GetLength() + (AvailableInCodeA(c) ? 1 : 2) + (latin ? 0 : 1);
		if(encoded[CODE_AL].IsEmpty() || encoded[CODE_AL].GetLength() > newLen) {
			encoded[CODE_AL].Clear();
			encoded[CODE_AL] << prefix;
			if(!latin)
				ShiftLatin(CODE_AL);
			if(!AvailableInCodeA(c))
				Shift(CODE_AL);
			encoded[CODE_AL] << EncodeOne(c);

			if(encoded[CODE_A].IsEmpty() || encoded[CODE_A].GetLength() > encoded[CODE_AL].GetLength() + 2) {
				encoded[CODE_A] = encoded[CODE_AL];
				Latin(CODE_A);
			}
			if(encoded[CODE_BL].IsEmpty() || encoded[CODE_BL].GetLength() > encoded[CODE_AL].GetLength() + 1) {
				encoded[CODE_BL] = encoded[CODE_AL];
				ToB(CODE_BL);
				if(encoded[CODE_B].IsEmpty() || encoded[CODE_B].GetLength() > encoded[CODE_BL].GetLength() + 2) {
					encoded[CODE_B] = encoded[CODE_BL];
					Latin(CODE_B);
				}
			}
			if(encoded[CODE_C].IsEmpty() || encoded[CODE_C].GetLength() > encoded[CODE_AL].GetLength() + 1) {
				encoded[CODE_C] = encoded[CODE_AL];
				ToC(CODE_C);
			}
		}
	}

	void AcceptInB(const String& prefix, int c, bool latin)
	{
		if(prefix.IsEmpty())
			return;
		int newLen = prefix.GetLength() + (AvailableInCodeB(c) ? 1 : 2) + (latin ? 1 : 0);
		if(encoded[CODE_B].IsEmpty() || encoded[CODE_B].GetLength() > newLen) {
			encoded[CODE_B].Clear();
			encoded[CODE_B] << prefix;
			if(latin)
				ShiftLatin(CODE_B);
			if(!AvailableInCodeB(c))
				Shift(CODE_B);
			encoded[CODE_B] << EncodeOne(c);

			if(encoded[CODE_BL].IsEmpty() || encoded[CODE_BL].GetLength() > encoded[CODE_B].GetLength() + 2) {
				encoded[CODE_BL] = encoded[CODE_B];
				Latin(CODE_BL);
			}
			if(encoded[CODE_A].IsEmpty() || encoded[CODE_A].GetLength() > encoded[CODE_B].GetLength() + 1) {
				encoded[CODE_A] = encoded[CODE_B];
				ToA(CODE_A);
				if(encoded[CODE_AL].IsEmpty() || encoded[CODE_AL].GetLength() > encoded[CODE_A].GetLength() + 2) {
					encoded[CODE_AL] = encoded[CODE_A];
					Latin(CODE_AL);
				}
			}
			if(encoded[CODE_C].IsEmpty() || encoded[CODE_C].GetLength() > encoded[CODE_B].GetLength() + 1) {
				encoded[CODE_C] = encoded[CODE_B];
				ToC(CODE_C);
			}
		}
	}

	void AcceptInBL(const String& prefix, int c, bool latin)
	{
		if(prefix.IsEmpty())
			return;
		int newLen = prefix.GetLength() + (AvailableInCodeB(c) ? 1 : 2) + (latin ? 0 : 1);
		if(encoded[CODE_BL].IsEmpty() || encoded[CODE_BL].GetLength() > newLen) {
			encoded[CODE_BL].Clear();
			encoded[CODE_BL] << prefix;
			if(!latin)
				ShiftLatin(CODE_BL);
			if(!AvailableInCodeB(c))
				Shift(CODE_BL);
			encoded[CODE_BL] << EncodeOne(c);

			if(encoded[CODE_B].IsEmpty() || encoded[CODE_B].GetLength() > encoded[CODE_BL].GetLength() + 2) {
				encoded[CODE_B] = encoded[CODE_BL];
				Latin(CODE_B);
			}
			if(encoded[CODE_AL].IsEmpty() || encoded[CODE_AL].GetLength() > encoded[CODE_BL].GetLength() + 1) {
				encoded[CODE_AL] = encoded[CODE_BL];
				ToA(CODE_AL);
				if(encoded[CODE_A].IsEmpty() || encoded[CODE_A].GetLength() > encoded[CODE_AL].GetLength() + 2) {
					encoded[CODE_A] = encoded[CODE_AL];
					Latin(CODE_A);
				}
			}
			if(encoded[CODE_C].IsEmpty() || encoded[CODE_C].GetLength() > encoded[CODE_BL].GetLength() + 1) {
				encoded[CODE_C] = encoded[CODE_BL];
				ToC(CODE_C);
			}
		}
	}

	void AcceptInC(const String& prefix, int two_digits_value)
	{
		if(prefix.IsEmpty())
			return;
		ASSERT((two_digits_value >= 0 && two_digits_value < 100) || two_digits_value == Encoder128::FNC1);
		char sym = (two_digits_value == Encoder128::FNC1) ? static_cast<char>(102)
		                                                  : static_cast<char>(two_digits_value);
		if(encoded[CODE_C].IsEmpty() || encoded[CODE_C].GetLength() > prefix.GetLength() + 1) {
			encoded[CODE_C].Clear();
			encoded[CODE_C] << prefix << sym;

			if(encoded[CODE_A].IsEmpty() || encoded[CODE_A].GetLength() > encoded[CODE_C].GetLength() + 1) {
				encoded[CODE_A] = encoded[CODE_C];
				ToA(CODE_A);
			}
			if(encoded[CODE_AL].IsEmpty() || encoded[CODE_AL].GetLength() > encoded[CODE_A].GetLength() + 2) {
				encoded[CODE_AL] = encoded[CODE_A];
				Latin(CODE_AL);
			}
			if(encoded[CODE_B].IsEmpty() || encoded[CODE_B].GetLength() > encoded[CODE_C].GetLength() + 1) {
				encoded[CODE_B] = encoded[CODE_C];
				ToB(CODE_B);
			}
			if(encoded[CODE_BL].IsEmpty() || encoded[CODE_BL].GetLength() > encoded[CODE_B].GetLength() + 2) {
				encoded[CODE_BL] = encoded[CODE_B];
				Latin(CODE_BL);
			}
		}
	}

	void Accept(IChar c, IChar c2, Stage& prev, Stage& next)
	{
		bool latin = false;
		if(c >= 128 && c < 256) {
			c -= 128;
			latin = true;
		}
		AcceptInA(prev.encoded[CODE_A], c, latin);
		AcceptInAL(prev.encoded[CODE_AL], c, latin);
		AcceptInB(prev.encoded[CODE_B], c, latin);
		AcceptInBL(prev.encoded[CODE_BL], c, latin);

		if(!latin && c >= '0' && c <= '9' && c2 >= '0' && c2 <= '9')
			next.AcceptInC(prev.encoded[CODE_C], (c - '0') * 10 + c2 - '0');
		else if(c == Encoder128::FNC1)
			AcceptInC(prev.encoded[CODE_C], c);
	}

	const IChar* P() const { return p; }

	const IChar* p = nullptr;

	enum {
		CODE_A, CODE_AL, CODE_B, CODE_BL, CODE_C,
		SHIFT = 98, TO_A = 101, TO_B = 100, TO_C = 99,
		START_A = 103, START_B, START_C,
		A_FN4 = 101, B_FN4 = 100,
		STOP = 106,
		FNC1 = 256, FNC2, FNC3
	};
	String encoded[5];
};

} // namespace

void Encoder128::Encode()
{
	output.Clear();
	if(input.IsEmpty())
		return;

	Stage cur, next, next2;
	cur.InitStage(input.Begin());
	next.SetInput(input.Begin() + 1);
	next2.SetInput(input.Begin() + 2);
	while(cur.P() - input.Begin() < input.GetCount()) {
		auto c = cur.p[0];
		Stage::IChar c2 = 0;
		if(cur.p - input.Begin() < input.GetCount() - 1)
			c2 = cur.p[1];
		next.Accept(c, c2, cur, next2);

		cur = std::move(next);
		next = std::move(next2);
		next2.SetInput(cur.P() + 2);
	}

	int best = -1;
	for(int i = 0; i < 5; ++i) {
		if(cur.encoded[i].IsEmpty())
			continue;
		if(best < 0 || cur.encoded[i].GetLength() < cur.encoded[best].GetLength())
			best = i;
	}
	if(best < 0)
		return;

	const String& s = cur.encoded[best];
	for(int i = 0; i < s.GetLength(); ++i)
		output << static_cast<uint8>(s[i]);
	output << static_cast<uint8>(CheckDigit()) << static_cast<uint8>(Stage::STOP);
}

void Code128::SetText(const char* t, int len)
{
	String in = !t ? String() : len < 0 ? String(t) : String(t, len);
	Encoder128 enc(in);
	data = std::move(enc.GetEncoded());
	text = in;
	MarkAsDirty();
}

} // namespace lz
