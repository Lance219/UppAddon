#pragma once

#include "FieldDef.h"

BEGIN_NAMESPACE_LZ

namespace detail {
template <class T>
struct FieldGetRet {
	static inline const T& cast(FieldTypeId, const void* p) noexcept
	{
		return *static_cast<const T*>(p);
	}
};

template <>
struct FieldGetRet<bit> {
	static inline bool cast(FieldTypeId tid, const void* p) noexcept
	{
		return tid == FT_BIT ? (p != nullptr) : *static_cast<const bool*>(p);
	}
};

template <>
struct FieldGetRet<bool> {
	static inline bool cast(FieldTypeId tid, const void* p) noexcept
	{
		return tid == FT_BIT ? (p != nullptr) : *static_cast<const bool*>(p);
	}
};
} // namespace detail

template <bool IsConst>
class FieldDef::BasicFieldValue {
public:
	using BasePtr = std::conditional_t<IsConst, const void*, void*>;
	using CharPtr = std::conditional_t<IsConst, const char*, char*>;

	BasicFieldValue(const FieldDef* fldDef, BasePtr base) noexcept
		: fldDef(fldDef)
		, base(base)
	{
	}

	BasicFieldValue(const BasicFieldValue&) noexcept = default;

	// Implicit mutable -> const conversion
	BasicFieldValue(const BasicFieldValue<false>& rhs) noexcept
		requires IsConst
		: fldDef(rhs.fldDef)
		, base(rhs.base)
	{
	}

	// Fast, const-correct read access to the stored object.
	// Unifies FT_BOOL and FT_BIT when reading as bool or bit.
	template <class T>
	typename ConstReturn<T>::type Get() const
	{
#ifdef _DEBUG
		auto id = Type2Id<lz::TrimIntegral<T>>::id;
		const bool compat = (fldDef->tid == id) ||
		                    ((id == FT_BOOL || id == FT_BIT) &&
		                     (fldDef->tid == FT_BOOL || fldDef->tid == FT_BIT));
		if(!compat) {
			String s;
			s << __FILE__ << ':' << __LINE__ << "[DataSet][" << fldDef->name
			  << "] using data type " << TypeName(fldDef->tid) << " as type "
			  << TypeName(id) << " is not safe. Please double check!";
			LOG(s);
		}
		ASSERT(compat);
#endif
		return detail::FieldGetRet<T>::cast(fldDef->tid, DoGet());
	}

	// Fast mutable reference access (caller is responsible for MarkAsSet if writing to a NULL field).
	template <class T>
	typename Return<T>::type As()
		requires (!IsConst)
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

	// Null-safe typed getter with default fallback.
	template <class T>
	T GetOr(const T& defaultVal) const
	{
		if(IsNull())
			return defaultVal;
		using RawT = std::remove_cvref_t<T>;
		if constexpr(std::is_same_v<RawT, bit> || std::is_same_v<RawT, bool>) {
			if(fldDef->tid == FT_BOOL || fldDef->tid == FT_BIT)
				return Get<bool>();
			bool tmp = false;
			Get(tmp);
			return tmp;
		}
		else {
			auto id = Type2Id<lz::TrimIntegral<RawT>>::id;
			if(fldDef->tid == id && id != FT_UNKNOWN)
				return Get<RawT>();
			RawT tmp{};
			Get(tmp);
			return tmp;
		}
	}

	String GetOr(const char* defaultVal) const
	{
		if(IsNull())
			return defaultVal ? String(defaultVal) : String();
		if(fldDef->tid == FT_STRING)
			return Get<String>();
		String tmp;
		Get(tmp);
		return tmp;
	}

	// Null-safe optional getter.
	template <class T>
	std::optional<T> TryGet() const
	{
		if(IsNull())
			return std::nullopt;
		using RawT = std::remove_cvref_t<T>;
		if constexpr(std::is_same_v<RawT, bit> || std::is_same_v<RawT, bool>) {
			if(fldDef->tid == FT_BOOL || fldDef->tid == FT_BIT)
				return Get<bool>();
			bool tmp = false;
			Get(tmp);
			return tmp;
		}
		else {
			auto id = Type2Id<lz::TrimIntegral<RawT>>::id;
			if(fldDef->tid == id && id != FT_UNKNOWN)
				return Get<RawT>();
			RawT tmp{};
			Get(tmp);
			return tmp;
		}
	}

	template <class T>
	void Set(const T& v)
		requires (!IsConst &&
		          !std::is_same_v<std::remove_cvref_t<T>, char*> &&
		          !std::is_same_v<std::remove_cvref_t<T>, const char*> &&
		          !std::is_bounded_array_v<std::remove_cvref_t<T>>)
	{
		using RawT = std::remove_cvref_t<T>;
		using NormT = lz::TrimIntegral<RawT>;
		constexpr auto srcid = Type2Id<NormT>::id;

		if constexpr(std::is_same_v<RawT, bool>) {
			if(fldDef->tid == FT_BIT) {
				lz::SetBit(base, fldDef->start, v);
				MarkAsSet();
				return;
			}
		}

		if constexpr(srcid != FT_UNKNOWN && srcid != FT_BIT &&
		             (std::is_copy_assignable_v<NormT> ||
		              (std::is_trivially_default_constructible_v<NormT> &&
		               std::is_trivially_copyable_v<NormT>))) {
			if(fldDef->tid == srcid) [[likely]] {
				*reinterpret_cast<NormT*>(location()) = static_cast<NormT>(v);
				MarkAsSet();
				return;
			}
		}
		DoSet(&v, srcid);
	}

