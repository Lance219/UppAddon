#pragma once

#include "ReportDataSource.h"

NAMESPACE_UPP

struct FormulaContext {
	const ReportDataSource*        data = nullptr;
	String                         activeTable;
	int                            activeRow = -1;
	const Vector<int>*             scopeRows = nullptr; // rows in current group / child / report slice
	const Vector<int>*             allRows   = nullptr; // filtered report rows for *_ALL aggregates
	int                            scopePos  = -1;      // position of activeRow inside scopeRows
	VectorMap<String, int>         cursorRows;          // lowercase table -> active row index
	VectorMap<String, ReportValue> vars;                // optional named variables (lowercase keys)

	int  pageNumber     = 1;
	int  pageCount      = 1;
	int  rowNumber      = 0; // 1-based global row number in active table
	int  groupRowNumber = 0; // 1-based row number in current group
	Date printDate;
	Time printTime;

	FormulaContext() = default;
	FormulaContext(const FormulaContext& o)
		: data(o.data), activeTable(o.activeTable), activeRow(o.activeRow),
		  scopeRows(o.scopeRows), allRows(o.allRows), scopePos(o.scopePos),
		  cursorRows(clone(o.cursorRows)), vars(clone(o.vars)),
		  pageNumber(o.pageNumber), pageCount(o.pageCount),
		  rowNumber(o.rowNumber), groupRowNumber(o.groupRowNumber),
		  printDate(o.printDate), printTime(o.printTime)
	{
	}
	FormulaContext& operator=(const FormulaContext& o)
	{
		if(this != &o) {
			data           = o.data;
			activeTable    = o.activeTable;
			activeRow      = o.activeRow;
			scopeRows      = o.scopeRows;
			allRows        = o.allRows;
			scopePos       = o.scopePos;
			cursorRows     = clone(o.cursorRows);
			vars           = clone(o.vars);
			pageNumber     = o.pageNumber;
			pageCount      = o.pageCount;
			rowNumber      = o.rowNumber;
			groupRowNumber = o.groupRowNumber;
			printDate      = o.printDate;
			printTime      = o.printTime;
		}
		return *this;
	}
	FormulaContext(FormulaContext&&) = default;
	FormulaContext& operator=(FormulaContext&&) = default;

	void SetCursor(const String& table, int row)
	{
		String k = ToLower(TrimBoth(table));
		int i = cursorRows.Find(k);
		if(i >= 0) cursorRows[i] = row;
		else       cursorRows.Add(k, row);
	}

	int GetCursor(const String& table) const
	{
		int i = cursorRows.Find(ToLower(TrimBoth(table)));
		return i >= 0 ? cursorRows[i] : -1;
	}
};

// Excel-like formula parser & evaluator supporting:
//  - Field refs: [table.field], [table.#idx], [field], [#idx], [@PageNumber], [@PageCount],
//                [@RowNumber], [@GroupRowNumber], [@PrintDate], [@PrintTime]
//  - Operators: ^, unary +/-, *, /, +, -, &, =, <>, !=, <, <=, >, >=, AND, OR, NOT
//  - Scalar functions: IF, IIF, IFERROR, ISBLANK, ISNULL, COALESCE, NZ, SWITCH, AND, OR, NOT,
//                      ABS, ROUND, FLOOR, CEIL, MIN, MAX, MOD, SQRT, SIGN,
//                      LEN, LEFT, RIGHT, MID, UPPER, LOWER, TRIM, CONCAT, FIND, CONTAINS,
//                      SUBSTITUTE, REPT, TEXT, FMT_ACCT, FMT_PCT, FMT_NUM, FMT_DATE,
//                      TODAY, NOW, YEAR, MONTH, DAY, DATEDIFF
//  - Scoped aggregates: SUM, SUM_ALL, AVG, AVG_ALL, COUNT, COUNT_ALL, GMIN, GMAX,
//                       SUMIF, SUMIF_ALL, COUNTIF, COUNTIF_ALL, RUNNING_SUM, FIRST, LAST
class ReportFormula {
public:
	struct ExprNode;

	ReportFormula();
	ReportFormula(ReportFormula&&) noexcept;
	ReportFormula& operator=(ReportFormula&&) noexcept;
	~ReportFormula();

	// Parses raw text. If it starts with '=', compiles as an Excel-like formula;
	// otherwise stores as a fast plain-text literal.
	bool Parse(const String& rawText, String* outErr = nullptr);

	bool   IsFormula() const { return isFormula; }
	bool   IsValid() const   { return valid; }
	String GetRaw() const    { return raw; }
	String GetError() const  { return parseError; }

	ReportValue Eval(const FormulaContext& ctx) const;

	static bool Validate(const String& rawText, String& outErr);

private:
	String         raw;
	String         parseError;
	bool           isFormula = false;
	bool           valid     = true;
	One<ExprNode>  root;
};

END_UPP_NAMESPACE
