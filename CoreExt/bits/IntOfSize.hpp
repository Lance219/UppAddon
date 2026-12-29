#pragma once

namespace _detail {
	template <unsigned>
	struct IntOfSize_;

	template <unsigned>
	struct UIntOfSize_;

	template <> struct IntOfSize_<1>  { using type = std::int8_t; };
	template <> struct IntOfSize_<2>  { using type = std::int16_t; };
	template <> struct IntOfSize_<4>  { using type = std::int32_t; };
	template <> struct IntOfSize_<8>  { using type = std::int64_t; };

	template <> struct UIntOfSize_<1> { using type = std::uint8_t; };
	template <> struct UIntOfSize_<2> { using type = std::uint16_t; };
	template <> struct UIntOfSize_<4> { using type = std::uint32_t; };
	template <> struct UIntOfSize_<8> { using type = std::uint64_t; };

	template <typename T>
	struct TrimIntegral {
		using type = T;
	};
	template <>
	struct TrimIntegral<bool> {
		using type = bool;
	};
	template <std::signed_integral T>
	struct TrimIntegral<T> {
		using type = typename IntOfSize_<sizeof(T)>::type;
	};
	template <std::unsigned_integral T>
	struct TrimIntegral<T> {
		using type = typename UIntOfSize_<sizeof(T)>::type;
	};
}

template <unsigned N>
using IntOfSize = typename _detail::IntOfSize_<N>::type;

template <unsigned N>
using UIntOfSize = typename _detail::UIntOfSize_<N>::type;

using ptrint  = std::intptr_t;
using ptruint = std::uintptr_t;

// Collapse distinct integral types of identical size and signedness (e.g. long vs int/long long).
template <typename T>
using TrimIntegral = typename _detail::TrimIntegral<T>::type;

template <class T>
inline ptrint PtrToInt(const T* p) noexcept
{
	return reinterpret_cast<ptrint>(p);
}

template <class T>
inline ptruint PtrToUInt(const T* p) noexcept
{
	return reinterpret_cast<ptruint>(p);
}

template <class T>
inline T* UIntToPtr(ptruint v) noexcept
{
	return reinterpret_cast<T*>(v);
}
