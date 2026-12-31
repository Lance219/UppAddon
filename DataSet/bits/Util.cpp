#include "../DataSet.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>

BEGIN_NAMESPACE_LZ

int TypeAlign(FieldTypeId fid)
{
	if(fid < FT_PCHAR) {
		ASSERT(basic_types[fid].id == fid);
		return basic_types[fid].align;
	}
	return 1;
}

int TypeSize(FieldTypeId fid)
{
	if(fid < FT_PCHAR) {
		ASSERT(basic_types[fid].id == fid);
		return basic_types[fid].size;
	}
	return 0;
}

const char* TypeName(FieldTypeId fid)
{
	if(fid < FT_PCHAR) {
		ASSERT(basic_types[fid].id == fid);
		return basic_types[fid].name;
	}
	return "unknown";
}

FieldTypeId ParseTypeName(const char* name)
{
	if(!name || !*name)
		return FT_UNKNOWN;
	for(int i = 0; i < int(FT_PCHAR); ++i) {
		if(StrICmp(basic_types[i].name, name) == 0)
			return static_cast<FieldTypeId>(i);
	}
	return FT_UNKNOWN;
}

bool ParseBool(const char* input, bool& output)
{
	if(!input)
		return false;

	auto is_sp = [](char ch) { return std::isspace(static_cast<unsigned char>(ch)) != 0; };
	auto to_lo = [](char ch) { return static_cast<char>(std::tolower(static_cast<unsigned char>(ch))); };

	while(*input && is_sp(*input))
		++input;
	if(!*input)
		return false;

	const char* end = input;
	while(*end && !is_sp(*end))
		++end;
	const char* trail = end;
	while(*trail && is_sp(*trail))
		++trail;
	if(*trail != '\0')
		return false;

	size_t len = static_cast<size_t>(end - input);
	auto match = [&](const char* lit) {
		size_t llen = std::strlen(lit);
		if(len != llen)
			return false;
		for(size_t i = 0; i < llen; ++i)
			if(to_lo(input[i]) != lit[i])
				return false;
		return true;
	};

	if(match("1") || match("t") || match("true") || match("y") || match("yes")) {
		output = true;
		return true;
	}
	if(match("0") || match("f") || match("false") || match("n") || match("no")) {
		output = false;
		return true;
	}
	return false;
}

void SetBit(void* start, size_t offset)
{
	auto* bytes = static_cast<unsigned char*>(start);
	bytes[offset / 8] |= static_cast<unsigned char>(1u << (offset % 8));
}

void UnsetBit(void* start, size_t offset)
{
	auto* bytes = static_cast<unsigned char*>(start);
	bytes[offset / 8] &= static_cast<unsigned char>(~(1u << (offset % 8)));
}

void SetBit(void* start, size_t offset, bool v)
{
	if(v)
		SetBit(start, offset);
	else
		UnsetBit(start, offset);
}

bool GetBit(const void* start, size_t offset)
{
	const auto* bytes = static_cast<const unsigned char*>(start);
	return (bytes[offset / 8] & static_cast<unsigned char>(1u << (offset % 8))) != 0;
}

template <class F>
static int CompareFloat(F a, F b)
{
	bool na = std::isnan(a), nb = std::isnan(b);
	if(na != nb)
		return na ? -1 : 1;
	if(na)
		return 0;
	return a < b ? -1 : (a == b ? 0 : 1);
}

int compare(FieldTypeId fid, const void* lhs, const void* rhs)
{
#define CASE(ftype, type)                                                                      \
	case ftype:                                                                                \
		return *static_cast<const type*>(lhs) < *static_cast<const type*>(rhs)                 \
		           ? -1                                                                        \
		           : (*static_cast<const type*>(lhs) == *static_cast<const type*>(rhs) ? 0 : 1)

	switch(fid) {
	case FT_BIT:
		return static_cast<int>(PtrToInt(lhs) - PtrToInt(rhs));
	CASE(FT_BOOL, bool);
	CASE(FT_INT8, int8);
	CASE(FT_INT16, int16);
	CASE(FT_INT32, int32);
	CASE(FT_INT64, int64);
	CASE(FT_UINT8, uint8);
	CASE(FT_UINT16, uint16);
	CASE(FT_UINT32, uint32);
	CASE(FT_UINT64, uint64);
	case FT_FLOAT:
		return CompareFloat(*static_cast<const float*>(lhs), *static_cast<const float*>(rhs));
	case FT_DOUBLE:
		return CompareFloat(*static_cast<const double*>(lhs), *static_cast<const double*>(rhs));
	CASE(FT_STRING, String);
	CASE(FT_DATE, Date);
	CASE(FT_TIME, Time);
	default:
		break;
	}
	return 0;
#undef CASE
}

