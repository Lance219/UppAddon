
struct Row : public Moveable<Row> {

	class RowData {

	public:
		RowData() : rowfmt(nullptr){}
		~RowData();
		CellFormat& RowFormat();
		int64 DataRowId() const;
		RowData& DataRowId(int64 id);

		int Height() const { return height; }

		RowData& Height(int height);

		tribool Bold() const { return rowfmt.Bold(); }

		RowData& Bold(tribool v)
		{
			rowfmt.Bold(v);
			return *this;
		}

		int HorzAlign() const { return rowfmt.HorzAlign(); }

		RowData& HorzAlign(Alignment align)
		{
			rowfmt.HorzAlign(align);
			return *this;
		}

		int VertAlign() const { return rowfmt.VertAlign(); }

		RowData& VertAlign(Alignment align)
		{
			rowfmt.VertAlign(align);
			return *this;
		}

		static RowData* NewFrom(int64 dataid, int height);
		static size_t ActualSize(bool data_external, bool rowfmt, bool cellfmt);

		bool hasrowfmt : 1 = false; // has row-level CellFormat?

		bool modified : 1 = false;

		bool hasctrl : 1 = false;
		bool closed : 1 = false;
		bool noresize : 1 = false;

		byte data_type : 3 = DT_NODATA; // how the row's CellData values are stored

		uint16 data_cnt = 0;
		uint16 max_col_no = 0;
		int height = DEFAULT_ROW_HEIGHT;
		uint16 level = 0;
		// union{
		int64 datarowid = -1;
		Vector<Cell> cells;
		// CellData * data;
		// };
		CellFormat rowfmt;

		friend struct Row;
	};

	String ToString() const
	{
		String s;
		if(DataStorage() == DT_EXTERNAL)
			return s << "External row " << RowDataId() << ", height " << Height();
		if(DataStorage() == DT_NODATA)
			return s << "Empty row, height " << Height();
		for(const auto& cell : info->cells)
			s << cell.GetDataString() << ' ';
		return s;
	}

private:
	RowData* info;


	void AllocRowFormat();
	bool HasRowData() const { return info != nullptr && lz::AsInt(info) % 4 == 0; }
	bool IsClosed() const { return HasRowData() && info->closed; }

	void GetCombinedDataIdNHeight(int64& dataid, int& height) const;
	Row& StoreDataIDAndHeight(int64 dataid, int height);

public:
	typedef Row Self;
	
	Row()
		: info(nullptr)
	{
	}

	~Row();

	int Level() const { return HasRowData() ? info->level : 0; }
	Row& Level(uint16 level)
	{
		if(level != Level()) {
			AllocRowFormat();
			info->level = level;
		}
		return *this;
	}

	bool IsResizable() const { return !HasRowData() || !info->noresize; }
	Row& SetResizable(bool b = true)
	{
		if(b != IsResizable()) {
			AllocRowFormat();
			info->noresize = !b;
		}
		return *this;
	}
	Row& Resizable(bool b = true) { return SetResizable(b); }
	Row& NoResizable() { return SetResizable(false); }

//	Row& Bold(tribool v);
	Cell& At(int col)
	{
		if(!HasRowData()) {
			int64 dataid;
			int height;
			GetCombinedDataIdNHeight(dataid, height);
			info = new RowData;
			info->data_type = GridEz::DT_LOCAL;
			info->Height(height);
		}

		else {
			info->data_type = GridEz::DT_LOCAL;
		}

		return info->cells.At(col);
	}

	const Cell& GetCell(int col) const
	{
		if(info && (lz::AsInt(info) & 3) == 0 && col >= 0 && col < info->cells.GetCount()) {
			return info->cells[col];
		}

		return Cell::NullCell();
	}

//	tribool Bold() const { return HasRowData() ? info->Bold() : tribool::Null; }

//	int HorzAlign() const { return HasRowData() ? info->HorzAlign() : ALIGN_NULL; }

//	Row& HorzAlign(Alignment align);
//	int VertAlign() const { return HasRowData() ? info->VertAlign() : ALIGN_NULL; }

//	Row& VertAlign(Alignment align);

    CellFormat& GetRowFormat();
    const CellFormat& GetRowFormat() const
    {
            return HasRowData() ? info->rowfmt : CellFormat::NullCellFormat();
    }
//	CellFormat* GetRowFormat() { return HasRowData() ? &info->rowfmt : nullptr; }
//	const CellFormat* GetRowFormat() const
//	{
//		return const_cast<const CellFormat*>(const_cast<Row&>(*this).GetRowFormat());
//	}

	const CellFormat& GetFormat(int) const
	{
		return HasRowData() ? info->rowfmt : lz::CellFormat::NullCellFormat();
	}

	bool WithDefaultHeight() const { return Height() == DEFAULT_ROW_HEIGHT; }
	int Height() const;
	Row& Height(int h);
	int64 RowDataId() const;
	Row& RowDataId(int64 id);

	bool IsEmpty() const { return !HasRowData() || info->cells.IsEmpty(); }

	int DataStorage() const;
	String GetText(int col) const;
	Value GetData(int col) const;

	friend class GridEz;
	CELL_FORMAT_ITEMS(GetRowFormat())
};
