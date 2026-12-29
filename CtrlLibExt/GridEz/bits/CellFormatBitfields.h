// Included inside class CellFormat
struct Flags {
	byte borderLeft   : 3 = BORDER_NULL;
	byte borderRight  : 3 = BORDER_NULL;
	byte borderTop    : 3 = BORDER_NULL;
	byte borderBottom : 3 = BORDER_NULL;
	byte halign       : 2 = ALIGN_NULL;
	byte valign       : 2 = ALIGN_NULL;

	bool faceNotNull      : 1 = false;
	bool boldNotNull      : 1 = false;
	bool heightNotNull    : 1 = false;
	bool widthNotNull     : 1 = false;
	bool underlineNotNull : 1 = false;
	bool italicNotNull    : 1 = false;
	bool strikeoutNotNull : 1 = false;

	constexpr Flags() = default;
	constexpr bool operator==(const Flags&) const = default;

	void Border(int border)
	{
		borderLeft = borderRight = borderTop = borderBottom = static_cast<byte>(border);
	}

	void SetAllFontProperties()
	{
		faceNotNull = boldNotNull = heightNotNull = widthNotNull = true;
		underlineNotNull = italicNotNull = strikeoutNotNull = true;
	}

	void ClearAllFontProperties()
	{
		faceNotNull = boldNotNull = heightNotNull = widthNotNull = false;
		underlineNotNull = italicNotNull = strikeoutNotNull = false;
	}

	bool AllFontPropertiesSet() const
	{
		return faceNotNull && boldNotNull && heightNotNull && widthNotNull &&
		       underlineNotNull && italicNotNull && strikeoutNotNull;
	}

	bool NoFontPropertiesSet() const
	{
		return !faceNotNull && !boldNotNull && !heightNotNull && !widthNotNull &&
		       !underlineNotNull && !italicNotNull && !strikeoutNotNull;
	}

	bool AllPropertiesNull() const
	{
		return borderLeft == BORDER_NULL && borderRight == BORDER_NULL &&
		       borderTop == BORDER_NULL && borderBottom == BORDER_NULL &&
		       halign == ALIGN_NULL && valign == ALIGN_NULL && NoFontPropertiesSet();
	}
};