String sql_quote(const char* s)
{
	if(!s || s[0] == '\0')
		return String("''");

	String t;
	t << '\'';
	while(*s != '\0') {
		t << *s;
		if(*s == '\'')
			t << *s;
		++s;
	}
	t << '\'';
	return t;
}

// Escape a string fragment intended for use inside a PostgreSQL LIKE/ILIKE literal
// (default escape character is '\').
String sql_like(const char* s)
{
	if(!s || s[0] == '\0')
		return String();

	String t;
	while(*s != '\0') {
		if(*s == '\'')
			t << "''";
		else if(*s == '\\' || *s == '%' || *s == '_') {
			t << '\\' << *s;
		}
		else
			t << *s;
		++s;
	}
	return t;
}

String SqlQuoteIdentifier(const char* s)
{
	if(!s || !*s)
		return String("\"\"");

	// Strictly sorted in ASCII case-insensitive (StrICmp) order.
	static const char* const keywords[] = {
		"A", "ABORT", "ABS", "ABSENT",
		"ABSOLUTE", "ACCESS", "ACCORDING", "ACOS",
		"ACTION", "ADA", "ADD", "ADMIN",
		"AFTER", "AGGREGATE", "ALL", "ALLOCATE",
		"ALSO", "ALTER", "ALWAYS", "ANALYSE",
		"ANALYZE", "AND", "ANY", "ARE",
		"ARRAY", "ARRAY_AGG", "ARRAY_MAX_CARDINALITY", "AS",
		"ASC", "ASENSITIVE", "ASIN", "ASSERTION",
		"ASSIGNMENT", "ASYMMETRIC", "AT", "ATAN",
		"ATOMIC", "ATTACH", "ATTRIBUTE", "ATTRIBUTES",
		"AUTHORIZATION", "AVG", "BACKWARD", "BASE64",
		"BEFORE", "BEGIN", "BEGIN_FRAME", "BEGIN_PARTITION",
		"BERNOULLI", "BETWEEN", "BIGINT", "BINARY",
		"BIT", "BIT_LENGTH", "BLOB", "BLOCKED",
		"BOM", "BOOLEAN", "BOTH", "BREADTH",
		"BY", "C", "CACHE", "CALL",
		"CALLED", "CARDINALITY", "CASCADE", "CASCADED",
		"CASE", "CAST", "CATALOG", "CATALOG_NAME",
		"CEIL", "CEILING", "CHAIN", "CHAINING",
		"CHAR", "CHAR_LENGTH", "CHARACTER", "CHARACTER_LENGTH",
		"CHARACTER_SET_CATALOG", "CHARACTER_SET_NAME", "CHARACTER_SET_SCHEMA", "CHARACTERISTICS",
		"CHARACTERS", "CHECK", "CHECKPOINT", "CLASS",
		"CLASS_ORIGIN", "CLASSIFIER", "CLOB", "CLOSE",
		"CLUSTER", "COALESCE", "COBOL", "COLLATE",
		"COLLATION", "COLLATION_CATALOG", "COLLATION_NAME", "COLLATION_SCHEMA",
		"COLLECT", "COLUMN", "COLUMN_NAME", "COLUMNS",
		"COMMAND_FUNCTION", "COMMAND_FUNCTION_CODE", "COMMENT", "COMMENTS",
		"COMMIT", "COMMITTED", "CONCURRENTLY", "CONDITION",
		"CONDITION_NUMBER", "CONDITIONAL", "CONFIGURATION", "CONFLICT",
		"CONNECT", "CONNECTION", "CONNECTION_NAME", "CONSTRAINT",
		"CONSTRAINT_CATALOG", "CONSTRAINT_NAME", "CONSTRAINT_SCHEMA", "CONSTRAINTS",
		"CONSTRUCTOR", "CONTAINS", "CONTENT", "CONTINUE",
		"CONTROL", "CONVERSION", "CONVERT", "COPY",
		"CORR", "CORRESPONDING", "COS", "COSH",
		"COST", "COUNT", "COVAR_POP", "COVAR_SAMP",
		"CREATE", "CROSS", "CSV", "CUBE",
		"CUME_DIST", "CURRENT", "CURRENT_CATALOG", "CURRENT_DATE",
		"CURRENT_DEFAULT_TRANSFORM_GROUP", "CURRENT_PATH", "CURRENT_ROLE", "CURRENT_ROW",
		"CURRENT_SCHEMA", "CURRENT_TIME", "CURRENT_TIMESTAMP", "CURRENT_TRANSFORM_GROUP_FOR_TYPE",
		"CURRENT_USER", "CURSOR", "CURSOR_NAME", "CYCLE",
		"DATA", "DATABASE", "DATALINK", "DATE",
		"DATETIME_INTERVAL_CODE", "DATETIME_INTERVAL_PRECISION", "DAY", "DB",
		"DEALLOCATE", "DEC", "DECFLOAT", "DECIMAL",
		"DECLARE", "DEFAULT", "DEFAULTS", "DEFERRABLE",
		"DEFERRED", "DEFINE", "DEFINED", "DEFINER",
		"DEGREE", "DELETE", "DELIMITER", "DELIMITERS",
		"DENSE_RANK", "DEPENDS", "DEPTH", "DEREF",
		"DERIVED", "DESC", "DESCRIBE", "DESCRIPTOR",
		"DETACH", "DETERMINISTIC", "DIAGNOSTICS", "DICTIONARY",
		"DISABLE", "DISCARD", "DISCONNECT", "DISPATCH",
		"DISTINCT", "DLNEWCOPY", "DLPREVIOUSCOPY", "DLURLCOMPLETE",
		"DLURLCOMPLETEONLY", "DLURLCOMPLETEWRITE", "DLURLPATH", "DLURLPATHONLY",
		"DLURLPATHWRITE", "DLURLSCHEME", "DLURLSERVER", "DLVALUE",
		"DO", "DOCUMENT", "DOMAIN", "DOUBLE",
		"DROP", "DYNAMIC", "DYNAMIC_FUNCTION", "DYNAMIC_FUNCTION_CODE",
		"EACH", "ELEMENT", "ELSE", "EMPTY",
		"ENABLE", "ENCODING", "ENCRYPTED", "END",
		"END-EXEC", "END_FRAME", "END_PARTITION", "ENFORCED",
		"ENUM", "EQUALS", "ERROR", "ESCAPE",
		"EVENT", "EVERY", "EXCEPT", "EXCEPTION",
		"EXCLUDE", "EXCLUDING", "EXCLUSIVE", "EXEC",
		"EXECUTE", "EXISTS", "EXP", "EXPLAIN",
		"EXPRESSION", "EXTENSION", "EXTERNAL", "EXTRACT",
		"FALSE", "FAMILY", "FETCH", "FILE",
		"FILTER", "FINAL", "FINISH", "FIRST",
		"FIRST_VALUE", "FLAG", "FLOAT", "FLOOR",
		"FOLLOWING", "FOR", "FORCE", "FOREIGN",
		"FORMAT", "FORTRAN", "FORWARD", "FOUND",
		"FRAME_ROW", "FREE", "FREEZE", "FROM",
		"FS", "FULFILL", "FULL", "FUNCTION",
		"FUNCTIONS", "FUSION", "G", "GENERAL",
		"GENERATED", "GET", "GLOBAL", "GO",
		"GOTO", "GRANT", "GRANTED", "GREATEST",
		"GROUP", "GROUPING", "GROUPS", "HANDLER",
		"HAVING", "HEADER", "HEX", "HIERARCHY",
		"HOLD", "HOUR", "ID", "IDENTITY",
		"IF", "IGNORE", "ILIKE", "IMMEDIATE",
		"IMMEDIATELY", "IMMUTABLE", "IMPLEMENTATION", "IMPLICIT",
		"IMPORT", "IN", "INCLUDE", "INCLUDING",
		"INCREMENT", "INDENT", "INDEX", "INDEXES",
		"INDICATOR", "INHERIT", "INHERITS", "INITIAL",
		"INITIALLY", "INLINE", "INNER", "INOUT",
		"INPUT", "INSENSITIVE", "INSERT", "INSTANCE",
		"INSTANTIABLE", "INSTEAD", "INT", "INTEGER",
		"INTEGRITY", "INTERSECT", "INTERSECTION", "INTERVAL",
		"INTO", "INVOKER", "IS", "ISNULL",
		"ISOLATION", "JOIN", "JSON", "JSON_ARRAY",
		"JSON_ARRAYAGG", "JSON_EXISTS", "JSON_OBJECT", "JSON_OBJECTAGG",
		"JSON_QUERY", "JSON_TABLE", "JSON_TABLE_PRIMITIVE", "JSON_VALUE",
		"K", "KEEP", "KEY", "KEY_MEMBER",
		"KEY_TYPE", "KEYS", "LABEL", "LAG",
		"LANGUAGE", "LARGE", "LAST", "LAST_VALUE",
		"LATERAL", "LEAD", "LEADING", "LEAKPROOF",
		"LEAST", "LEFT", "LENGTH", "LEVEL",
		"LIBRARY", "LIKE", "LIKE_REGEX", "LIMIT",
		"LINK", "LISTAGG", "LISTEN", "LN",
		"LOAD", "LOCAL", "LOCALTIME", "LOCALTIMESTAMP",
		"LOCATION", "LOCATOR", "LOCK", "LOCKED",
		"LOG", "LOG10", "LOGGED", "LOWER",
		"M", "MAP", "MAPPING", "MATCH",
		"MATCH_NUMBER", "MATCH_RECOGNIZE", "MATCHED", "MATCHES",
		"MATERIALIZED", "MAX", "MAXVALUE", "MEASURES",
		"MEMBER", "MERGE", "MESSAGE_LENGTH", "MESSAGE_OCTET_LENGTH",
		"MESSAGE_TXT", "METHOD", "MIN", "MINUTE",
		"MINVALUE", "MOD", "MODE", "MODIFIES",
		"MODULE", "MONTH", "MORE", "MOVE",
		"MULTISET", "MUMPS", "NAME", "NAMES",
		"NAMESPACE", "NATIONAL", "NATURAL", "NCHAR",
		"NCLOB", "NESTED", "NESTING", "NEW",
		"NEXT", "NFC", "NFD", "NFKC",
		"NFKD", "NIL", "NO", "NONE",
		"NORMALIZE", "NORMALIZED", "NOT", "NOTHING",
		"NOTIFY", "NOTNULL", "NOWAIT", "NTH_VALUE",
		"NTILE", "NULL", "NULLABLE", "NULLIF",
		"NULLS", "NUMBER", "NUMERIC", "OBJECT",
		"OCCURRENCES_REGEX", "OCTET_LENGTH", "OCTETS", "OF",
		"OFF", "OFFSET", "OIDS", "OLD",
		"OMIT", "ON", "ONE", "ONLY",
		"OPEN", "OPERATOR", "OPTION", "OPTIONS",
		"OR", "ORDER", "ORDERING", "ORDINALITY",
		"OTHERS", "OUT", "OUTER", "OUTPUT",
		"OVER", "OVERFLOW", "OVERLAPS", "OVERLAY",
		"OVERRIDING", "OWNED", "OWNER", "P",
		"PAD", "PARALLEL", "PARAMETER", "PARAMETER_MODE",
		"PARAMETER_NAME", "PARAMETER_ORDINAL_POSITION", "PARAMETER_SPECIFIC_CATALOG", "PARAMETER_SPECIFIC_NAME",
		"PARAMETER_SPECIFIC_SCHEMA", "PARSER", "PARTIAL", "PARTITION",
		"PASCAL", "PASS", "PASSING", "PASSTHROUGH",
		"PASSWORD", "PAST", "PATH", "PATTERN",
		"PER", "PERCENT", "PERCENT_RANK", "PERCENTILE_CONT",
		"PERCENTILE_DISC", "PERIOD", "PERMISSION", "PERMUTE",
		"PLACING", "PLAN", "PLANS", "PLI",
		"POLICY", "PORTION", "POSITION", "POSITION_REGEX",
		"POWER", "PRECEDES", "PRECEDING", "PRECISION",
		"PREPARE", "PREPARED", "PRESERVE", "PRIMARY",
		"PRIOR", "PRIVATE", "PRIVILEGES", "PROCEDURAL",
		"PROCEDURE", "PROCEDURES", "PROGRAM", "PRUNE",
		"PTF", "PUBLIC", "PUBLICATION", "QUOTE",
		"QUOTES", "RANGE", "RANK", "READ",
		"READS", "REAL", "REASSIGN", "RECHECK",
		"RECOVERY", "RECURSIVE", "REF", "REFERENCES",
		"REFERENCING", "REFRESH", "REGR_AVGX", "REGR_AVGY",
		"REGR_COUNT", "REGR_INTERCEPT", "REGR_R2", "REGR_SLOPE",
		"REGR_SXX", "REGR_SXY", "REGR_SYY", "REINDEX",
		"RELATIVE", "RELEASE", "RENAME", "REPEATABLE",
		"REPLACE", "REPLICA", "REQUIRING", "RESET",
		"RESPECT", "RESTART", "RESTORE", "RESTRICT",
		"RESULT", "RETURN", "RETURNED_CARDINALITY", "RETURNED_LENGTH",
		"RETURNED_OCTET_LENGTH", "RETURNED_SQLSTATE", "RETURNING", "RETURNS",
		"REVOKE", "RIGHT", "ROLE", "ROLLBACK",
		"ROLLUP", "ROUTINE", "ROUTINE_CATALOG", "ROUTINE_NAME",
		"ROUTINE_SCHEMA", "ROUTINES", "ROW", "ROW_COUNT",
		"ROW_NUMBER", "ROWS", "RULE", "RUNNING",
		"SAVEPOINT", "SCALAR", "SCALE", "SCHEMA",
		"SCHEMA_NAME", "SCHEMAS", "SCOPE", "SCOPE_CATALOG",
		"SCOPE_NAME", "SCOPE_SCHEMA", "SCROLL", "SEARCH",
		"SECOND", "SECTION", "SECURITY", "SEEK",
		"SELECT", "SELECTIVE", "SELF", "SENSITIVE",
		"SEQUENCE", "SEQUENCES", "SERIALIZABLE", "SERVER",
		"SERVER_NAME", "SESSION", "SESSION_USER", "SET",
		"SETOF", "SETS", "SHARE", "SHOW",
		"SIMILAR", "SIMPLE", "SIN", "SINH",
		"SIZE", "SKIP", "SMALLINT", "SNAPSHOT",
		"SOME", "SOURCE", "SPACE", "SPECIFIC",
		"SPECIFIC_NAME", "SPECIFICTYPE", "SQL", "SQLCODE",
		"SQLERROR", "SQLEXCEPTION", "SQLSTATE", "SQLWARNING",
		"SQRT", "STABLE", "STANDALONE", "START",
		"STATE", "STATEMENT", "STATIC", "STATISTICS",
		"STDDEV_POP", "STDDEV_SAMP", "STDIN", "STDOUT",
		"STORAGE", "STORED", "STRICT", "STRING",
		"STRIP", "STRUCTURE", "STYLE", "SUBCLASS_ORIGIN",
		"SUBMULTISET", "SUBSCRIPTION", "SUBSET", "SUBSTRING",
		"SUBSTRING_REGEX", "SUCCEEDS", "SUM", "SUPPORT",
		"SYMMETRIC", "SYSID", "SYSTEM", "SYSTEM_TIME",
		"SYSTEM_USER", "T", "TABLE", "TABLE_NAME",
		"TABLES", "TABLESAMPLE", "TABLESPACE", "TAN",
		"TANH", "TEMP", "TEMPLATE", "TEMPORARY",
		"TEXT", "THEN", "THROUGH", "TIES",
		"TIME", "TIMESTAMP", "TIMEZONE_HOUR", "TIMEZONE_MINUTE",
		"TO", "TOKEN", "TOP_LEVEL_COUNT", "TRAILING",
		"TRANSACTION", "TRANSACTION_ACTIVE", "TRANSACTIONS_COMMITTED", "TRANSACTIONS_ROLLED_BACK",
		"TRANSFORM", "TRANSFORMS", "TRANSLATE", "TRANSLATE_REGEX",
		"TRANSLATION", "TREAT", "TRIGGER", "TRIGGER_CATALOG",
		"TRIGGER_NAME", "TRIGGER_SCHEMA", "TRIM", "TRIM_ARRAY",
		"TRUE", "TRUNCATE", "TRUSTED", "TYPE",
		"TYPES", "UESCAPE", "UNBOUNDED", "UNCOMMITTED",
		"UNCONDITIONAL", "UNDER", "UNENCRYPTED", "UNION",
		"UNIQUE", "UNKNOWN", "UNLINK", "UNLISTEN",
		"UNLOGGED", "UNMATCHED", "UNNAMED", "UNNEST",
		"UNTIL", "UNTYPED", "UPDATE", "UPPER",
		"URI", "USAGE", "USER", "USER_DEFINED_TYPE_CATALOG",
		"USER_DEFINED_TYPE_CODE", "USER_DEFINED_TYPE_NAME", "USER_DEFINED_TYPE_SCHEMA", "USING",
		"UTF16", "UTF32", "UTF8", "VACUUM",
		"VALID", "VALIDATE", "VALIDATOR", "VALUE",
		"VALUE_OF", "VALUES", "VAR_POP", "VAR_SAMP",
		"VARBINARY", "VARCHAR", "VARIADIC", "VARYING",
		"VERBOSE", "VERSION", "VERSIONING", "VIEW",
		"VIEWS", "VOLATILE", "WHEN", "WHENEVER",
		"WHERE", "WHITESPACE", "WIDTH_BUCKET", "WINDOW",
		"WITH", "WITHIN", "WITHOUT", "WORK",
		"WRAPPER", "WRITE", "XML", "XMLAGG",
		"XMLATTRIBUTES", "XMLBINARY", "XMLCAST", "XMLCOMMENT",
		"XMLCONCAT", "XMLDECLARATION", "XMLDOCUMENT", "XMLELEMENT",
		"XMLEXISTS", "XMLFOREST", "XMLITERATE", "XMLNAMESPACES",
		"XMLPARSE", "XMLPI", "XMLQUERY", "XMLROOT",
		"XMLSCHEMA", "XMLSERIALIZE", "XMLTABLE", "XMLTEXT",
		"XMLVALIDATE", "YEAR", "YES", "ZONE"
	};

	bool normal = true;
	for(const char* p = s; *p != '\0'; ++p) {
		unsigned char c = static_cast<unsigned char>(*p);
		if((c < '0' || c > '9') && (c < 'a' || c > 'z') && (c < 'A' || c > 'Z') &&
		   c != '_' && c != '$') {
			normal = false;
			break;
		}
	}
	if((*s >= '0' && *s <= '9') || Upp::ToLower(String(s)) != s)
		normal = false;
	if(normal) {
		constexpr size_t n = std::size(keywords);
		const char* const* q = std::lower_bound(
			keywords, keywords + n, s,
			[](const char* a, const char* b) { return StrICmp(a, b) < 0; }
		);
		if(q < keywords + n && StrICmp(*q, s) == 0)
			normal = false;
	}
	if(!normal) {
		String t;
		t << '"';
		for(const char* p = s; *p != '\0'; ++p) {
			if(*p == '"')
				t << '"';
			t << *p;
		}
		t << '"';
		return t;
	}
	return String(s);
}

END_NAMESPACE
