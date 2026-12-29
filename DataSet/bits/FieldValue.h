class RecordSet;
class FieldDef;

class FieldDef::FieldValue {
public:
	FieldValue(const FieldDef* fldDef, void* base)
		: fldDef(fldDef)
		, base(base)
	{
	}

	// Fast, const-correct read access to the stored object.
	template <class T>
	typename ConstReturn<T>::type Get() const;

	// Fast mutable reference access (caller is responsible for MarkAsSet if writing to a NULL field).
	template <class T>
	typename Return<T>::type As() const
	{
		if constexpr(std::is_same_v<T, bit>)
			return Get<bit>();
		else
			return const_cast<typename Return<T>::type>(Get<T>());
	}

	// Safe read with type conversion when necessary.
	template <class T>
	T& Get(T& var) const
	{
		DoGet(&var, Type2Id<lz::TrimIntegral<T>>::id);
		return var;
	}

	template <class T>
	void Set(const T& v)
	{
		auto srcid = Type2Id<lz::TrimIntegral<T>>::id;

		if constexpr(std::is_copy_assignable_v<T> ||
		             (std::is_trivially_default_constructible_v<T> && std::is_trivially_copyable_v<T>)) {
			if(fldDef->tid == srcid) [[likely]] {
				*reinterpret_cast<T*>(location()) = v;
				MarkAsSet();
				return;
			}
		}
		DoSet(&v, srcid);
	}

	void Set(const char* v) { DoSet(v, FT_PCHAR); }
	void Set(char* v) { DoSet(const_cast<const char*>(v), FT_PCHAR); }

	void SetBit(bool v)
	{
		ASSERT(fldDef->tid == FT_BIT);
		lz::SetBit(base, fldDef->start, v);
		MarkAsSet();
	}

	template <class T>
	operator T() const
	{
		lz::TrimIntegral<T> t;
		return Get(t);
	}

	template <class T>
	typename Type2Id<lz::TrimIntegral<T>>::return_type operator=(const T& rhs)
	{
		Set(rhs);
		return rhs;
	}

	inline bool IsNull() const;
	void SetNull();

	inline const char* GetRowBase();
	String ToString() const;

	const FieldDef& GetFieldDef() const { return *fldDef; }

	inline char* location()
	{
		return const_cast<char*>(const_cast<const FieldValue&>(*this).location());
	}

	inline const char* location() const;

	void MarkAsSet();
	void MarkAsNotSet();

	const void* DoGet() const;
	void DoSet(const void* data, FieldTypeId inTid);

private:
	const FieldDef* fldDef;
	void* base;

	void* DoGet(void* dest, FieldTypeId destTid) const;

	friend class RecordSet;
};
