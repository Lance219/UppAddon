template <class T>
class CellT;

class CellData {
public:
	virtual ~CellData() = default;

	virtual const char* GetDataPChar() const { return nullptr; }
	virtual String      GetDataString() const { return Null; }
	virtual Value       GetData() const { return Null; }
	virtual Ctrl*       GetCtrl() const { return nullptr; }
	virtual const CellFormat* GetFormat() const { return nullptr; }
};

// Safe owning or weak-observing wrapper for embedded cell Ctrls (zero CtrlHack / UAF).
class CellCtrl : public CellData {
public:
	CellCtrl(Ctrl* c, bool owned);
	~CellCtrl() override;

	Ctrl*  GetCtrl() const override { return ctrl; }
	Value  GetData() const override { return ctrl ? ctrl->GetData() : Value(Null); }
	String GetDataString() const override { return ctrl ? Upp::AsString(ctrl->GetData()) : String(); }

private:
	Upp::Ptr<Ctrl> ctrl;
	Upp::One<Ctrl> owned_ctrl;
};

class Cell : public Moveable<Cell> {
public:
	~Cell();
	Cell() noexcept = default;
	Cell(std::nullptr_t) noexcept {}

	template <class T>
	requires (!std::same_as<std::remove_cvref_t<T>, Cell> &&
	          !std::same_as<std::remove_cvref_t<T>, StrLiteral> &&
	          !std::same_as<std::remove_cvref_t<T>, String> &&
	          !std::same_as<std::decay_t<T>, const char*> &&
	          !std::same_as<std::decay_t<T>, char*> &&
	          !std::same_as<std::remove_cvref_t<T>, std::nullptr_t>)
	Cell(T&& t)
	{
		using D = std::decay_t<T>;
		if constexpr(std::is_convertible_v<D, Ctrl*>) {
			Ctrl* c = static_cast<Ctrl*>(t);
			if(c != nullptr)
				SetCellData(new CellCtrl(c, false));
		}
		else {
			SetCellData(new CellT<D>(std::forward<T>(t)));
		}
	}

	Cell(StrLiteral text, bool isT = false);
	Cell(String s);
	Cell(const char* s) : Cell(s ? String(s) : String()) {}

	Cell(Ctrl* ctrl, bool owned = false)
	{
		if(ctrl != nullptr)
			SetCellData(new CellCtrl(ctrl, owned));
	}

	Cell(Cell&& cell) noexcept
		: raw(cell.raw)
	{
		cell.raw = 0;
	}

	Cell(const Cell&) = delete;
	Cell& operator=(const Cell&) = delete;

	Cell& operator=(Cell&& cell) noexcept
	{
		if(this != &cell) {
			Reset();
			raw = cell.raw;
			cell.raw = 0;
		}
		return *this;
	}

	template <CtrlClass T, typename... Args>
	T& Create(Args&&... args)
	{
		One<T> p;
		p.Create(std::forward<Args>(args)...);
		T* t = p.Detach();
		Reset();
		SetCellData(new CellCtrl(t, true));
		return *t;
	}

	bool IsEmpty() const { return raw == 0; }

	const char* GetDataPChar() const;

	String GetDataString() const
	{
		if(!raw)
			return String();
		return GetFlags() ? String(GetDataPChar()) : GetCellData()->GetDataString();
	}

	Value GetData() const
	{
		if(!raw)
			return Null;
		return GetFlags() ? Value(GetDataPChar()) : GetCellData()->GetData();
	}

	Ctrl* GetCtrl() const
	{
		return raw && !GetFlags() ? GetCellData()->GetCtrl() : nullptr;
	}

	const CellFormat& GetFormat() const
	{
		const CellFormat* fmt = raw && !GetFlags() ? GetCellData()->GetFormat() : nullptr;
		return fmt ? *fmt : CellFormat::NullCellFormat();
	}

	static const Cell& NullCell()
	{
		static const Cell cell;
		return cell;
	}

private:
	// Tag bits in low 2 bits of raw:
	// 0 = CellData*, 1 = aligned StrLiteral, 2 = translated aligned StrLiteral.
	ptruint raw = 0;

	int GetFlags() const noexcept { return static_cast<int>(raw & 3u); }
	CellData* GetCellData() const noexcept { return reinterpret_cast<CellData*>(raw); }
	void SetCellData(CellData* p) noexcept { raw = reinterpret_cast<ptruint>(p); }
	void Reset() noexcept;
};

template <class T>
class CellT : public CellData {
public:
	explicit CellT(T t) : t(std::move(t)) {}

	Upp::Value  GetData() const override { return t; }
	Upp::String GetDataString() const override { return String().Cat() << t; }

private:
	T t;
};

template <>
class CellT<Value> : public CellData {
public:
	explicit CellT(const Upp::Value& v, const Upp::Convert& conv = Upp::StdConvert())
		: value(v)
		, convert(&conv)
	{
	}

	Upp::Value  GetData() const override { return value; }
	Upp::String GetDataString() const override { return convert->Format(value); }

private:
	Upp::Value          value;
	const Upp::Convert* convert;
};

template <>
class CellT<String> : public CellData {
public:
	explicit CellT(const Upp::String& text, bool isT = false)
		: text(text)
		, isT(isT)
	{
	}

	const char* GetDataPChar() const override
	{
		return isT ? t_(text) : static_cast<const char*>(text);
	}
	Upp::Value  GetData() const override { return GetDataString(); }
	Upp::String GetDataString() const override { return isT ? Upp::String(t_(text)) : text; }

private:
	Upp::String text;
	bool        isT;
};
