#include "ReportFormula.h"
#include "ReportEz.h"
#include <cmath>

NAMESPACE_UPP

struct ReportFormula::ExprNode {
	enum Kind {
		N_LITERAL,
		N_FIELD,     // [table.field], [field], [#0], [@PageNumber]
		N_UNARY,     // -, +, NOT
		N_BINARY,    // +, -, *, /, ^, &, =, <>, <, <=, >, >=, AND, OR
		N_CALL       // FUNC(arg1, arg2, ...)
	};

	Kind                kind = N_LITERAL;
	ReportValue         lit;
	String              op;     // operator or function name (UPPER) or field spec
	String              table;  // for N_FIELD (empty = active table / singleton fallback)
	String              field;  // for N_FIELD (field name, #idx, or @builtin)
	Array<ExprNode>     args;   // child operands / call arguments
};

ReportFormula::ReportFormula() = default;
ReportFormula::ReportFormula(ReportFormula&&) noexcept = default;
ReportFormula& ReportFormula::operator=(ReportFormula&&) noexcept = default;
ReportFormula::~ReportFormula() = default;

namespace {

enum TokKind {
	TK_EOF,
	TK_NUMBER,
	TK_STRING,
	TK_IDENT,
	TK_FIELD,    // [...]
	TK_OP,
	TK_LPAREN,
	TK_RPAREN,
	TK_COMMA,
	TK_ERR
};

struct Token : public Moveable<Token> {
	TokKind kind = TK_EOF;
	String  text;
	double  num  = 0.0;
	int     pos  = 0;

	Token() = default;
	Token(TokKind k, const String& t, double n, int p)
		: kind(k), text(t), num(n), pos(p) {}
};

class Lexer {
public:
	explicit Lexer(const String& s) : src(s), pos(0) {}

	Vector<Token> Tokenize(String& err)
	{
		Vector<Token> out;
		const int n = src.GetCount();
		while(pos < n) {
			while(pos < n && (unsigned char)src[pos] <= ' ')
				++pos;
			if(pos >= n)
				break;

			int start = pos;
			char c = src[pos];

			if(c == '(') { out.Add(Token(TK_LPAREN, "(", 0.0, start)); ++pos; continue; }
			if(c == ')') { out.Add(Token(TK_RPAREN, ")", 0.0, start)); ++pos; continue; }
			if(c == ',') { out.Add(Token(TK_COMMA,  ",", 0.0, start)); ++pos; continue; }

			// Field reference: [...]
			if(c == '[') {
				++pos;
				String content;
				while(pos < n && src[pos] != ']') {
					content.Cat(src[pos++]);
				}
				if(pos >= n || src[pos] != ']') {
					err = Format("Unterminated field reference '[' at position %d", start + 1);
					return out;
				}
				++pos; // consume ']'
				out.Add(Token(TK_FIELD, TrimBoth(content), 0.0, start));
				continue;
			}

			// String literal: "..." (supports "" or \" escaping)
			if(c == '"') {
				++pos;
				String s;
				bool closed = false;
				while(pos < n) {
					if(src[pos] == '"') {
						if(pos + 1 < n && src[pos + 1] == '"') {
							s.Cat('"');
							pos += 2;
						}
						else {
							++pos;
							closed = true;
							break;
						}
					}
					else if(src[pos] == '\\' && pos + 1 < n) {
						char nx = src[pos + 1];
						if(nx == 'n')      s.Cat('\n');
						else if(nx == 't') s.Cat('\t');
						else               s.Cat(nx);
						pos += 2;
					}
					else {
						s.Cat(src[pos++]);
					}
				}
				if(!closed) {
					err = Format("Unterminated string literal at position %d", start + 1);
					return out;
				}
				out.Add(Token(TK_STRING, s, 0.0, start));
				continue;
			}

			// Number literal (supports scientific notation like 1e5, 1.5e-3)
			if(IsDigit((unsigned char)c) || (c == '.' && pos + 1 < n && IsDigit((unsigned char)src[pos + 1]))) {
				String numStr;
				bool hasDot = false;
				while(pos < n && (IsDigit((unsigned char)src[pos]) || (!hasDot && src[pos] == '.'))) {
					if(src[pos] == '.') hasDot = true;
					numStr.Cat(src[pos++]);
				}
				if(pos < n && (src[pos] == 'e' || src[pos] == 'E')) {
					int expPos = pos + 1;
					if(expPos < n && (src[expPos] == '+' || src[expPos] == '-'))
						++expPos;
					if(expPos < n && IsDigit((unsigned char)src[expPos])) {
						numStr.Cat(src[pos++]);
						if(pos < n && (src[pos] == '+' || src[pos] == '-'))
							numStr.Cat(src[pos++]);
						while(pos < n && IsDigit((unsigned char)src[pos]))
							numStr.Cat(src[pos++]);
					}
				}
				double v = ScanDouble(numStr);
				if(Upp::IsNull(v)) {
					err = Format("Invalid number '%s' at position %d", numStr, start + 1);
					return out;
				}
				out.Add(Token(TK_NUMBER, numStr, v, start));
				continue;
			}

			// Identifier / keyword
			if(IsAlpha((unsigned char)c) || c == '_') {
				String id;
				while(pos < n && (IsAlNum((unsigned char)src[pos]) || src[pos] == '_'))
					id.Cat(src[pos++]);
				out.Add(Token(TK_IDENT, id, 0.0, start));
				continue;
			}

			// Operators
			String op;
			if(pos + 1 < n) {
				String two = src.Mid(pos, 2);
				if(two == "<>" || two == "!=" || two == "<=" || two == ">=" ||
				   two == "==" || two == "&&" || two == "||") {
					op = two;
					pos += 2;
				}
			}
			if(op.IsEmpty()) {
				if(strchr("+-*/^&=<>!", c)) {
					op.Cat(c);
					++pos;
				}
				else {
					err = Format("Unexpected character '%c' at position %d", c, start + 1);
					return out;
				}
			}
			out.Add(Token(TK_OP, op, 0.0, start));
		}
		out.Add(Token(TK_EOF, String(), 0.0, n));
		return out;
	}

private:
	String src;
	int    pos;
};

class Parser {
public:
	static constexpr int MAX_DEPTH = 128;

