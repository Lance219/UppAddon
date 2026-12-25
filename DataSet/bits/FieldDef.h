
class RecordDef;

class FieldDef
{

	public:
		class FieldValue;
		
		FieldDef(FieldTypeId id = FT_UNKNOWN, const char *name = "", unsigned = 1, bool nullable = true)
			: tid(id), nullable(nullable), start(0), nullbit(unsigned(-1))
		{
			snprintf(this->name, sizeof(this->name), "%.*s", int(max_name_len), name ? name : "");
		}

		FieldDef& SetNullable(bool v = true){
			nullable = static_cast<std::int8_t>(v);
			return *this;
		}

		bool IsNullable() const
		{
			return nullable;
		}

		size_t SizeInBits() const
		{
			return tid == FT_BIT ? 1 : 8*TypeSize();
		}

		size_t TypeAlign() const
		{
			return lz::TypeAlign ( tid );
		}

		size_t TypeSize() const
		{
			return lz::TypeSize ( tid );
		}

		unsigned GetStart() const
		{
			return start;
		}

		const char * GetFieldName() const
		{
			return name;
		}


		size_t GetFieldSize() const
		{
			return TypeSize();
		}


		bool FieldIsNull ( const void * base ) const
		{
			return IsNullable() && !lz::GetBit ( base, nullbit );
		}

		void MarkAsSet ( void * base )noexcept
		{
			if ( IsNullable() )
			{
				SetBit ( base, nullbit );
			}
		}

		void MarkAsNotSet ( void *base )
		{
			if ( IsNullable() )
				UnsetBit ( base, nullbit );
		}

		const static size_t max_name_len = 61;

		FieldTypeId GetFieldType() const
		{
			return tid;
		}

	protected:
		FieldTypeId tid;
		std::int8_t nullable;
		char        name[max_name_len+1];

		unsigned	start;
		unsigned	nullbit;


		friend class RecordDef;

		friend class FieldValue;

		friend class RecordSet;
};

