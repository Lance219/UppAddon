// Lightweight row proxy over a RecordSet slot.
template <bool IsConst>
class RecordSet::BasicRecord {
	template <bool>
	friend class BasicIterator;
	template <bool>
	friend class BasicRecord;
	friend class RecordSet;

public:
	using BasePtr = std::conditional_t<IsConst, const void*, void*>;
	using ValueProxy = std::conditional_t<IsConst, ConstFieldValue, FieldValue>;

	BasicRecord() noexcept = default;
	BasicRecord(const RecordDef* rdef, BasePtr base) noexcept
		: rdef(rdef)
		, base(base)
	{
	}

	BasicRecord(const BasicRecord&) noexcept = default;
	BasicRecord& operator=(const BasicRecord&) noexcept = default;

	// Implicit mutable Record -> ConstRecord conversion
	BasicRecord(const BasicRecord<false>& rhs) noexcept
		requires IsConst
		: rdef(rhs.rdef)
		, base(rhs.base)
	{
	}

	FieldValue operator[](int fieldIndex)
		requires (!IsConst)
	{
		if(!rdef || !base || fieldIndex < 0 || fieldIndex >= rdef->GetFieldCount())
			throw std::out_of_range("Invalid field index");
		return FieldValue(&rdef->GetFieldDef(fieldIndex), base);
	}

	ConstFieldValue operator[](int fieldIndex) const
	{
		if(!rdef || !base || fieldIndex < 0 || fieldIndex >= rdef->GetFieldCount())
			throw std::out_of_range("Invalid field index");
		return ConstFieldValue(&rdef->GetFieldDef(fieldIndex), base);
	}

	FieldValue operator[](const char* fieldName)
		requires (!IsConst)
	{
		if(!rdef || !base)
			throw std::out_of_range("Invalid record");
		return (*this)[rdef->GetFieldIndex(fieldName)];
	}

	ConstFieldValue operator[](const char* fieldName) const
	{
		if(!rdef || !base)
			throw std::out_of_range("Invalid record");
		return (*this)[rdef->GetFieldIndex(fieldName)];
	}

	int GetFieldCount() const noexcept { return rdef ? rdef->GetFieldCount() : 0; }
	bool IsValid() const noexcept { return rdef != nullptr && base != nullptr; }

	String ToString() const
	{
		String s;
		if(rdef && base) {
			const int fc = rdef->GetFieldCount();
			for(int i = 0; i < fc; ++i)
				s << (*this)[i] << ',';
		}
		return s;
	}

protected:
	const RecordDef* rdef = nullptr;
	BasePtr base = nullptr;
};

template <bool IsConst>
class RecordSet::BasicIterator {
	template <bool>
	friend class BasicIterator;
	friend class RecordSet;

public:
	using value_type = BasicRecord<IsConst>;
	using difference_type = std::ptrdiff_t;
	using reference = value_type;
	using iterator_category = std::random_access_iterator_tag;

	struct ArrowProxy {
		value_type rec;
		value_type* operator->() noexcept { return &rec; }
		const value_type* operator->() const noexcept { return &rec; }
	};
	using pointer = ArrowProxy;

	BasicIterator() noexcept = default;
	BasicIterator(const RecordSet* rset, int index) noexcept
		: rset(rset)
		, index(index)
	{
	}
	BasicIterator(const BasicIterator&) noexcept = default;
	BasicIterator& operator=(const BasicIterator&) noexcept = default;

	// Implicit mutable Iterator -> ConstIterator conversion
	BasicIterator(const BasicIterator<false>& rhs) noexcept
		requires IsConst
		: rset(rhs.rset)
		, index(rhs.index)
	{
	}

	value_type operator*() const noexcept { return MakeRecord(index); }
	ArrowProxy operator->() const noexcept { return ArrowProxy{MakeRecord(index)}; }
	value_type operator[](difference_type n) const noexcept { return MakeRecord(index + int(n)); }

	BasicIterator& operator++() noexcept { return *this += 1; }
	BasicIterator& operator--() noexcept { return *this -= 1; }
	BasicIterator operator++(int) noexcept
	{
		BasicIterator old(*this);
		++*this;
		return old;
	}
	BasicIterator operator--(int) noexcept
	{
		BasicIterator old(*this);
		--*this;
		return old;
	}

	BasicIterator& operator+=(difference_type n) noexcept
	{
		index += int(n);
		return *this;
	}
	BasicIterator& operator-=(difference_type n) noexcept { return *this += -n; }
	BasicIterator operator+(difference_type n) const noexcept
	{
		BasicIterator i(*this);
		return i += n;
	}
	BasicIterator operator-(difference_type n) const noexcept { return *this + (-n); }
	friend BasicIterator operator+(difference_type n, BasicIterator i) noexcept { return i += n; }

	difference_type operator-(const BasicIterator& other) const noexcept
	{
		ASSERT(rset == other.rset);
		return difference_type(index) - difference_type(other.index);
	}
	std::strong_ordering operator<=>(const BasicIterator& rhs) const noexcept
	{
		ASSERT(rset == rhs.rset);
		return index <=> rhs.index;
	}
	bool operator==(const BasicIterator& rhs) const noexcept
	{
		return rset == rhs.rset && index == rhs.index;
	}

private:
	value_type MakeRecord(int rowIdx) const noexcept
	{
		if(rset && rowIdx >= 0 && rowIdx < rset->RecordCount()) {
			const char* ptr = rset->GetRowBase(size_t(rowIdx));
			if constexpr(IsConst)
				return value_type(&rset->GetRecordDef(), ptr);
			else
				return value_type(&rset->GetRecordDef(), const_cast<char*>(ptr));
		}
		return value_type(rset ? &rset->GetRecordDef() : nullptr, nullptr);
	}

	const RecordSet* rset = nullptr;
	int index = 0;
};
