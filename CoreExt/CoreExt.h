#pragma once

#include <Core/Core.h>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>
#include <utility>

#define BEGIN_NAMESPACE_LZ namespace lz {
#define END_NAMESPACE }

#define OUT

BEGIN_NAMESPACE_LZ
#include "bits/using_upp_names.h"
#include "bits/IntOfSize.hpp"

enum class tribool : char {
	False, No      = False, Off = False,
	True,  Yes     = True,  On  = Yes,
	Null,  Unknown = Null
};

inline String AsString(tribool b)
{
	return Upp::String(b == tribool::Null ? "Null" : b == tribool::True ? "True" : "False");
}

// Compile-time string literal wrapper guaranteeing static storage duration,
// allowing readonly consumers to store pointers without copying or freeing.
class StrLiteral {
public:
	constexpr StrLiteral() = default;
	constexpr StrLiteral(const StrLiteral&) = default;
	explicit constexpr StrLiteral(const char* s) : p(s) {}

	constexpr operator const char*() const { return p; }
	constexpr const char* get() const { return p; }

private:
	const char* p = nullptr;
};

inline constexpr StrLiteral operator""_z(const char* str, std::size_t)
{
	return StrLiteral(str);
}

// Strict-aliasing-safe tagged pointer wrapper storing tag bits in low alignment bits.
template <class T>
class TaggedPtr {
public:
	constexpr TaggedPtr() noexcept = default;
	explicit TaggedPtr(T* ptr, ptruint tag = 0) noexcept
		: raw(reinterpret_cast<ptruint>(ptr) | tag) {}

	T* Ptr(ptruint mask = ~ptruint(3)) const noexcept
	{
		return reinterpret_cast<T*>(raw & mask);
	}
	ptruint Tag(ptruint mask = ptruint(3)) const noexcept { return raw & mask; }
	ptruint Raw() const noexcept { return raw; }

	void Set(T* ptr, ptruint tag = 0) noexcept
	{
		raw = reinterpret_cast<ptruint>(ptr) | tag;
	}
	void SetRaw(ptruint v) noexcept { raw = v; }
	void SetTag(ptruint tag, ptruint mask = ptruint(3)) noexcept
	{
		raw = (raw & ~mask) | (tag & mask);
	}

	explicit operator bool() const noexcept { return raw != 0; }
	bool operator==(const TaggedPtr&) const noexcept = default;

private:
	ptruint raw = 0;
};

// Pure Core EAN/UPC check-digit calculation (returns '\0' on invalid/empty input).
inline char UpcCheckDigit(std::string_view numbers) noexcept
{
	if(numbers.empty())
		return '\0';
	int sum = 0;
	for(std::size_t i = numbers.size(); i > 0; --i) {
		char ch = numbers[i - 1];
		if(ch < '0' || ch > '9')
			return '\0';
		int digit = ch - '0';
		std::size_t from_right = numbers.size() - i;
		sum += (from_right % 2 == 0) ? digit * 3 : digit;
	}
	return static_cast<char>('0' + (10 - (sum % 10)) % 10);
}

inline char UpcCheckDigit(const char* numbers) noexcept
{
	return numbers ? UpcCheckDigit(std::string_view(numbers)) : '\0';
}

END_NAMESPACE

template <>
inline bool Upp::IsNull(const lz::tribool& b)
{
	return b == lz::tribool::Null;
}