	Parser(const Vector<Token>& toks, String& err) : toks(toks), idx(0), err(err) {}

	One<ReportFormula::ExprNode> ParseExpr()
	{
		One<ReportFormula::ExprNode> e = ParseOr();
		if(err.IsEmpty() && Cur().kind != TK_EOF)
			err = Format("Unexpected token '%s' at position %d", Cur().text, Cur().pos + 1);
		return e;
	}

private:
	struct DepthGuard {
		int&    depth;
		String& err;
		bool    ok = true;
		DepthGuard(int& d, String& e) : depth(d), err(e)
		{
			if(++depth > MAX_DEPTH) {
				if(err.IsEmpty())
					err = "Formula nesting depth limit exceeded";
				ok = false;
			}
		}
		~DepthGuard() { --depth; }
	};

	const Token& Cur() const { return toks[min(idx, toks.GetCount() - 1)]; }
	void Next() { if(idx < toks.GetCount() - 1) ++idx; }

	bool MatchOp(const char* s)
	{
		if(Cur().kind == TK_OP && Cur().text == s) { Next(); return true; }
		return false;
	}
	bool MatchKeyword(const char* kw)
	{
		if(Cur().kind == TK_IDENT && CompareNoCase(Cur().text, kw) == 0) { Next(); return true; }
		return false;
	}

	static One<ReportFormula::ExprNode> MakeBinary(const String& op,
	                                               One<ReportFormula::ExprNode>&& lhs,
	                                               One<ReportFormula::ExprNode>&& rhs)
	{
		One<ReportFormula::ExprNode> n;
		n.Create();
		n->kind = ReportFormula::ExprNode::N_BINARY;
		n->op   = op;
		n->args.Add(lhs.Detach());
		n->args.Add(rhs.Detach());
		return n;
	}

	One<ReportFormula::ExprNode> ParseOr()
	{
		DepthGuard dg(depth, err);
		if(!dg.ok) return One<ReportFormula::ExprNode>();
		auto lhs = ParseAnd();
		while(err.IsEmpty() && (MatchOp("||") || MatchKeyword("OR"))) {
			auto rhs = ParseAnd();
			if(!err.IsEmpty()) break;
			lhs = MakeBinary("OR", std::move(lhs), std::move(rhs));
		}
		return lhs;
	}

	One<ReportFormula::ExprNode> ParseAnd()
	{
		auto lhs = ParseCompare();
		while(err.IsEmpty() && (MatchOp("&&") || MatchKeyword("AND"))) {
			auto rhs = ParseCompare();
			if(!err.IsEmpty()) break;
			lhs = MakeBinary("AND", std::move(lhs), std::move(rhs));
		}
		return lhs;
	}

	One<ReportFormula::ExprNode> ParseCompare()
	{
		auto lhs = ParseConcat();
		while(err.IsEmpty() && Cur().kind == TK_OP) {
			String op = Cur().text;
			if(op == "=" || op == "==" || op == "<>" || op == "!=" ||
			   op == "<" || op == "<=" || op == ">" || op == ">=") {
				Next();
				if(op == "==") op = "=";
				if(op == "!=") op = "<>";
				auto rhs = ParseConcat();
				if(!err.IsEmpty()) break;
				lhs = MakeBinary(op, std::move(lhs), std::move(rhs));
			}
			else
				break;
		}
		return lhs;
	}

	One<ReportFormula::ExprNode> ParseConcat()
	{
		auto lhs = ParseAdd();
		while(err.IsEmpty() && MatchOp("&")) {
			auto rhs = ParseAdd();
			if(!err.IsEmpty()) break;
			lhs = MakeBinary("&", std::move(lhs), std::move(rhs));
		}
		return lhs;
	}

	One<ReportFormula::ExprNode> ParseAdd()
	{
		auto lhs = ParseMul();
		while(err.IsEmpty() && Cur().kind == TK_OP && (Cur().text == "+" || Cur().text == "-")) {
			String op = Cur().text;
			Next();
			auto rhs = ParseMul();
			if(!err.IsEmpty()) break;
			lhs = MakeBinary(op, std::move(lhs), std::move(rhs));
		}
		return lhs;
	}

	One<ReportFormula::ExprNode> ParseMul()
	{
		auto lhs = ParsePower();
		while(err.IsEmpty() && Cur().kind == TK_OP && (Cur().text == "*" || Cur().text == "/")) {
			String op = Cur().text;
			Next();
			auto rhs = ParsePower();
			if(!err.IsEmpty()) break;
			lhs = MakeBinary(op, std::move(lhs), std::move(rhs));
		}
		return lhs;
	}

