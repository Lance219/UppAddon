#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <CoreExt/CoreExt.h>

#ifndef _WIN32
#include <strings.h>
#endif

// X11 can load FreeType before this header in U++ BLITZ builds.
// Keep its integer macros out of the field type declarations.
#pragma push_macro("FT_INT64")
#pragma push_macro("FT_UINT64")
#undef FT_INT64
#undef FT_UINT64

BEGIN_NAMESPACE_LZ

inline int StrICmp(const char* a, const char* b) noexcept
{
#ifdef _WIN32
	return _stricmp(a, b);
#else
	return strcasecmp(a, b);
#endif
}

inline void SetBit(void* start, size_t offset) noexcept
{
	auto* bytes = static_cast<unsigned char*>(start);
	bytes[offset / 8] |= static_cast<unsigned char>(1u << (offset % 8));
}

inline void UnsetBit(void* start, size_t offset) noexcept
{
	auto* bytes = static_cast<unsigned char*>(start);
	bytes[offset / 8] &= static_cast<unsigned char>(~(1u << (offset % 8)));
}

inline void SetBit(void* start, size_t offset, bool v) noexcept
{
	if(v)
		SetBit(start, offset);
	else
		UnsetBit(start, offset);
}

inline bool GetBit(const void* start, size_t offset) noexcept
{
	const auto* bytes = static_cast<const unsigned char*>(start);
	return (bytes[offset / 8] & static_cast<unsigned char>(1u << (offset % 8))) != 0;
}

inline void ClearBit(void* start, size_t offset) noexcept
{
	UnsetBit(start, offset);
}

bool ParseBool(const char* input, bool& output);

Upp::String sql_quote(const char* s);
Upp::String sql_like(const char* s);
Upp::String SqlQuoteIdentifier(const char* s);

class bit;

// Own a copy of binary data. Database row buffers expire on the next step.
class Blob {
public:
	Blob() = default;
	Blob(const void* source, size_t length)
	{
		if(length && !source)
			throw std::invalid_argument("Missing blob data");
		if(length) {
			data = new char[length];
			std::memcpy(data, source, length);
			len = length;
		}
	}
	Blob(const Blob& b)
		: Blob(b.data, b.len)
	{
	}
	Blob(Blob&& b) noexcept
		: data(b.data)
		, len(b.len)
	{
		b.data = nullptr;
		b.len = 0;
	}
	Blob& operator=(Blob b) noexcept
	{
		std::swap(data, b.data);
		std::swap(len, b.len);
		return *this;
	}
	~Blob() { delete[] data; }

	size_t Length() const noexcept { return len; }
	char* Bytes() noexcept { return data; }
	const char* Bytes() const noexcept { return data; }

private:
	char* data = nullptr;
	size_t len = 0;
};

enum FieldTypeId : unsigned char {
	// Do not reorder or change values of entries 0..16.
	FT_BIT    = 0,
	FT_BOOL   = 1,
	FT_INT8   = 2,
	FT_INT16  = 3,
	FT_INT32  = 4,
	FT_INT64  = 5,
	FT_UINT8  = 6,
	FT_UINT16 = 7,
	FT_UINT32 = 8,
	FT_UINT64 = 9,
	FT_FLOAT  = 10,
	FT_DOUBLE = 11,
	FT_STRING = 12,
	FT_DATE   = 13,
	FT_TIME   = 14,
	FT_BLOB   = 15,
	FT_VALUE  = 16,
	FT_PCHAR,
	FT_UDTSTART,

	FT_UNKNOWN = 255
};

// Compile-time type-to-id conversion
template <typename T>
struct Type2Id {
	using return_type = const T&;
	static constexpr FieldTypeId id = FT_UNKNOWN;
};

template <>
struct Type2Id<bit> {
	using return_type = bool;
	static constexpr FieldTypeId id = FT_BIT;
	static constexpr size_t align = 0;
	static constexpr size_t size = 0;
};

#define STDT2IDENTRY(t, tid)                                                                   \
	template <>                                                                                \
	struct Type2Id<t> {                                                                        \
		using return_type = t;                                                                 \
		static constexpr FieldTypeId id = FT_##tid;                                            \
		static constexpr size_t align = alignof(t);                                            \
		static constexpr size_t size = sizeof(t);                                              \
	}
STDT2IDENTRY(bool, BOOL);
STDT2IDENTRY(std::int8_t, INT8);
STDT2IDENTRY(std::uint8_t, UINT8);
STDT2IDENTRY(std::int16_t, INT16);
STDT2IDENTRY(std::uint16_t, UINT16);
STDT2IDENTRY(std::int32_t, INT32);
STDT2IDENTRY(std::uint32_t, UINT32);
STDT2IDENTRY(std::int64_t, INT64);
STDT2IDENTRY(std::uint64_t, UINT64);
STDT2IDENTRY(float, FLOAT);
STDT2IDENTRY(double, DOUBLE);
STDT2IDENTRY(String, STRING);
STDT2IDENTRY(Date, DATE);
STDT2IDENTRY(Time, TIME);
STDT2IDENTRY(Blob, BLOB);
STDT2IDENTRY(Value, VALUE);
#undef STDT2IDENTRY

// Id-to-type conversion
template <FieldTypeId>
struct Id2Type;

