// C++23 deducing-this mixin providing fluent CellFormat accessors on GridEz, Column, and Row.
struct CellFormatMixin {
	template <class Self>
	Upp::Font Font(this const Self& self) { return self.GetCellFormat().Font(); }
	template <class Self>
	Self& Font(this Self& self, Upp::Font v) { self.MutCellFormat().Font(v); return self; }

	template <class Self>
	tribool Bold(this const Self& self) { return self.GetCellFormat().Bold(); }
	template <class Self>
	Self& Bold(this Self& self, tribool v) { self.MutCellFormat().Bold(v); return self; }

	template <class Self>
	String FaceName(this const Self& self) { return self.GetCellFormat().FaceName(); }
	template <class Self>
	Self& FaceName(this Self& self, String v) { self.MutCellFormat().FaceName(v); return self; }

	template <class Self>
	tribool Underline(this const Self& self) { return self.GetCellFormat().Underline(); }
	template <class Self>
	Self& Underline(this Self& self, tribool v) { self.MutCellFormat().Underline(v); return self; }

	template <class Self>
	tribool Strikeout(this const Self& self) { return self.GetCellFormat().Strikeout(); }
	template <class Self>
	Self& Strikeout(this Self& self, tribool v) { self.MutCellFormat().Strikeout(v); return self; }

	template <class Self>
	int FontHeight(this const Self& self) { return self.GetCellFormat().FontHeight(); }
	template <class Self>
	Self& FontHeight(this Self& self, int v) { self.MutCellFormat().FontHeight(v); return self; }

	template <class Self>
	int FontWidth(this const Self& self) { return self.GetCellFormat().FontWidth(); }
	template <class Self>
	Self& FontWidth(this Self& self, int v) { self.MutCellFormat().FontWidth(v); return self; }

	template <class Self>
	tribool Italic(this const Self& self) { return self.GetCellFormat().Italic(); }
	template <class Self>
	Self& Italic(this Self& self, tribool v) { self.MutCellFormat().Italic(v); return self; }

	template <class Self>
	Self& ClearFont(this Self& self) { self.MutCellFormat().ClearFont(); return self; }

	template <class Self>
	Color Paper(this const Self& self) { return self.GetCellFormat().Paper(); }
	template <class Self>
	Self& Paper(this Self& self, Color v) { self.MutCellFormat().Paper(v); return self; }

	template <class Self>
	Color Ink(this const Self& self) { return self.GetCellFormat().Ink(); }
	template <class Self>
	Self& Ink(this Self& self, Color v) { self.MutCellFormat().Ink(v); return self; }

	template <class Self>
	Color BorderColor(this const Self& self) { return self.GetCellFormat().BorderColor(); }
	template <class Self>
	Self& BorderColor(this Self& self, Color v) { self.MutCellFormat().BorderColor(v); return self; }

	template <class Self>
	int PaddingLeft(this const Self& self) { return self.GetCellFormat().PaddingLeft(); }
	template <class Self>
	Self& PaddingLeft(this Self& self, int v) { self.MutCellFormat().PaddingLeft(v); return self; }

	template <class Self>
	int PaddingRight(this const Self& self) { return self.GetCellFormat().PaddingRight(); }
	template <class Self>
	Self& PaddingRight(this Self& self, int v) { self.MutCellFormat().PaddingRight(v); return self; }

	template <class Self>
	int PaddingTop(this const Self& self) { return self.GetCellFormat().PaddingTop(); }
	template <class Self>
	Self& PaddingTop(this Self& self, int v) { self.MutCellFormat().PaddingTop(v); return self; }

	template <class Self>
	int PaddingBottom(this const Self& self) { return self.GetCellFormat().PaddingBottom(); }
	template <class Self>
	Self& PaddingBottom(this Self& self, int v) { self.MutCellFormat().PaddingBottom(v); return self; }

	template <class Self>
	Self& Padding(this Self& self, int v) { self.MutCellFormat().Padding(v); return self; }

	template <class Self>
	int MarginLeft(this const Self& self) { return self.GetCellFormat().MarginLeft(); }
	template <class Self>
	Self& MarginLeft(this Self& self, int v) { self.MutCellFormat().MarginLeft(v); return self; }

	template <class Self>
	int MarginRight(this const Self& self) { return self.GetCellFormat().MarginRight(); }
	template <class Self>
	Self& MarginRight(this Self& self, int v) { self.MutCellFormat().MarginRight(v); return self; }

	template <class Self>
	int MarginTop(this const Self& self) { return self.GetCellFormat().MarginTop(); }
	template <class Self>
	Self& MarginTop(this Self& self, int v) { self.MutCellFormat().MarginTop(v); return self; }

	template <class Self>
	int MarginBottom(this const Self& self) { return self.GetCellFormat().MarginBottom(); }
	template <class Self>
	Self& MarginBottom(this Self& self, int v) { self.MutCellFormat().MarginBottom(v); return self; }

	template <class Self>
	Self& Margin(this Self& self, int v) { self.MutCellFormat().Margin(v); return self; }

	template <class Self>
	int BorderLeft(this const Self& self) { return self.GetCellFormat().BorderLeft(); }
	template <class Self>
	Self& BorderLeft(this Self& self, int v) { self.MutCellFormat().BorderLeft(v); return self; }

	template <class Self>
	int BorderRight(this const Self& self) { return self.GetCellFormat().BorderRight(); }
	template <class Self>
	Self& BorderRight(this Self& self, int v) { self.MutCellFormat().BorderRight(v); return self; }

	template <class Self>
	int BorderTop(this const Self& self) { return self.GetCellFormat().BorderTop(); }
	template <class Self>
	Self& BorderTop(this Self& self, int v) { self.MutCellFormat().BorderTop(v); return self; }

	template <class Self>
	int BorderBottom(this const Self& self) { return self.GetCellFormat().BorderBottom(); }
	template <class Self>
	Self& BorderBottom(this Self& self, int v) { self.MutCellFormat().BorderBottom(v); return self; }

	template <class Self>
	Self& Border(this Self& self, int v) { self.MutCellFormat().Border(v); return self; }

	template <class Self>
	Self& NoBorders(this Self& self)
	{
		self.MutCellFormat()
			.BorderTop(BORDER_NONE)
			.BorderBottom(BORDER_NONE)
			.BorderLeft(BORDER_NONE)
			.BorderRight(BORDER_NONE);
		return self;
	}

	template <class Self>
	int HorzAlign(this const Self& self) { return self.GetCellFormat().HorzAlign(); }
	template <class Self>
	Self& HorzAlign(this Self& self, int v) { self.MutCellFormat().HorzAlign(v); return self; }

	template <class Self>
	int VertAlign(this const Self& self) { return self.GetCellFormat().VertAlign(); }
	template <class Self>
	Self& VertAlign(this Self& self, int v) { self.MutCellFormat().VertAlign(v); return self; }
};