	One<ReportFormula::ExprNode> ParsePower()
	{
		auto lhs = ParseUnary();
		if(err.IsEmpty() && MatchOp("^")) {
			auto rhs = ParsePower(); // right-associative
			if(!err.IsEmpty()) return lhs;
			lhs = MakeBinary("^", std::move(lhs), std::move(rhs));
		}
		return lhs;
	}

	One<ReportFormula::ExprNode> ParseUnary()
	{
		DepthGuard dg(depth, err);
		if(!dg.ok) return One<ReportFormula::ExprNode>();
		if(MatchOp("-")) {
			auto sub = ParseUnary();
			if(!err.IsEmpty()) return sub;
			One<ReportFormula::ExprNode> n;
			n.Create();
			n->kind = ReportFormula::ExprNode::N_UNARY;
			n->op   = "-";
			n->args.Add(sub.Detach());
			return n;
		}
		if(MatchOp("+"))
			return ParseUnary();
		if(MatchOp("!")) {
			auto sub = ParseUnary();
			if(!err.IsEmpty()) return sub;
			One<ReportFormula::ExprNode> n;
			n.Create();
			n->kind = ReportFormula::ExprNode::N_UNARY;
			n->op   = "NOT";
			n->args.Add(sub.Detach());
			return n;
		}
		if(Cur().kind == TK_IDENT && CompareNoCase(Cur().text, "NOT") == 0 &&
		   toks[min(idx + 1, toks.GetCount() - 1)].kind != TK_LPAREN) {
			Next();
			auto sub = ParseUnary();
			if(!err.IsEmpty()) return sub;
			One<ReportFormula::ExprNode> n;
			n.Create();
			n->kind = ReportFormula::ExprNode::N_UNARY;
			n->op   = "NOT";
			n->args.Add(sub.Detach());
			return n;
		}
		return ParsePrimary();
	}

	One<ReportFormula::ExprNode> ParsePrimary()
	{
		const Token& t = Cur();
		if(t.kind == TK_NUMBER) {
			Next();
			One<ReportFormula::ExprNode> n;
			n.Create();
			n->kind = ReportFormula::ExprNode::N_LITERAL;
			n->lit  = ReportValue::Number(t.num);
			return n;
		}
		if(t.kind == TK_STRING) {
			Next();
			One<ReportFormula::ExprNode> n;
			n.Create();
			n->kind = ReportFormula::ExprNode::N_LITERAL;
			n->lit  = ReportValue::Str(t.text);
			return n;
		}
		if(t.kind == TK_FIELD) {
			Next();
			One<ReportFormula::ExprNode> n;
			n.Create();
			n->kind = ReportFormula::ExprNode::N_FIELD;
			n->op   = t.text;
			int dot = t.text.Find('.');
			if(dot >= 0 && !t.text.StartsWith("@")) {
				n->table = TrimBoth(t.text.Left(dot));
				n->field = TrimBoth(t.text.Mid(dot + 1));
			}
			else {
				n->field = TrimBoth(t.text);
			}
			return n;
		}
		if(t.kind == TK_LPAREN) {
			Next();
			auto inner = ParseOr();
			if(Cur().kind != TK_RPAREN) {
				err = Format("Expected ')' at position %d", Cur().pos + 1);
				return inner;
			}
			Next();
			return inner;
		}
		if(t.kind == TK_IDENT) {
			String name = t.text;
			Next();
			if(Cur().kind == TK_LPAREN) {
				Next(); // '('
				One<ReportFormula::ExprNode> n;
				n.Create();
				n->kind = ReportFormula::ExprNode::N_CALL;
				n->op   = ToUpper(name);
				if(Cur().kind != TK_RPAREN) {
					while(err.IsEmpty()) {
						auto arg = ParseOr();
						if(!err.IsEmpty())
							break;
						n->args.Add(arg.Detach());
						if(Cur().kind == TK_COMMA)
							Next();
						else
							break;
					}
				}
				if(err.IsEmpty()) {
					if(Cur().kind != TK_RPAREN)
						err = Format("Expected ')' after arguments to %s at position %d", name, Cur().pos + 1);
					else
						Next();
				}
				return n;
			}
			String up = ToUpper(name);
			One<ReportFormula::ExprNode> n;
			n.Create();
			if(up == "TRUE") {
				n->kind = ReportFormula::ExprNode::N_LITERAL;
				n->lit  = ReportValue::Bool(true);
				return n;
			}
			if(up == "FALSE") {
				n->kind = ReportFormula::ExprNode::N_LITERAL;
				n->lit  = ReportValue::Bool(false);
				return n;
			}
			if(up == "NULL" || up == "BLANK") {
				n->kind = ReportFormula::ExprNode::N_LITERAL;
				n->lit  = ReportValue::NullVal();
				return n;
			}
			// Bare identifier treated as unqualified field reference
			n->kind  = ReportFormula::ExprNode::N_FIELD;
			n->op    = name;
			n->field = name;
			return n;
		}

		err = Format("Unexpected token '%s' at position %d", t.text, t.pos + 1);
		return One<ReportFormula::ExprNode>();
	}

