struct Column : public Moveable<Column>, public CellFormatMixin {
	friend class GridEz;

public:
	using Self = Column;

	~Column() { CheckRemoveEdit(); }

	Column()
		: width(DEFAULT_COL_WIDTH)
		, naturalwidth(DEFAULT_COL_WIDTH)
		, datacolumn(static_cast<uint16>(-1))
		, scaleweight(0)
		, hidden(false)
		, canresize(true)
		, sort_mode(0)
		, sort_by_converted(true)
		, format(nullptr)
		, convert(nullptr)
	{
	}

	Column(const Column&) = delete;
	Column& operator=(const Column&) = delete;

	Column(Column&& rhs) noexcept
		: width(rhs.width)
		, naturalwidth(rhs.naturalwidth)
		, datacolumn(rhs.datacolumn)
		, scaleweight(rhs.scaleweight)
		, hidden(rhs.hidden)
		, canresize(rhs.canresize)
		, sort_mode(rhs.sort_mode)
		, sort_by_converted(rhs.sort_by_converted)
		, format(std::move(rhs.format))
		, owned_edit(std::move(rhs.owned_edit))
		, edit(rhs.edit)
		, convert(rhs.convert)
		, sort_cmp(std::move(rhs.sort_cmp))
	{
		rhs.edit = nullptr;
	}

	Column& operator=(Column&& rhs) noexcept
	{
		if(this != &rhs) {
			CheckRemoveEdit();
			width = rhs.width;
			naturalwidth = rhs.naturalwidth;
			datacolumn = rhs.datacolumn;
			scaleweight = rhs.scaleweight;
			hidden = rhs.hidden;
			canresize = rhs.canresize;
			sort_mode = rhs.sort_mode;
			sort_by_converted = rhs.sort_by_converted;
			format = std::move(rhs.format);
			owned_edit = std::move(rhs.owned_edit);
			edit = rhs.edit;
			convert = rhs.convert;
			sort_cmp = std::move(rhs.sort_cmp);
			rhs.edit = nullptr;
		}
		return *this;
	}

	int     Width() const { return width == 0xffff ? DEFAULT_COL_WIDTH : int(width); }
	Column& Width(int w);

	int   FullWidth() const { return HasDefaultWidth() ? DEFAULT_COL_WIDTH : int(naturalwidth); }
	Self& FullWidth(int _width)
	{
		if(_width < DEFAULT_COL_WIDTH || _width > std::numeric_limits<decltype(naturalwidth)>::max() - 1) {
			_width = _width < DEFAULT_COL_WIDTH
			             ? DEFAULT_COL_WIDTH
			             : std::numeric_limits<decltype(naturalwidth)>::max() - 1;
			LOG("GridEz::Column::FullWidth(int w): clamped out-of-range width");
		}
		naturalwidth = static_cast<uint16>(_width);
		return *this;
	}

	bool HasDefaultWidth() const
	{
		return naturalwidth == std::numeric_limits<decltype(naturalwidth)>::max();
	}

	int DataColumn() const { return datacolumn == 0xffff ? -1 : int(datacolumn); }

	Ctrl* Edit() const { return edit; }
	Self& Edit(Ctrl* ctrl)
	{
		if(static_cast<Ctrl*>(edit) != ctrl)
			CheckRemoveEdit();
		edit = ctrl;
		return *this;
	}

	template <typename T, typename... Ts>
	Self& EditWith(Ts&&... ts)
	{
		CheckRemoveEdit();
		T& c = owned_edit.Create<T>(std::forward<Ts>(ts)...);
		edit = &c;
		return *this;
	}

	byte  ScaleWeight() const { return scaleweight; }
	Self& ScaleWeight(byte w) { scaleweight = w; return *this; }

	bool    IsHidden() const { return hidden; }
	Column& SetHidden(bool b = true) { hidden = b; return *this; }
	Column& Hide(bool b = true) { hidden = b; return *this; }

	const Upp::Convert* GetConvert() const { return convert; }
	Column& SetConvert(const Upp::Convert& c) { convert = &c; return *this; }
	Column& NoConvert() { convert = nullptr; return *this; }

	bool    IsResizable() const { return canresize; }
	Column& SetResizable(bool b = true) { canresize = b; return *this; }
	Column& Resizable(bool b = true) { return SetResizable(b); }
	Column& NoResizable() { return SetResizable(false); }

	bool                IsSortable(bool default_sortable = false) const
	{
		return sort_mode == 2 ? true : (sort_mode == 1 ? false : default_sortable);
	}
	Column&             Sorting(bool b = true) { sort_mode = b ? 2 : 1; return *this; }
	Column&             NoSorting() { return Sorting(false); }
	template <typename F>
	requires std::is_invocable_r_v<int, F&, const Value&, const Value&>
	Column&             Sorting(F&& cmp) { sort_cmp = std::forward<F>(cmp); sort_mode = 2; return *this; }
	Column&             SetSortCompare(ValueCompare cmp) { sort_cmp = std::move(cmp); return *this; }
	const ValueCompare& GetSortCompare() const { return sort_cmp; }
	bool                IsSortByConverted() const { return sort_by_converted; }
	Column&             SortByConverted(bool b = true) { sort_by_converted = b; return *this; }

	Column& DataColumn(int fieldno)
	{
		if(fieldno < -1 || fieldno >= 0xffff)
			Panic("Column& GridEz::DataColumn(int fieldno)-- value of fieldno out of range!");
		datacolumn = static_cast<uint16>(fieldno);
		return *this;
	}

	operator const CellFormat&() const { return format; }

	const CellFormat& GetCellFormat() const { return format; }
	CellFormat&       MutCellFormat() { return format; }

private:
	void SetWidthInternal(uint16 w) { width = w; }
	void CheckRemoveEdit()
	{
		if(Ctrl* c = edit)
			c->Remove();
		edit = nullptr;
		owned_edit.Clear();
	}

	uint16              width;
	uint16              naturalwidth;
	uint16              datacolumn;
	byte                scaleweight;
	bool                hidden : 1;
	bool                canresize : 1;
	uint8               sort_mode : 2;
	bool                sort_by_converted : 1;
	CellFormat          format;
	Upp::One<Ctrl>      owned_edit;
	Upp::Ptr<Ctrl>      edit;
	const Upp::Convert* convert;
	ValueCompare        sort_cmp;
};
