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
	
	Iterator(const RecordSet* rset, int index) : rset(rset), index(index)
	{
		SyncRow();
	}

	reference operator*() { SyncRow(); return row; }
	const Record& operator*() const { SyncRow(); return row; }
	pointer operator->() { SyncRow(); return &row; }
	const Record* operator->() const { SyncRow(); return &row; }

	// Indexing a proxy iterator must not advance it or return a reference to
	// a temporary iterator's record.
	Record operator[](difference_type n) const { return *(*this + n); }

	Iterator& operator++() { return *this += 1; }
	Iterator& operator--() { return *this -= 1; }
	Iterator operator++(int) { Iterator old(*this); ++*this; return old; }
	Iterator operator--(int) { Iterator old(*this); --*this; return old; }

	Iterator& operator+=(difference_type n)
	{
		index += int(n);
		return *this;
	}
	Iterator& operator-=(difference_type n) { return *this += -n; }
	Iterator operator+(difference_type n) const { Iterator i(*this); return i += n; }
	Iterator operator-(difference_type n) const { return *this + (-n); }
	friend Iterator operator+(difference_type n, Iterator i) { return i += n; }

	difference_type operator-(const Iterator& other) const
	{
		ASSERT(rset == other.rset);
		return difference_type(index) - difference_type(other.index);
	}
	std::strong_ordering operator<=>(const Iterator& rhs) const
	{
		ASSERT(rset == rhs.rset);
		return index <=> rhs.index;
	}
	bool operator==(const Iterator& rhs) const
	{
		return rset == rhs.rset && index == rhs.index;
	}

private:
	void SyncRow() const
	{
		if(rset && index >= 0 && index < rset->RecordCount()) {
			row.rdef = &rset->GetRecordDef();
			row.base = const_cast<char*>(rset->GetRowBase(size_t(index)));
		}
		else {
			row.rdef = rset ? &rset->GetRecordDef() : nullptr;
			row.base = nullptr;
		}
	}

	const RecordSet* rset = nullptr;
	int index = 0;
	mutable Record row;
	friend class RecordSet;
};