	const Vector<Token>& toks;
	int                  idx;
	int                  depth = 0;
	String&              err;
};

static constexpr int MAX_EVAL_DEPTH = 128;

static ReportValue EvalNode(const ReportFormula::ExprNode& node, const FormulaContext& ctx, int depth = 0);

static ReportValue EvalField(const ReportFormula::ExprNode& node, const FormulaContext& ctx)
{
	// Built-in system variables: [@PageNumber], [@PageCount], [@RowNumber], [@GroupRowNumber], [@PrintDate], [@PrintTime]
	if(node.field.StartsWith("@")) {
		String k = ToLower(node.field.Mid(1));
		if(k == "pagenumber" || k == "page")       return ReportValue::Number(ctx.pageNumber);
		if(k == "pagecount"  || k == "pages")      return ReportValue::Number(ctx.pageCount);
		if(k == "rownumber"  || k == "row")        return ReportValue::Number(ctx.rowNumber);
		if(k == "grouprownumber" || k == "grouprow") return ReportValue::Number(ctx.groupRowNumber);
		if(k == "printdate"  || k == "today")      return ReportValue::DateVal(Upp::IsNull(ctx.printDate) ? GetSysDate() : ctx.printDate);
		if(k == "printtime"  || k == "now")        return ReportValue::TimeVal(Upp::IsNull(ctx.printTime) ? GetSysTime() : ctx.printTime);
		int vi = ctx.vars.Find(k);
		if(vi >= 0)
			return ctx.vars[vi];
		return ReportValue::NullVal();
	}

	// Custom variables without table prefix
	if(node.table.IsEmpty()) {
		int vi = ctx.vars.Find(ToLower(node.field));
		if(vi >= 0)
			return ctx.vars[vi];
	}

	if(!ctx.data)
		return ReportValue::NullVal();

	// Qualified [table.field] or [table.#idx]
	if(!node.table.IsEmpty()) {
		int row = ctx.GetCursor(node.table);
		if(row < 0) {
			if(CompareNoCase(node.table, ctx.activeTable) == 0 && ctx.activeRow >= 0)
				row = ctx.activeRow;
			else if(ctx.data->GetRowCount(node.table) > 0)
				row = 0; // singleton / header / meta table
		}
		if(row < 0)
			return ReportValue::NullVal();
		return ctx.data->GetValue(node.table, row, node.field);
	}

	// Unqualified [field] or [#idx]: check active table first
	if(!ctx.activeTable.IsEmpty() && ctx.activeRow >= 0) {
		int col = ctx.data->ResolveFieldIndex(ctx.activeTable, node.field);
		if(col >= 0)
			return ctx.data->GetValue(ctx.activeTable, ctx.activeRow, col);
	}

	// Fallback: check singleton / cursor tables (e.g. "meta", "general", "params")
	Vector<String> tnames = ctx.data->GetTableNames();
	for(const String& tn : tnames) {
		int col = ctx.data->ResolveFieldIndex(tn, node.field);
		if(col >= 0) {
			int row = ctx.GetCursor(tn);
			if(row < 0 && ctx.data->GetRowCount(tn) > 0)
				row = 0;
			if(row >= 0)
				return ctx.data->GetValue(tn, row, col);
		}
	}
	return ReportValue::NullVal();
}

static Vector<int> BuildAllRowIndices(const ReportDataSource* data, const String& table)
{
	Vector<int> rows;
	if(!data || table.IsEmpty())
		return rows;
	int n = data->GetRowCount(table);
	rows.Reserve(n);
	for(int i = 0; i < n; ++i)
		rows.Add(i);
	return rows;
}

static ReportValue EvalAggregate(const String& fn,
                                 const Array<ReportFormula::ExprNode>& args,
                                 const FormulaContext& ctx,
                                 int depth)
{
	bool useAll = fn.EndsWith("_ALL");
	String baseFn = useAll ? fn.Left(fn.GetCount() - 4) : fn;

	// Determine target row list & table
	String targetTable = ctx.activeTable;
	Vector<int> ownedRows;
	const Vector<int>* rows = nullptr;

	if(baseFn == "RUNNING_SUM") {
		if(ctx.scopeRows && ctx.scopePos >= 0) {
			int limit = min(ctx.scopePos + 1, ctx.scopeRows->GetCount());
			ownedRows.Reserve(limit);
			for(int i = 0; i < limit; ++i)
				ownedRows.Add((*ctx.scopeRows)[i]);
			rows = &ownedRows;
		}
		else if(ctx.activeRow >= 0) {
			ownedRows.Reserve(ctx.activeRow + 1);
			for(int i = 0; i <= ctx.activeRow; ++i)
				ownedRows.Add(i);
			rows = &ownedRows;
		}
	}
	else if(useAll) {
		if(ctx.allRows) {
			rows = ctx.allRows;
		}
		else {
			if(targetTable.IsEmpty() && ctx.data)
				targetTable = ctx.data->GetDefaultTableName();
			ownedRows = BuildAllRowIndices(ctx.data, targetTable);
			rows = &ownedRows;
		}
	}
	else if(!ctx.scopeRows) {
		if(ctx.allRows) {
			rows = ctx.allRows;
		}
		else {
			if(targetTable.IsEmpty() && ctx.data)
				targetTable = ctx.data->GetDefaultTableName();
			ownedRows = BuildAllRowIndices(ctx.data, targetTable);
			rows = &ownedRows;
		}
	}
	else {
		rows = ctx.scopeRows;
	}

	if(!rows || rows->IsEmpty()) {
		if(baseFn == "COUNT" || baseFn == "COUNTIF" || baseFn == "SUM" || baseFn == "SUMIF" || baseFn == "RUNNING_SUM")
			return ReportValue::Number(0.0);
		return ReportValue::NullVal();
	}

	FormulaContext rowCtx = ctx;
	rowCtx.activeTable = targetTable;

	if(baseFn == "FIRST") {
		if(args.IsEmpty()) return ReportValue::NullVal();
		rowCtx.activeRow = (*rows)[0];
		rowCtx.SetCursor(targetTable, rowCtx.activeRow);
		return EvalNode(args[0], rowCtx, depth + 1);
	}
	if(baseFn == "LAST") {
		if(args.IsEmpty()) return ReportValue::NullVal();
		rowCtx.activeRow = rows->Top();
		rowCtx.SetCursor(targetTable, rowCtx.activeRow);
		return EvalNode(args[0], rowCtx, depth + 1);
	}
	if(baseFn == "COUNT") {
		if(args.IsEmpty())
			return ReportValue::Number((double)rows->GetCount());
		int cnt = 0;
		for(int r : *rows) {
			rowCtx.activeRow = r;
			rowCtx.SetCursor(targetTable, r);
			ReportValue v = EvalNode(args[0], rowCtx, depth + 1);
			if(v.IsError()) return v;
			if(!v.IsNull())
				++cnt;
		}
		return ReportValue::Number((double)cnt);
	}
	if(baseFn == "COUNTIF") {
		if(args.IsEmpty()) return ReportValue::Number(0.0);
		int cnt = 0;
		for(int r : *rows) {
			rowCtx.activeRow = r;
			rowCtx.SetCursor(targetTable, r);
			ReportValue c = EvalNode(args[0], rowCtx, depth + 1);
			if(c.IsError()) return c;
			if(c.AsBool())
				++cnt;
		}
		return ReportValue::Number((double)cnt);
	}
	if(baseFn == "SUM" || baseFn == "RUNNING_SUM" || baseFn == "AVG") {
		if(args.IsEmpty()) return ReportValue::Number(0.0);
		double sum = 0.0;
		int cnt = 0;
		for(int r : *rows) {
			rowCtx.activeRow = r;
			rowCtx.SetCursor(targetTable, r);
			ReportValue v = EvalNode(args[0], rowCtx, depth + 1);
			if(v.IsError()) return v;
			if(!v.IsNull()) {
				sum += v.AsNumber();
				++cnt;
			}
		}
		if(baseFn == "AVG")
			return cnt > 0 ? ReportValue::Number(sum / cnt) : ReportValue::NullVal();
		return ReportValue::Number(sum);
	}
	if(baseFn == "SUMIF") {
		if(args.GetCount() < 2) return ReportValue::Number(0.0);
		double sum = 0.0;
		for(int r : *rows) {
			rowCtx.activeRow = r;
			rowCtx.SetCursor(targetTable, r);
			ReportValue c = EvalNode(args[1], rowCtx, depth + 1);
			if(c.IsError()) return c;
			if(c.AsBool()) {
				ReportValue v = EvalNode(args[0], rowCtx, depth + 1);
				if(v.IsError()) return v;
				if(!v.IsNull())
					sum += v.AsNumber();
			}
		}
		return ReportValue::Number(sum);
	}
	if(baseFn == "GMIN" || baseFn == "GMAX" || baseFn == "MIN" || baseFn == "MAX") {
		if(args.IsEmpty()) return ReportValue::NullVal();
		bool isMin = (baseFn == "GMIN" || baseFn == "MIN");
		bool have = false;
		ReportValue best;
		for(int r : *rows) {
			rowCtx.activeRow = r;
			rowCtx.SetCursor(targetTable, r);
			ReportValue v = EvalNode(args[0], rowCtx, depth + 1);
			if(v.IsError()) return v;
			if(v.IsNull()) continue;
			if(!have || (isMin ? ReportValue::Compare(v, best) < 0 : ReportValue::Compare(v, best) > 0)) {
				best = v;
				have = true;
			}
		}
		return have ? best : ReportValue::NullVal();
	}

	return ReportValue::Error("#NAME?");
}

static ReportValue EvalCall(const String& fn,
                            const Array<ReportFormula::ExprNode>& args,
                            const FormulaContext& ctx,
                            int depth)
{
	// Short-circuiting conditionals & logic
	if(fn == "IF" || fn == "IIF") {
		if(args.GetCount() < 2) return ReportValue::Error("#ARGS!");
		ReportValue cond = EvalNode(args[0], ctx, depth + 1);
		if(cond.IsError()) return cond;
		if(cond.AsBool())
			return EvalNode(args[1], ctx, depth + 1);
		return args.GetCount() >= 3 ? EvalNode(args[2], ctx, depth + 1) : ReportValue::NullVal();
	}
	if(fn == "IFERROR") {
		if(args.GetCount() < 2) return ReportValue::Error("#ARGS!");
		ReportValue v = EvalNode(args[0], ctx, depth + 1);
		return v.IsError() ? EvalNode(args[1], ctx, depth + 1) : v;
	}
	if(fn == "SWITCH") {
		if(args.GetCount() < 3) return ReportValue::Error("#ARGS!");
		ReportValue target = EvalNode(args[0], ctx, depth + 1);
		if(target.IsError()) return target;
		int i = 1;
		while(i + 1 < args.GetCount()) {
			ReportValue k = EvalNode(args[i], ctx, depth + 1);
			if(k.IsError()) return k;
			if(ReportValue::Compare(target, k) == 0)
				return EvalNode(args[i + 1], ctx, depth + 1);
			i += 2;
		}
		return (i < args.GetCount()) ? EvalNode(args[i], ctx, depth + 1) : ReportValue::NullVal();
	}
	if(fn == "AND") {
		for(int i = 0; i < args.GetCount(); ++i) {
			ReportValue v = EvalNode(args[i], ctx, depth + 1);
			if(v.IsError()) return v;
			if(!v.AsBool()) return ReportValue::Bool(false);
		}
		return ReportValue::Bool(true);
	}
	if(fn == "OR") {
		for(int i = 0; i < args.GetCount(); ++i) {
			ReportValue v = EvalNode(args[i], ctx, depth + 1);
			if(v.IsError()) return v;
			if(v.AsBool()) return ReportValue::Bool(true);
		}
		return ReportValue::Bool(false);
	}

	// Aggregates
	if(fn == "SUM" || fn == "SUM_ALL" || fn == "AVG" || fn == "AVG_ALL" ||
	   fn == "COUNT" || fn == "COUNT_ALL" || fn == "SUMIF" || fn == "SUMIF_ALL" ||
	   fn == "COUNTIF" || fn == "COUNTIF_ALL" || fn == "RUNNING_SUM" ||
	   fn == "GMIN" || fn == "GMAX" || fn == "FIRST" || fn == "LAST" ||
	   ((fn == "MIN" || fn == "MAX") && args.GetCount() == 1))
	{
		return EvalAggregate(fn, args, ctx, depth);
	}

	// Evaluate scalar arguments eagerly
	Vector<ReportValue> ev;
	ev.Reserve(args.GetCount());
	for(int i = 0; i < args.GetCount(); ++i)
		ev.Add(EvalNode(args[i], ctx, depth + 1));

	// Null / blank helpers (do not swallow errors in other functions)
	if(fn == "ISBLANK" || fn == "ISNULL") {
		return ReportValue::Bool(ev.IsEmpty() || ev[0].IsNull() ||
		                         (ev[0].IsString() && ev[0].AsString().IsEmpty()));
	}
	for(const auto& v : ev)
		if(v.IsError()) return v;

	if(fn == "NOT") {
		return ReportValue::Bool(ev.IsEmpty() ? true : !ev[0].AsBool());
	}
	if(fn == "COALESCE" || fn == "NZ") {
		for(const auto& v : ev)
			if(!v.IsNull()) return v;
		return ReportValue::NullVal();
	}

	// Math
	if(fn == "ABS")   return ReportValue::Number(ev.IsEmpty() ? 0.0 : fabs(ev[0].AsNumber()));
	if(fn == "FLOOR") return ReportValue::Number(ev.IsEmpty() ? 0.0 : floor(ev[0].AsNumber()));
	if(fn == "CEIL")  return ReportValue::Number(ev.IsEmpty() ? 0.0 : ceil(ev[0].AsNumber()));
	if(fn == "SQRT") {
		double x = ev.IsEmpty() ? 0.0 : ev[0].AsNumber();
		return x < 0.0 ? ReportValue::Error("#NUM!") : ReportValue::Number(sqrt(x));
	}
	if(fn == "SIGN") {
		double x = ev.IsEmpty() ? 0.0 : ev[0].AsNumber();
		return ReportValue::Number(x > 1e-12 ? 1.0 : (x < -1e-12 ? -1.0 : 0.0));
	}
	if(fn == "ROUND") {
		double x = ev.IsEmpty() ? 0.0 : ev[0].AsNumber();
		int d = ev.GetCount() >= 2 ? clamp((int)ev[1].AsNumber(), -12, 12) : 0;
		double p = std::pow(10.0, d);
		return ReportValue::Number(std::round(x * p) / p);
	}
	if(fn == "MOD") {
		if(ev.GetCount() < 2) return ReportValue::Error("#ARGS!");
		double b = ev[1].AsNumber();
		if(fabs(b) < 1e-12) return ReportValue::Error("#DIV/0!");
		return ReportValue::Number(fmod(ev[0].AsNumber(), b));
	}
	if(fn == "MIN" || fn == "MAX") {
		bool isMin = (fn == "MIN");
		bool have = false;
		ReportValue best;
		for(const auto& v : ev) {
			if(v.IsNull()) continue;
			if(!have || (isMin ? ReportValue::Compare(v, best) < 0 : ReportValue::Compare(v, best) > 0)) {
				best = v;
				have = true;
			}
		}
		return have ? best : ReportValue::NullVal();
	}

	// String
	if(fn == "LEN")   return ReportValue::Number(ev.IsEmpty() ? 0.0 : (double)ev[0].AsString().GetCount());
	if(fn == "UPPER") return ReportValue::Str(ev.IsEmpty() ? String() : ToUpper(ev[0].AsString()));
	if(fn == "LOWER") return ReportValue::Str(ev.IsEmpty() ? String() : ToLower(ev[0].AsString()));
	if(fn == "TRIM")  return ReportValue::Str(ev.IsEmpty() ? String() : TrimBoth(ev[0].AsString()));
	if(fn == "CONCAT") {
		String s;
		for(const auto& v : ev) s << v.AsString();
		return ReportValue::Str(s);
	}
	if(fn == "LEFT") {
		if(ev.IsEmpty()) return ReportValue::Str(String());
		int n = ev.GetCount() >= 2 ? max(0, (int)ev[1].AsNumber()) : 1;
		return ReportValue::Str(ev[0].AsString().Left(n));
	}
	if(fn == "RIGHT") {
		if(ev.IsEmpty()) return ReportValue::Str(String());
		int n = ev.GetCount() >= 2 ? max(0, (int)ev[1].AsNumber()) : 1;
		return ReportValue::Str(ev[0].AsString().Right(n));
	}
	if(fn == "MID") {
		if(ev.GetCount() < 2) return ReportValue::Str(String());
		String s = ev[0].AsString();
		int start1 = max(1, (int)ev[1].AsNumber()); // Excel 1-based!
		int cnt = ev.GetCount() >= 3 ? max(0, (int)ev[2].AsNumber()) : s.GetCount();
		return ReportValue::Str(s.Mid(start1 - 1, cnt));
	}
	if(fn == "REPT") {
		if(ev.GetCount() < 2) return ReportValue::Str(String());
		String s = ev[0].AsString();
		int times = clamp((int)ev[1].AsNumber(), 0, 200);
		String out;
		for(int i = 0; i < times; ++i) out << s;
		return ReportValue::Str(out);
	}
	if(fn == "CONTAINS") {
		if(ev.GetCount() < 2) return ReportValue::Bool(false);
		return ReportValue::Bool(ToLower(ev[0].AsString()).Find(ToLower(ev[1].AsString())) >= 0);
	}
	if(fn == "FIND") {
		if(ev.GetCount() < 2) return ReportValue::Number(0.0);
		int p = ev[1].AsString().Find(ev[0].AsString());
		return ReportValue::Number(p >= 0 ? (double)(p + 1) : 0.0);
	}
	if(fn == "SUBSTITUTE") {
		if(ev.GetCount() < 3) return ReportValue::Str(String());
		String s = ev[0].AsString();
		s.Replace(ev[1].AsString(), ev[2].AsString());
		return ReportValue::Str(s);
	}

	// Formatting
	if(fn == "TEXT") {
		if(ev.IsEmpty()) return ReportValue::Str(String());
		String fmt = ev.GetCount() >= 2 ? ev[1].AsString() : String();
		return ReportValue::Str(ev[0].FormatValue(fmt));
	}
	if(fn == "FMT_ACCT") {
		if(ev.IsEmpty() || ev[0].IsNull()) return ReportValue::Str(String());
		int dec = ev.GetCount() >= 2 ? clamp((int)ev[1].AsNumber(), 0, 6) : 2;
		bool bz = ev.GetCount() >= 3 ? ev[2].AsBool() : false;
		return ReportValue::Str(ReportEz::FormatAccounting(ev[0].AsNumber(), dec, bz));
	}
	if(fn == "FMT_PCT") {
		if(ev.IsEmpty() || ev[0].IsNull()) return ReportValue::Str(String());
		int dec = ev.GetCount() >= 2 ? clamp((int)ev[1].AsNumber(), 0, 4) : 1;
		return ReportValue::Str(ReportEz::FormatPercent(ev[0].AsNumber(), dec));
	}
	if(fn == "FMT_NUM") {
		if(ev.IsEmpty() || ev[0].IsNull()) return ReportValue::Str(String());
		int dec = ev.GetCount() >= 2 ? clamp((int)ev[1].AsNumber(), 0, 6) : 2;
		double v = ev[0].AsNumber();
		String s = ReportEz::FormatAccounting(fabs(v), dec, false);
		return ReportValue::Str(v < -0.5 * pow(10.0, -dec) ? ("-" + s) : s);
	}
	if(fn == "FMT_DATE") {
		if(ev.IsEmpty() || ev[0].IsNull()) return ReportValue::Str(String());
		return ReportValue::Str(ev[0].FormatValue("date"));
	}

	// Date
	if(fn == "TODAY") return ReportValue::DateVal(Upp::IsNull(ctx.printDate) ? GetSysDate() : ctx.printDate);
	if(fn == "NOW")   return ReportValue::TimeVal(Upp::IsNull(ctx.printTime) ? GetSysTime() : ctx.printTime);
	if(fn == "YEAR") {
		Date d = ev.IsEmpty() ? Date(Null) : ev[0].AsDate();
		return Upp::IsNull(d) ? ReportValue::NullVal() : ReportValue::Number(d.year);
	}
	if(fn == "MONTH") {
		Date d = ev.IsEmpty() ? Date(Null) : ev[0].AsDate();
		return Upp::IsNull(d) ? ReportValue::NullVal() : ReportValue::Number(d.month);
	}
	if(fn == "DAY") {
		Date d = ev.IsEmpty() ? Date(Null) : ev[0].AsDate();
		return Upp::IsNull(d) ? ReportValue::NullVal() : ReportValue::Number(d.day);
	}
	if(fn == "DATEDIFF") {
		if(ev.GetCount() < 2) return ReportValue::NullVal();
		Date d1 = ev[0].AsDate(), d2 = ev[1].AsDate();
		if(Upp::IsNull(d1) || Upp::IsNull(d2)) return ReportValue::NullVal();
		return ReportValue::Number((double)(d2 - d1));
	}

	return ReportValue::Error("#NAME?(" + fn + ")");
}

static ReportValue EvalNode(const ReportFormula::ExprNode& node, const FormulaContext& ctx, int depth)
{
	if(depth > MAX_EVAL_DEPTH)
		return ReportValue::Error("#DEPTH!");

	switch(node.kind) {
	case ReportFormula::ExprNode::N_LITERAL:
		return node.lit;

	case ReportFormula::ExprNode::N_FIELD:
		return EvalField(node, ctx);

	case ReportFormula::ExprNode::N_UNARY: {
		ReportValue v = EvalNode(node.args[0], ctx, depth + 1);
		if(v.IsError()) return v;
		if(node.op == "-")   return ReportValue::Number(-v.AsNumber());
		if(node.op == "NOT") return ReportValue::Bool(!v.AsBool());
		return v;
	}

	case ReportFormula::ExprNode::N_BINARY: {
		if(node.op == "AND") {
			ReportValue l = EvalNode(node.args[0], ctx, depth + 1);
			if(l.IsError()) return l;
			if(!l.AsBool()) return ReportValue::Bool(false);
			ReportValue r = EvalNode(node.args[1], ctx, depth + 1);
			if(r.IsError()) return r;
			return ReportValue::Bool(r.AsBool());
		}
		if(node.op == "OR") {
			ReportValue l = EvalNode(node.args[0], ctx, depth + 1);
			if(l.IsError()) return l;
			if(l.AsBool()) return ReportValue::Bool(true);
			ReportValue r = EvalNode(node.args[1], ctx, depth + 1);
			if(r.IsError()) return r;
			return ReportValue::Bool(r.AsBool());
		}

		ReportValue l = EvalNode(node.args[0], ctx, depth + 1);
		if(l.IsError()) return l;
		ReportValue r = EvalNode(node.args[1], ctx, depth + 1);
		if(r.IsError()) return r;

		if(node.op == "&")  return ReportValue::Str(l.AsString() + r.AsString());
		if(node.op == "+")  return ReportValue::Number(l.AsNumber() + r.AsNumber());
		if(node.op == "-")  return ReportValue::Number(l.AsNumber() - r.AsNumber());
		if(node.op == "*")  return ReportValue::Number(l.AsNumber() * r.AsNumber());
		if(node.op == "^") {
			double res = std::pow(l.AsNumber(), r.AsNumber());
			if(std::isnan(res) || std::isinf(res))
				return ReportValue::Error("#NUM!");
			return ReportValue::Number(res);
		}
		if(node.op == "/") {
			double denom = r.AsNumber();
			if(fabs(denom) < 1e-12)
				return ReportValue::Error("#DIV/0!");
			return ReportValue::Number(l.AsNumber() / denom);
		}
		int cmp = ReportValue::Compare(l, r);
		if(node.op == "=")  return ReportValue::Bool(cmp == 0);
		if(node.op == "<>") return ReportValue::Bool(cmp != 0);
		if(node.op == "<")  return ReportValue::Bool(cmp < 0);
		if(node.op == "<=") return ReportValue::Bool(cmp <= 0);
		if(node.op == ">")  return ReportValue::Bool(cmp > 0);
		if(node.op == ">=") return ReportValue::Bool(cmp >= 0);
		return ReportValue::Error("#OP!");
	}

	case ReportFormula::ExprNode::N_CALL:
		return EvalCall(node.op, node.args, ctx, depth);
	}
	return ReportValue::NullVal();
}

} // anonymous namespace

