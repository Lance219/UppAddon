#pragma once

#include <CoreExt/CoreExt.h>
#include <Draw/Draw.h>
#include <string_view>

namespace lz {

class Encoder128;
struct EanRenderer;

// Common interface for linear and 2-D barcodes rendered to Upp::Drawing.
class Barcode {
public:
	const Upp::Drawing& AsDrawing() const
	{
		if(draw.IsEmpty())
			Prepare();
		return *draw;
	}

	operator const Upp::Drawing&() const { return AsDrawing(); }

	Upp::Size GetSize() const { return AsDrawing().GetSize(); }

	Barcode& Text(const char* t)
	{
		SetText(t);
		return *this;
	}

	Barcode& Text(std::string_view sv)
	{
		SetText(sv.data(), static_cast<int>(sv.size()));
		return *this;
	}

	Barcode& DisplayText(const char* t)
	{
		text = t ? t : "";
		return MarkAsDirty();
	}

	Barcode& Font(Upp::Font f)
	{
		font = f;
		return MarkAsDirty();
	}

	Barcode& Color(Upp::Color c)
	{
		color = c;
		return MarkAsDirty();
	}

	Barcode& BarRatio(unsigned ratio)
	{
		ASSERT(ratio > 0 && ratio < 128);
		if(ratio > 127)
			ratio = 127;
		else if(ratio == 0)
			ratio = 1;
		barRatio = ratio;
		return MarkAsDirty();
	}

	Barcode& BarHeight(unsigned height) { return BarRatio(height); }

	Barcode& NoQuietZone()
	{
		if(!noQuietZone) {
			ClearDraw();
			noQuietZone = true;
		}
		return *this;
	}

	Barcode& WithQuietZone()
	{
		if(noQuietZone) {
			ClearDraw();
			noQuietZone = false;
		}
		return *this;
	}

	bool IsEmpty() const { return GetSize().cx <= 1; }

	virtual ~Barcode() = default;
	virtual void Prepare() const = 0;
	virtual void SetText(const char* text, int len = -1) = 0;

protected:
	mutable Upp::One<Upp::Drawing> draw;
	Upp::String text;
	Upp::Font font;
	Upp::Color color;
	unsigned barRatio : 7;
	bool noQuietZone : 1;
	bool truncated : 1; // PDF417 truncated flag; ITF wide/narrow ratio (0->2, 1->3)

	Barcode& MarkAsDirty()
	{
		ClearDraw();
		return *this;
	}

	void Init()
	{
		font = Upp::StdFont().Height(10);
		color = Upp::Black();
		noQuietZone = false;
		truncated = false;
		barRatio = 1;
	}

	void ClearDraw() const { draw.Clear(); }
};

class Code128 : public Barcode {
	friend class Encoder128;

public:
	Code128() { Init(); }
	explicit Code128(const char* t)
	{
		Init();
		Text(t);
	}
	explicit Code128(std::string_view sv)
	{
		Init();
		Text(sv);
	}

	void Prepare() const override;
	void SetText(const char* text, int len = -1) override;

protected:
	Upp::Vector<Upp::uint8> data;

	const Upp::Vector<Upp::uint8>& GetData() const { return data; }

	int BarCodeWidth() const { return data.GetCount() * 11 + 2 + (noQuietZone ? 0 : 20); }

	int GetWidth() const { return Upp::max(BarCodeWidth(), Upp::GetTextSize(text, font).cx); }
};

class EAN : public Barcode {
	friend struct EanRenderer;

public:
	EAN()
	{
		Init();
		ClearData();
	}
	explicit EAN(const char* t)
	{
		Init();
		ClearData();
		Text(t);
	}
	explicit EAN(std::string_view sv)
	{
		Init();
		ClearData();
		Text(sv);
	}

	EAN& Type(int upcvariant);
	int Type() const { return type; }

	void Prepare() const override;
	void SetText(const char* t, int len = -1) override;

	enum {
		EAN13,
		DEFAULT = EAN13,
		EAN8,
		UPCA,
		EAN8UPCAEAN13,
		EAN8EAN13
	};

protected:
	char digits[14];
	int type;

	int BarcodeWidth() const
	{
		constexpr int guard = 2 * 3 + 5;
		int dcnt = ActualType() == EAN8 ? 8 : 12;
		return guard + (noQuietZone ? 12 : 18) + 7 * dcnt;
	}

	int GetWidth() const { return Upp::max(BarcodeWidth(), Upp::GetTextSize(text, font).cx); }

	void ClearData()
	{
		digits[0] = '\0';
		MarkAsDirty();
	}

	int ActualType() const;

	void Init()
	{
		Barcode::Init();
		type = EAN13;
		barRatio = 83;
	}
};

class ITF : public Barcode {
public:
	ITF() { Init(); }
	explicit ITF(const char* t)
	{
		Init();
		Text(t);
	}
	explicit ITF(std::string_view sv)
	{
		Init();
		Text(sv);
	}

	ITF& WideBarWidth(int width);
	int WideBarWidth() const { return 2 + static_cast<int>(truncated); }

	ITF& AddCheckSum();

	void Prepare() const override;
	void SetText(const char* t, int len = -1) override;

private:
	Upp::String data;

	void Init()
	{
		Barcode::Init();
		barRatio = 30;
	}

	int BarcodeWidth() const;
	void DoDraw(Upp::Draw& w, int width) const;
};

class PDF417 : public Barcode {
public:
	using CodeWord = Upp::uint16;

	PDF417() { Init(); }
	PDF417(const char* begin, const char* end)
	{
		Init();
		SetText(begin, static_cast<int>(end - begin));
	}
	explicit PDF417(const char* t)
	{
		Init();
		SetText(t, -1);
	}
	explicit PDF417(std::string_view sv)
	{
		Init();
		SetText(sv.data(), static_cast<int>(sv.size()));
	}

	void SetText(const char* c, int len = -1) override;
	void Prepare() const override;

	PDF417& Truncated()
	{
		if(!truncated) {
			ClearDraw();
			truncated = true;
		}
		return *this;
	}
	PDF417& NotTruncated()
	{
		if(truncated) {
			ClearDraw();
			truncated = false;
		}
		return *this;
	}

	PDF417& ErrorCorrectionLevel(int level);
	PDF417& FixedColumnCount(int col);
	PDF417& FixedRowCount(int row);
	PDF417& FixedRowColCount(int row, int col);
	PDF417& FixedAspectRatio(int row, int col);

protected:
	Upp::Vector<CodeWord> codewords;
	mutable Upp::Vector<CodeWord> ec;
	int eclevel;
	int shapingType;
	int shapingValue;

	int GetWidth() const;
	int ActualEC() const;
	Upp::Size ActualDataRectangleSize() const;
	int MaximumCodeWordCount() const;
	int CodeWordCountBeforePadding() const
	{
		int level = ActualEC();
		return level < 0 ? -1 : codewords.GetCount() + (2 << level) + 1;
	}

	int GetCodeWord(int i, int count) const;
	void Init();
};

} // namespace lz