#define Id2TypeEntry(Id, Type)                                                                 \
	template <>                                                                                \
	struct Id2Type<Id> {                                                                       \
		using type = Type;                                                                     \
	}
Id2TypeEntry(FT_BIT, bit);
Id2TypeEntry(FT_BOOL, bool);
Id2TypeEntry(FT_INT8, std::int8_t);
Id2TypeEntry(FT_INT16, std::int16_t);
Id2TypeEntry(FT_INT32, std::int32_t);
Id2TypeEntry(FT_INT64, std::int64_t);
Id2TypeEntry(FT_UINT8, std::uint8_t);
Id2TypeEntry(FT_UINT16, std::uint16_t);
Id2TypeEntry(FT_UINT32, std::uint32_t);
Id2TypeEntry(FT_UINT64, std::uint64_t);
Id2TypeEntry(FT_FLOAT, float);
Id2TypeEntry(FT_DOUBLE, double);
Id2TypeEntry(FT_STRING, String);
Id2TypeEntry(FT_DATE, Date);
Id2TypeEntry(FT_TIME, Time);
Id2TypeEntry(FT_BLOB, Blob);
Id2TypeEntry(FT_VALUE, Value);
#undef Id2TypeEntry

struct TypeInfo {
#ifdef _DEBUG
	FieldTypeId id;
#endif
	const char* name;
	int16 size;
	int16 align;
};

#ifdef _DEBUG
#define L_ENTRY(name, id)                                                                      \
	{                                                                                          \
		id, name, int16(Type2Id<Id2Type<id>::type>::size),                                     \
		    int16(Type2Id<Id2Type<id>::type>::align)                                           \
	}
#else
#define L_ENTRY(name, id)                                                                      \
	{                                                                                          \
		name, int16(Type2Id<Id2Type<id>::type>::size),                                         \
		    int16(Type2Id<Id2Type<id>::type>::align)                                           \
	}
#endif

inline constexpr TypeInfo basic_types[] = {
	L_ENTRY("bit", FT_BIT),
	L_ENTRY("bool", FT_BOOL),
	L_ENTRY("int8", FT_INT8),
	L_ENTRY("int16", FT_INT16),
	L_ENTRY("int32", FT_INT32),
	L_ENTRY("int64", FT_INT64),
	L_ENTRY("uint8", FT_UINT8),
	L_ENTRY("uint16", FT_UINT16),
	L_ENTRY("uint32", FT_UINT32),
	L_ENTRY("uint64", FT_UINT64),
	L_ENTRY("float", FT_FLOAT),
	L_ENTRY("double", FT_DOUBLE),
	L_ENTRY("string", FT_STRING),
	L_ENTRY("date", FT_DATE),
	L_ENTRY("time", FT_TIME),
	L_ENTRY("blob", FT_BLOB),
	L_ENTRY("value", FT_VALUE),
};
#undef L_ENTRY

inline int TypeAlign(FieldTypeId fid) noexcept
{
	if(fid < FT_PCHAR) {
		ASSERT(basic_types[fid].id == fid);
		return basic_types[fid].align;
	}
	return 1;
}

inline int TypeSize(FieldTypeId fid) noexcept
{
	if(fid < FT_PCHAR) {
		ASSERT(basic_types[fid].id == fid);
		return basic_types[fid].size;
	}
	return 0;
}

inline const char* TypeName(FieldTypeId fid) noexcept
{
	if(fid < FT_PCHAR) {
		ASSERT(basic_types[fid].id == fid);
		return basic_types[fid].name;
	}
	return "unknown";
}

FieldTypeId ParseTypeName(const char* name);

template <class T>
struct Return {
	using type = T&;
};

template <>
struct Return<bit> {
	using type = bool;
};

template <class T>
struct ConstReturn {
	using type = const T&;
};

template <>
struct ConstReturn<bit> {
	using type = bool;
};

template <>
struct ConstReturn<bool> {
	using type = bool;
};

int compare(FieldTypeId fid, const void* lhs, const void* rhs);

template <class T>
inline Upp::String SqlFieldValue1(T v)
{
	return Upp::String().Cat() << v;
}

template <>
inline Upp::String SqlFieldValue1<Upp::String>(Upp::String v)
{
	return sql_quote(v);
}

template <>
inline Upp::String SqlFieldValue1<const char*>(const char* v)
{
	return sql_quote(v);
}

template <>
inline Upp::String SqlFieldValue1<Upp::Date>(Upp::Date v)
{
	return Upp::String().Cat() << '\'' << Upp::FormatDate(v, "YYYY-MM-DD") << '\'';
}

template <>
inline Upp::String SqlFieldValue1<Upp::Time>(Upp::Time v)
{
	return Upp::String().Cat() << '\'' << Upp::FormatTime(v, "YYYY-MM-DD hh:mm:ss") << '\'';
}

template <class T>
inline Upp::String SqlFieldValue(T v)
{
	if(Upp::IsNull(v))
		return "NULL";
	return SqlFieldValue1(v);
}

template <>
inline Upp::String SqlFieldValue<const char*>(const char* v)
{
	if(v == nullptr)
		return "NULL";
	return SqlFieldValue1(v);
}

END_NAMESPACE

#pragma pop_macro("FT_UINT64")
#pragma pop_macro("FT_INT64")
