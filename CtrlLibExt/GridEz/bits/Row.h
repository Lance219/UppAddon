struct Row : public Moveable<Row>, public CellFormatMixin {
	class RowData {
	public:
		RowData() : rowfmt(nullptr) {}
		~RowData() = default;

		CellFormat& RowFormat() { return rowfmt; }
		int64       DataRowId() const;
		RowData&    DataRowId(int64 id);
		int         Height() const { return height; }
		RowData&    Height(int h);

		static RowData* NewFrom(int64 dataid, int height);

		bool   closed : 1 = false;
		bool   noresize : 1 = false;
		byte   data_type : 3 = DT_NODATA;
		uint16 data_cnt = 0;
		int    height = DEFAULT_ROW_HEIGHT;
		uint16 level = 0;
		int64  datarowid = -1;
		Vector<Cell> cells;
		CellFormat   rowfmt;

		friend struct Row;
	};

	String ToString() const
	{
		String s;
		if(DataStorage() == DT_EXTERNAL)
			return s << "External row " << RowDataId() << ", height " << Height();
		if(DataStorage() == DT_NODATA)
			return s << "Empty row, height " << Height();
		for(const auto& cell : InfoPtr()->cells)
			s << cell.GetDataString() << ' ';
		return s;
	}

private:
	// Tagged pointer / inline compact storage (strict-aliasing-safe via ptruint):
	// low 2 bits == 0: RowData* (or 0 for empty default-height row)
	// bit 0 == 1: single compact height (<1024) or external id (>=1024)
	// bit 1 == 1: combined compact external id + height
	ptruint info_raw = 0;

	RowData* InfoPtr() const noexcept { return reinterpret_cast<RowData*>(info_raw); }
	void     SetInfoPtr(RowData* p) noexcept { info_raw = reinterpret_cast<ptruint>(p); }

	void AllocRowFormat();
	bool HasRowData() const noexcept { return info_raw != 0 && (info_raw & 3u) == 0; }
	bool IsClosed() const noexcept { return HasRowData() && InfoPtr()->closed; }

	void GetCombinedDataIdNHeight(int64& dataid, int& height) const;
	Row& StoreDataIDAndHeight(int64 dataid, int height);

public:
	using Self = Row;

	Row() noexcept = default;
	~Row();

	Row(const Row&) = delete;
	Row& operator=(const Row&) = delete;

	Row(Row&& rhs) noexcept
		: info_raw(rhs.info_raw)
	{
		rhs.info_raw = 0;
	}

	Row& operator=(Row&& rhs) noexcept
	{
		if(this != &rhs) {
			if(HasRowData())
				delete InfoPtr();
			info_raw = rhs.info_raw;
			rhs.info_raw = 0;
		}
		return *this;
	}

	int  Level() const { return HasRowData() ? InfoPtr()->level : 0; }
	Row& Level(uint16 level)
	{
		if(level != Level()) {
			AllocRowFormat();
			InfoPtr()->level = level;
		}
		return *this;
	}

	bool IsResizable() const { return !HasRowData() || !InfoPtr()->noresize; }
	Row& SetResizable(bool b = true)
	{
		if(b != IsResizable()) {
			AllocRowFormat();
			InfoPtr()->noresize = !b;
		}
		return *this;
	}
	Row& Resizable(bool b = true) { return SetResizable(b); }
	Row& NoResizable() { return SetResizable(false); }

	Cell& At(int col)
	{
		if(!HasRowData()) {
			int64 dataid;
			int height;
			GetCombinedDataIdNHeight(dataid, height);
			RowData* rd = new RowData;
			rd->data_type = GridEz::DT_LOCAL;
			rd->Height(height);
			SetInfoPtr(rd);
		}
		else {
			InfoPtr()->data_type = GridEz::DT_LOCAL;
		}
		return InfoPtr()->cells.At(col);
	}

	const Cell& GetCell(int col) const
	{
		if(HasRowData() && col >= 0 && col < InfoPtr()->cells.GetCount())
			return InfoPtr()->cells[col];
		return Cell::NullCell();
	}

	CellFormat&       GetRowFormat();
	const CellFormat& GetRowFormat() const
	{
		return HasRowData() ? InfoPtr()->rowfmt : CellFormat::NullCellFormat();
	}

	const CellFormat& GetCellFormat() const { return GetRowFormat(); }
	CellFormat&       MutCellFormat() { return GetRowFormat(); }

	const CellFormat& GetFormat(int) const { return GetRowFormat(); }

	bool   WithDefaultHeight() const { return Height() == DEFAULT_ROW_HEIGHT; }
	int    Height() const;
	Row&   Height(int h);
	int64  RowDataId() const;
	Row&   RowDataId(int64 id);
	bool   IsEmpty() const { return !HasRowData() || InfoPtr()->cells.IsEmpty(); }
	int    DataStorage() const;
	String GetText(int col) const;
	Value  GetData(int col) const;

	friend class GridEz;
};