bool ReportFormula::Parse(const String& rawText, String* outErr)
{
	raw = rawText;
	parseError.Clear();
	root.Clear();
	isFormula = false;
	valid = true;

	String trimmed = TrimLeft(rawText);
	if(!trimmed.StartsWith("=")) {
		return true; // plain literal text
	}

	isFormula = true;
	String expr = trimmed.Mid(1);
	if(TrimBoth(expr).IsEmpty()) {
		parseError = "Empty formula after '='";
		valid = false;
		if(outErr) *outErr = parseError;
		return false;
	}

	Lexer lex(expr);
	Vector<Token> toks = lex.Tokenize(parseError);
	if(!parseError.IsEmpty()) {
		valid = false;
		if(outErr) *outErr = parseError;
		return false;
	}

	Parser parser(toks, parseError);
	root = parser.ParseExpr();
	if(!parseError.IsEmpty() || !root) {
		valid = false;
		if(parseError.IsEmpty())
			parseError = "Invalid formula";
		if(outErr) *outErr = parseError;
		return false;
	}
	return true;
}

ReportValue ReportFormula::Eval(const FormulaContext& ctx) const
{
	if(!isFormula)
		return ReportValue::Str(raw);
	if(!valid || !root)
		return ReportValue::Error("#ERR:" + parseError);
	return EvalNode(*root, ctx);
}

bool ReportFormula::Validate(const String& rawText, String& outErr)
{
	ReportFormula f;
	return f.Parse(rawText, &outErr);
}

END_UPP_NAMESPACE
