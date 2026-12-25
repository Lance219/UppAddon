template <class T> class CellT;

class CellData
{

	public:
		virtual ~CellData() {}

		virtual const char * GetDataPChar() const
		{
			return nullptr;
		}

		virtual String GetDataString() const
		{
			return Null;
		}

		virtual Value GetData() const
		{
			return Null;
		}

		virtual Ctrl* GetCtrl() const
		{
			return nullptr;
		}

		virtual const CellFormat* GetFormat() const
		{
			return nullptr;
		}

};


class Cell : public Moveable<Cell>
{

	public:
		~Cell();
		Cell() : pCellData ( nullptr ) {}
		Cell ( std::nullptr_t ) : Cell() {}

		template <class T>
		Cell ( T&& t )
		{
			if constexpr (std::is_convertible_v< std::remove_cvref_t<T>, Ctrl*>)
			{
				std::construct_at(this, (Ctrl*)t, false);
			}else{
				pCellData = new CellT ( std::forward<T>(t) );
			}
		}

		Cell ( StrLiteral text, bool isT = false );
		Cell ( String s );

		Cell ( Ctrl * ctrl, bool owned = false )
		{
			if ( ctrl != nullptr )
				MaskAsCtrlPointer ( MarkAsOwned ( ctrl, owned ) );
			else
				pCellData = nullptr;
		}

		Cell ( Cell && cell ) : Cell()
		{
			pCellData      = cell.pCellData;
			cell.pCellData = nullptr;
		}

		Cell ( const Cell& ) = delete;
		Cell& operator = ( Cell && cell )
		{
			if(this != &cell) {
				this->~Cell();
				std::construct_at(this, std::move(cell));
			}
			return *this;
		}

		template<CtrlClass T, typename...Args>
		T& Create ( Args && ...args )
		{
			T * t;
			{
				One<T> p;

				p.Create ( std::forward<Args>(args)... );
				t = p.Detach();
			}

			this->~Cell();
			std::construct_at(this, t, true);
			return *t;
		}

		bool IsEmpty() const { return pCellData == nullptr; }

		const char * GetDataPChar() const;

		String GetDataString() const
		{
			if(!pCellData)
				return String();
			if(GetFlags() == 3)
				return Upp::AsString(GetCtrl()->GetData());
			return GetFlags() ? String(GetDataPChar()) : pCellData->GetDataString();
		}

		Value GetData() const
		{
			if(!pCellData)
				return Null;
			if(GetFlags() == 3)
				return GetCtrl()->GetData();
			return GetFlags() ? Value(GetDataPChar()) : pCellData->GetData();
		}

		Ctrl* GetCtrl() const
		{
			if(GetFlags() == 3)
				return reinterpret_cast<Ctrl*>(lz::AsUInt(pCellData) - 3);
			return pCellData && !GetFlags() ? pCellData->GetCtrl() : nullptr;
		}

		const CellFormat& GetFormat() const
		{
			const CellFormat* fmt = pCellData && !GetFlags() ? pCellData->GetFormat() : nullptr;
			return fmt ? *fmt : CellFormat::NullCellFormat();
		}

		static const Cell& NullCell()
		{
			static Cell cell;
			return cell;
		}

	private:
		CellData * pCellData = nullptr;
		// 0 = ordinary cell, 1 = literal, 2 = translated literal, 3 = control.
		int GetFlags() const { return lz::AsUInt(pCellData) & 3; }

		void MaskAsCtrlPointer(Ctrl* ctrl)
		{
			lz::AsUInt(pCellData) = lz::AsUInt(ctrl) + 3;
		}
};

template <class T>

class CellT : public CellData
{

	public:
		//CellT(const T& t) :t(t){}
		CellT ( T t ) : t ( t ) {}

		virtual Upp::Value GetData() const
		{
			return t;
		}

		virtual Upp::String GetDataString() const
		{
			return String().Cat() << t;
		}

	private:
		T t;
};


class CellPChar : public CellData
{

	public:
		CellPChar ( const char * text, bool isT = false )
				: text ( text ), isT ( isT )
		{
		}

		const char * GetDataPChar() const override
		{
			return isT ? t_ ( text ) : text;
	}

		Upp::Value GetData() const override
		{
			return CellPChar::GetDataPChar();
	}

		Upp::String GetDataString() const override
		{
			return CellPChar::GetDataPChar();
	}

	private:
		const char * text;
		bool		 isT;
};


template<>

class CellT<Value> : public CellData
{

	public:
		CellT ( const Upp::Value& v, const Upp::Convert& conv = Upp::StdConvert() )
				: value ( v ), convert ( &conv )
		{
		}

		virtual Upp::Value GetData() const
		{
			return value;
		}

		virtual Upp::String GetDataString() const
		{
			return convert->Format ( value );
		}

	private:
		Upp::Value value;
		const Upp::Convert* convert;
};

template<>

class CellT<String> : public CellData
{

	public:
		CellT ( const Upp::String& text, bool isT = false )
				: text ( text ), isT ( isT )
		{
		}

		virtual const char * GetDataPChar() const
		{
			return isT ? t_ ( text ) : static_cast<const char*> ( text );
		}

		virtual Upp::Value GetData() const
		{
			return GetDataString();
		}

		virtual Upp::String GetDataString() const
		{
			return isT ? Upp::String ( t_ ( text ) ) : Upp::String ( text );
		}

	private:
		Upp::String text;
		bool	isT;
};