	template <class T>
	void Set(T&& v)
		requires (!IsConst &&
		          !std::is_lvalue_reference_v<T> &&
		          !std::is_same_v<std::remove_cvref_t<T>, char*> &&
		          !std::is_same_v<std::remove_cvref_t<T>, const char*> &&
		          !std::is_bounded_array_v<std::remove_cvref_t<T>>)
	{
		using RawT = std::remove_cvref_t<T>;
		using NormT = lz::TrimIntegral<RawT>;
		constexpr auto srcid = Type2Id<NormT>::id;

		if constexpr(std::is_same_v<RawT, bool>) {
			if(fldDef->tid == FT_BIT) {
				lz::SetBit(base, fldDef->start, v);
				MarkAsSet();
				return;
			}
		}

		if constexpr(srcid != FT_UNKNOWN && srcid != FT_BIT &&
		             (std::is_move_assignable_v<NormT> ||
		              (std::is_trivially_default_constructible_v<NormT> &&
		               std::is_trivially_copyable_v<NormT>))) {
			if(fldDef->tid == srcid) [[likely]] {
				if constexpr(std::is_same_v<RawT, NormT>)
					*reinterpret_cast<NormT*>(location()) = std::move(v);
				else
					*reinterpret_cast<NormT*>(location()) = static_cast<NormT>(v);
				MarkAsSet();
				return;
			}
		}
		DoSet(&v, srcid);
	}

	void Set(const char* v)
		requires (!IsConst)
	{
		DoSet(v, FT_PCHAR);
	}

	void Set(char* v)
		requires (!IsConst)
	{
		DoSet(const_cast<const char*>(v), FT_PCHAR);
	}

	void SetBit(bool v)
		requires (!IsConst)
	{
		ASSERT(fldDef->tid == FT_BIT);
		lz::SetBit(base, fldDef->start, v);
		MarkAsSet();
	}

	template <class T>
	operator T() const
	{
		lz::TrimIntegral<T> t{};
		return static_cast<T>(Get(t));
	}

	template <class T>
	BasicFieldValue& operator=(T&& rhs)
		requires (!IsConst)
	{
		Set(std::forward<T>(rhs));
		return *this;
	}

	BasicFieldValue& operator=(const char* rhs)
		requires (!IsConst)
	{
		Set(rhs);
		return *this;
	}

	BasicFieldValue& operator=(char* rhs)
		requires (!IsConst)
	{
		Set(rhs);
		return *this;
	}

	inline bool IsNull() const noexcept;
	void SetNull()
		requires (!IsConst);

	String ToString() const;

	const FieldDef& GetFieldDef() const noexcept { return *fldDef; }

	inline char* location() noexcept
		requires (!IsConst)
	{
		ASSERT(fldDef->tid != FT_BIT);
		return static_cast<char*>(base) + fldDef->start;
	}

	inline const char* location() const noexcept
	{
		ASSERT(fldDef->tid != FT_BIT);
		return static_cast<const char*>(base) + fldDef->start;
	}

	inline void MarkAsSet() noexcept
		requires (!IsConst);

	inline void MarkAsNotSet() noexcept
		requires (!IsConst);

	const void* DoGet() const noexcept;
	void DoSet(const void* data, FieldTypeId inTid)
		requires (!IsConst);

private:
	const FieldDef* fldDef;
	BasePtr base;

	void* DoGet(void* dest, FieldTypeId destTid) const;

	template <bool>
	friend class BasicFieldValue;
	friend class RecordSet;
};

template <bool IsConst>
inline bool FieldDef::BasicFieldValue<IsConst>::IsNull() const noexcept
{
	return fldDef->FieldIsNull(base);
}

template <bool IsConst>
inline void FieldDef::BasicFieldValue<IsConst>::MarkAsSet() noexcept
	requires (!IsConst)
{
	fldDef->MarkAsSet(base);
}

template <bool IsConst>
inline void FieldDef::BasicFieldValue<IsConst>::MarkAsNotSet() noexcept
	requires (!IsConst)
{
	fldDef->MarkAsNotSet(base);
}

template <bool IsConst>
inline const void* FieldDef::BasicFieldValue<IsConst>::DoGet() const noexcept
{
	return fldDef->tid == FT_BIT
	           ? (GetBit(base, fldDef->start) ? reinterpret_cast<const void*>(ptruint(1)) : nullptr)
	           : static_cast<const void*>(location());
}

inline String& operator<<(String& lhs, const FieldDef::FieldValue& rhs)
{
	String s;
	return lhs << rhs.Get(s);
}

inline String& operator<<(String& lhs, const FieldDef::ConstFieldValue& rhs)
{
	String s;
	return lhs << rhs.Get(s);
}

Upp::String SqlFieldValue(FieldDef::ConstFieldValue v);

END_NAMESPACE
