class RecordSet::Record // act as the reference class
{
		friend class Iterator;
		friend class RecordSet;

	public:
	Record() = default;
		Record ( const RecordDef* rdef, void * base ) : rdef ( rdef ), base ( base ) {}

		Record(const Record&) = default;
		Record& operator=(const Record&) = default;

		FieldValue operator[] ( int fieldIndex )
		{
			if(!rdef || !base || fieldIndex < 0 || fieldIndex >= rdef->GetFieldCount())
				throw std::out_of_range("Invalid field index");
			return FieldValue ( &rdef->GetFieldDef ( fieldIndex ), base );
		}

		const FieldValue operator[] ( int fieldIndex ) const
		{
			if(!rdef || !base || fieldIndex < 0 || fieldIndex >= rdef->GetFieldCount())
				throw std::out_of_range("Invalid field index");
			return FieldValue ( &rdef->GetFieldDef ( fieldIndex ), base );
		}

		FieldValue operator[] ( char * fieldName )
		{
			return ( *this ) [ rdef->GetFieldIndex ( const_cast<const char*> ( fieldName ) ) ];
		}

		const FieldValue operator[] ( char * fieldName ) const
		{
			return ( *this ) [ rdef->GetFieldIndex ( const_cast<const char*> ( fieldName ) ) ];
		}

		FieldValue operator[] ( const char * fieldName )
		{
			return ( *this ) [ rdef->GetFieldIndex ( fieldName ) ];
		}

		const FieldValue operator[] ( const char * fieldName ) const
		{
			return ( *this ) [ rdef->GetFieldIndex ( fieldName ) ];
		}

		String ToString() const
		{
			String s;

			if ( rdef != nullptr )
				for ( int i = 0; i < rdef->GetFieldCount();++i )
					s << ( *this ) [i] << ',';

			return s;
		}

	protected:
		const RecordDef* rdef = nullptr;
		void  * base = nullptr;
};


class RecordSet::Iterator
{
public:
	using value_type = RecordSet::Record;
	using difference_type = std::ptrdiff_t;
	using pointer = value_type*;
	using reference = value_type&;
	using iterator_category = std::random_access_iterator_tag;
	
	Iterator(const RecordDef* def, void* base) : row(def, base) {}

	reference operator*() { return row; }
	const Record& operator*() const { return row; }
	pointer operator->() { return &row; }
	const Record* operator->() const { return &row; }

	// Indexing a proxy iterator must not advance it or return a reference to
	// a temporary iterator's record.
	Record operator[](difference_type n) const { return *(*this + n); }

	Iterator& operator++() { return *this += 1; }
	Iterator& operator--() { return *this -= 1; }
	Iterator operator++(int) { Iterator old(*this); ++*this; return old; }
	Iterator operator--(int) { Iterator old(*this); --*this; return old; }

	Iterator& operator+=(difference_type n)
	{
		if(n)
			row.base = static_cast<char*>(row.base) + n * row.rdef->GetRecordSize();
		return *this;
	}
	Iterator& operator-=(difference_type n) { return *this += -n; }
	Iterator operator+(difference_type n) const { Iterator i(*this); return i += n; }
	Iterator operator-(difference_type n) const { return *this + (-n); }
	friend Iterator operator+(difference_type n, Iterator i) { return i += n; }

	difference_type operator-(const Iterator& other) const
	{
		ASSERT(row.rdef == other.row.rdef);
		if(row.base == other.row.base)
			return 0;
		return (static_cast<char*>(row.base) - static_cast<char*>(other.row.base))
		     / row.rdef->GetRecordSize();
	}
	std::strong_ordering operator<=>(const Iterator& rhs) const
	{
		ASSERT(row.rdef == rhs.row.rdef);
		return row.base <=> rhs.row.base;
	}
	bool operator==(const Iterator& rhs) const
	{
		return row.rdef == rhs.row.rdef && row.base == rhs.row.base;
	}

private:
	Record row;
	friend class RecordSet;
};
