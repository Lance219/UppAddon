#include "ReportTemplate.h"
#include <algorithm>
#include <cmath>

NAMESPACE_UPP

// =============================================================================
// JSON Serialization
// =============================================================================

void ReportItemDef::Jsonize(JsonIO& jio)
{
	jio("id", id)
	   ("kind", kind)
	   ("x", x)
	   ("y", y)
	   ("w", w)
	   ("h", h)
	   ("x_formula", xFormula)
	   ("w_formula", wFormula)
	   ("expression", expression)
	   ("format", format)
	   ("blank_zero", blankZero)
	   ("font_size_pt", fontSizePt)
	   ("bold", bold)
	   ("italic", italic)
	   ("align_h", alignH)
	   ("align_v", alignV)
	   ("word_wrap", wordWrap)
	   ("ink_color", inkColor)
	   ("paper_color", paperColor)
	   ("border_color", borderColor)
	   ("border_width", borderWidth)
	   ("line_width", lineWidth)
	   ("double_line", doubleLine)
	   ("visible_formula", visibleFormula)
	   ("bold_formula", boldFormula)
	   ("ink_formula", inkFormula)
	   ("paper_formula", paperFormula);
}

void ReportSectionDef::Jsonize(JsonIO& jio)
{
	jio("height", height)
	   ("enabled", enabled)
	   ("keep_with_next", keepWithNext)
	   ("keep_with_next_formula", keepWithNextFormula)
	   ("page_break_before", pageBreakBefore)
	   ("page_break_after", pageBreakAfter)
	   ("visible_formula", visibleFormula)
	   ("items", items);
}

void ReportGroupDef::Jsonize(JsonIO& jio)
{
	jio("name", name)
	   ("group_by", groupBy)
	   ("descending", descending)
	   ("sort_by_group", sortByGroup)
	   ("page_break_before", pageBreakBefore)
	   ("page_break_after", pageBreakAfter)
	   ("header", header)
	   ("footer", footer);
}

void ReportChildDetailDef::Jsonize(JsonIO& jio)
{
	jio("name", name)
	   ("parent_key", parentKey)
	   ("child_table", childTable)
	   ("child_key", childKey)
	   ("header", header)
	   ("detail", detail)
	   ("footer", footer);
}

void ReportSortDef::Jsonize(JsonIO& jio)
{
	jio("field", field)
	   ("descending", descending);
}

void ReportTemplate::Jsonize(JsonIO& jio)
{
	jio("name", name)
	   ("description", description)
	   ("category", category)
	   ("page_size", pageSize)
	   ("orientation", orientation)
	   ("margin_left_in", marginLeftIn)
	   ("margin_top_in", marginTopIn)
	   ("margin_right_in", marginRightIn)
	   ("margin_bottom_in", marginBottomIn)
	   ("primary_table", primaryTable)
	   ("filter_formula", filterFormula)
	   ("sort_by", sortBy)
	   ("groups", groups)
	   ("child_details", childDetails)
	   ("report_header", reportHeader)
	   ("page_header", pageHeader)
	   ("column_header", columnHeader)
	   ("detail", detail)
	   ("page_footer", pageFooter)
	   ("report_footer", reportFooter);
}

String ReportTemplate::ToJson(bool pretty) const
{
	return StoreAsJson(*this, pretty);
}

static void SanitizeItem(ReportItemDef& it)
{
	if(IsNull(it.x))           it.x = 0;
	if(IsNull(it.y))           it.y = 0;
	if(IsNull(it.w))           it.w = 900;
	if(IsNull(it.h))           it.h = 130;
	if(IsNull(it.fontSizePt))  it.fontSizePt = 9;
	if(IsNull(it.borderWidth)) it.borderWidth = 0;
	if(IsNull(it.lineWidth))   it.lineWidth = 4;
}

static void SanitizeSection(ReportSectionDef& sec)
{
	if(IsNull(sec.height) || sec.height < 0)
		sec.height = 0;
	for(ReportItemDef& it : sec.items)
		SanitizeItem(it);
}

static void SanitizeTemplate(ReportTemplate& tpl)
{
	auto fixMargin = [](double& m, double def) {
		if(IsNull(m) || std::isnan(m) || std::isinf(m) || m < 0.0 || m > 5.0)
			m = def;
	};
	fixMargin(tpl.marginLeftIn,   0.6);
	fixMargin(tpl.marginTopIn,    0.55);
	fixMargin(tpl.marginRightIn,  0.6);
	fixMargin(tpl.marginBottomIn, 0.55);

	SanitizeSection(tpl.reportHeader);
	SanitizeSection(tpl.pageHeader);
	SanitizeSection(tpl.columnHeader);
	SanitizeSection(tpl.detail);
	SanitizeSection(tpl.pageFooter);
	SanitizeSection(tpl.reportFooter);
	for(ReportGroupDef& g : tpl.groups) {
		SanitizeSection(g.header);
		SanitizeSection(g.footer);
	}
	for(ReportChildDetailDef& cd : tpl.childDetails) {
		SanitizeSection(cd.header);
		SanitizeSection(cd.detail);
		SanitizeSection(cd.footer);
	}
}

bool ReportTemplate::FromJson(const String& json, String* outErr)
{
	try {
		Value v = ParseJSON(json);
		if(v.IsError()) {
			if(outErr) *outErr = GetErrorText(v);
			return false;
		}
		if(!IsValueMap(v)) {
			if(outErr) *outErr = "Expected JSON object for ReportTemplate";
			return false;
		}
		ReportTemplate tmp;
		LoadFromJsonValue(tmp, v);
		SanitizeTemplate(tmp);
		*this = std::move(tmp);
		return true;
	}
	catch(const Exc& e) {
		if(outErr) *outErr = e;
		return false;
	}
	catch(...) {
		if(outErr) *outErr = "Failed to parse ReportTemplate JSON";
		return false;
	}
}

Size ReportTemplate::GetPageSizeUnits() const
{
	String ps = ToLower(TrimBoth(pageSize));
	int w = ReportEz::Inch(8.5);
	int h = ReportEz::Inch(11.0);
	if(ps == "a4") {
		w = ReportEz::MM(210.0);
		h = ReportEz::MM(297.0);
	}
	else if(ps == "legal") {
		w = ReportEz::Inch(8.5);
		h = ReportEz::Inch(14.0);
	}
	if(ToLower(TrimBoth(orientation)) == "landscape")
		Swap(w, h);
	return Size(w, h);
}

Size ReportTemplate::GetPrintAreaUnits() const
{
	Size pg = GetPageSizeUnits();
	int ml = ReportEz::Inch(max(0.0, marginLeftIn));
	int mt = ReportEz::Inch(max(0.0, marginTopIn));
	int mr = ReportEz::Inch(max(0.0, marginRightIn));
	int mb = ReportEz::Inch(max(0.0, marginBottomIn));
	return Size(max(600, pg.cx - ml - mr), max(600, pg.cy - mt - mb));
}

Color ReportTemplate::ParseColorHex(const String& s, Color def)
{
	String t = TrimBoth(s);
	if(t.IsEmpty())
		return def;
	if(t.StartsWith("#"))
		t = t.Mid(1);
	if(t.GetCount() == 6) {
		auto hexByte = [](const char* p) -> int {
			auto h = [](char c) -> int {
				if(c >= '0' && c <= '9') return c - '0';
				if(c >= 'a' && c <= 'f') return c - 'a' + 10;
				if(c >= 'A' && c <= 'F') return c - 'A' + 10;
				return -1;
			};
			int hi = h(p[0]), lo = h(p[1]);
			return (hi >= 0 && lo >= 0) ? (hi * 16 + lo) : -1;
		};
		int r = hexByte(~t);
		int g = hexByte(~t + 2);
		int b = hexByte(~t + 4);
		if(r >= 0 && g >= 0 && b >= 0)
			return Color(r, g, b);
	}
	return def;
}

String ReportTemplate::FormatColorHex(Color c)
{
	if(IsNull(c))
		return String();
	return Format("#%02X%02X%02X", c.GetR(), c.GetG(), c.GetB());
}

// =============================================================================
// Starter Template Generators
// =============================================================================

ReportTemplate ReportTemplate::CreateDefaultFromSchema(const String& title,
                                                       const ReportDataSource& ds,
                                                       const String& table)
{
	ReportTemplate tpl;
	tpl.name = title.IsEmpty() ? String("Custom Report") : title;
	tpl.primaryTable = table.IsEmpty() ? ds.GetDefaultTableName() : table;

	Vector<ReportFieldSchema> fields = ds.GetSchema(tpl.primaryTable);
	if(fields.GetCount() > 6) {
		tpl.orientation = "landscape";
		tpl.marginLeftIn = tpl.marginRightIn = 0.5;
	}
	const int W = tpl.GetPrintAreaUnits().cx;

	// Page Header
	tpl.pageHeader.height = 380;
	{
		ReportItemDef& it = tpl.pageHeader.items.Add();
		it.kind = "text"; it.x = 0; it.y = 0; it.w = W; it.h = 180;
		it.expression = tpl.name;
		it.fontSizePt = 14; it.bold = true; it.alignH = "center";
	}
	{
		ReportItemDef& it = tpl.pageHeader.items.Add();
		it.kind = "text"; it.x = W - 1500; it.y = 20; it.w = 1500; it.h = 110;
		it.expression = "=FMT_DATE([@PrintDate])";
		it.fontSizePt = 8; it.alignH = "right"; it.inkColor = "#667080";
	}

	// Page Footer
	tpl.pageFooter.height = 175;
	{
		ReportItemDef& ln = tpl.pageFooter.items.Add();
		ln.kind = "line"; ln.x = 0; ln.y = 20; ln.w = W; ln.h = 0;
		ln.lineWidth = 4; ln.inkColor = "#B4BCC6";
	}
	{
		ReportItemDef& it = tpl.pageFooter.items.Add();
		it.kind = "text"; it.x = 0; it.y = 40; it.w = W / 2; it.h = 120;
		it.expression = "ReportEz";
		it.fontSizePt = 8; it.inkColor = "#6E7682";
	}
	{
		ReportItemDef& it = tpl.pageFooter.items.Add();
		it.kind = "text"; it.x = W / 2; it.y = 40; it.w = W / 2; it.h = 120;
		it.expression = "=\"Page \" & [@PageNumber] & \" of \" & [@PageCount]";
		it.fontSizePt = 8; it.alignH = "right"; it.inkColor = "#5A626E";
	}

	// Column Header, Detail & Report Footer
	if(!fields.IsEmpty()) {
		int colCount = min(fields.GetCount(), 10);
		int colW = W / colCount;
		const int chH = 155;
		tpl.columnHeader.height = chH + 30;
		{
			ReportItemDef& bg = tpl.columnHeader.items.Add();
			bg.kind = "box"; bg.x = 0; bg.y = 0; bg.w = W; bg.h = chH;
			bg.paperColor = "#EEF2F8";
		}
		{
			ReportItemDef& ln = tpl.columnHeader.items.Add();
			ln.kind = "line"; ln.x = 0; ln.y = chH; ln.w = W; ln.h = 0;
			ln.lineWidth = 8; ln.inkColor = "#3C4B64";
		}

		tpl.detail.height = 135;
		tpl.reportFooter.height = 165;
		bool anyNumeric = false;

		for(int i = 0; i < colCount; ++i) {
			const auto& f = fields[i];
			bool isNum = (f.typeName == "double" || f.typeName == "float");
			bool isInt = (f.typeName.StartsWith("int") || f.typeName.StartsWith("uint"));
			int x = i * colW;

			ReportItemDef& h = tpl.columnHeader.items.Add();
			h.kind = "text"; h.x = x + 20; h.y = 0; h.w = colW - 40; h.h = chH;
			h.expression = f.name;
			h.fontSizePt = 9; h.bold = true;
			h.alignH = (isNum || isInt) ? "right" : "left";

			ReportItemDef& d = tpl.detail.items.Add();
			d.kind = "text"; d.x = x + 20; d.y = 0; d.w = colW - 40; d.h = 130;
			d.expression = Format("=[%s]", f.name);
			d.fontSizePt = 9;
			d.alignH = (isNum || isInt) ? "right" : "left";
			if(isNum) {
				d.format = "accounting";
				anyNumeric = true;

				ReportItemDef& tot = tpl.reportFooter.items.Add();
				tot.kind = "text"; tot.x = x + 20; tot.y = 10; tot.w = colW - 40; tot.h = 135;
				tot.expression = Format("=SUM([%s])", f.name);
				tot.format = "accounting";
				tot.fontSizePt = 9; tot.bold = true; tot.alignH = "right";
			}
			else if(f.typeName == "date") {
				d.format = "date";
			}
		}

		if(anyNumeric) {
			ReportItemDef& ln = tpl.reportFooter.items.Add();
			ln.kind = "line"; ln.x = 0; ln.y = 4; ln.w = W; ln.h = 0;
			ln.lineWidth = 6; ln.inkColor = "#3C4B64";
			ReportItemDef& lbl = tpl.reportFooter.items.Add();
			lbl.kind = "text"; lbl.x = 20; lbl.y = 10; lbl.w = colW - 40; lbl.h = 135;
			lbl.expression = "Total"; lbl.fontSizePt = 9; lbl.bold = true;
		}
		else {
			tpl.reportFooter.enabled = false;
			tpl.reportFooter.height = 0;
		}
	}

	return tpl;
}

// =============================================================================
// Banded ReportEngine Execution
// =============================================================================

namespace {

struct CompiledItem {
	const ReportItemDef* def = nullptr;
	ReportFormula expr;
	ReportFormula xExpr;
	ReportFormula wExpr;
	ReportFormula visExpr;
	ReportFormula boldExpr;
	ReportFormula inkExpr;
	ReportFormula paperExpr;
};

struct CompiledSection {
	const ReportSectionDef* def = nullptr;
	ReportFormula           visExpr;
	ReportFormula           keepWithNextExpr;
	Array<CompiledItem>     items;

	void Compile(const ReportSectionDef& s)
	{
		def = &s;
		if(!s.visibleFormula.IsEmpty())
			visExpr.Parse(s.visibleFormula);
		if(!s.keepWithNextFormula.IsEmpty())
			keepWithNextExpr.Parse(s.keepWithNextFormula);
		items.Clear();
		items.Reserve(s.items.GetCount());
		for(const ReportItemDef& it : s.items) {
			CompiledItem& ci = items.Add();
			ci.def = &it;
			ci.expr.Parse(it.expression);
			if(!it.xFormula.IsEmpty())       ci.xExpr.Parse(it.xFormula);
			if(!it.wFormula.IsEmpty())       ci.wExpr.Parse(it.wFormula);
			if(!it.visibleFormula.IsEmpty()) ci.visExpr.Parse(it.visibleFormula);
			if(!it.boldFormula.IsEmpty())    ci.boldExpr.Parse(it.boldFormula);
			if(!it.inkFormula.IsEmpty())     ci.inkExpr.Parse(it.inkFormula);
			if(!it.paperFormula.IsEmpty())   ci.paperExpr.Parse(it.paperFormula);
		}
	}
};

struct CompiledGroup {
	const ReportGroupDef* def = nullptr;
	ReportFormula         keyExpr;
	CompiledSection       header;
	CompiledSection       footer;
};

struct CompiledChildDetail {
	const ReportChildDetailDef* def = nullptr;
	ReportRelationIndex         index;
	CompiledSection             header;
	CompiledSection             detail;
	CompiledSection             footer;
};

static void EmitSectionIntoBand(const CompiledSection& cs,
                                const FormulaContext& ctx,
                                ReportEz::Band& band,
                                bool& emitted)
{
	emitted = false;
	if(!cs.def || cs.def->IsEmpty())
		return;
	if(!cs.def->visibleFormula.IsEmpty() && !cs.visExpr.Eval(ctx).AsBool())
		return;

	emitted = true;
	bool kwn = cs.def->keepWithNext;
	if(!cs.def->keepWithNextFormula.IsEmpty())
		kwn = cs.keepWithNextExpr.Eval(ctx).AsBool();
	band.KeepWithNext(kwn);
	if(cs.def->pageBreakBefore)
		band.PageBreakBefore(true);

	for(const CompiledItem& ci : cs.items) {
		const ReportItemDef& d = *ci.def;
		if(!d.visibleFormula.IsEmpty() && !ci.visExpr.Eval(ctx).AsBool())
			continue;

		int x = d.x;
		if(!d.xFormula.IsEmpty())
			x = (int)ci.xExpr.Eval(ctx).AsNumber((double)d.x);

		int w = d.w;
		if(!d.wFormula.IsEmpty())
			w = max(0, (int)ci.wExpr.Eval(ctx).AsNumber((double)d.w));

		Color ink = ReportTemplate::ParseColorHex(d.inkColor, Black());
		if(!d.inkFormula.IsEmpty()) {
			String s = ci.inkExpr.Eval(ctx).AsString();
			Color c = ReportTemplate::ParseColorHex(s, Null);
			if(!IsNull(c)) ink = c;
		}
		Color paper = ReportTemplate::ParseColorHex(d.paperColor, Null);
		if(!d.paperFormula.IsEmpty()) {
			String s = ci.paperExpr.Eval(ctx).AsString();
			paper = ReportTemplate::ParseColorHex(s, Null);
		}
		Color border = ReportTemplate::ParseColorHex(d.borderColor, Null);

		String kind = ToLower(TrimBoth(d.kind));
		if(kind == "line") {
			ReportEz::Line& ln = band.AddLine();
			if(abs(d.h) > abs(w))
				ln.Vert(x, d.y, d.h);
			else
				ln.Horz(x, d.y, w);
			ln.Width(max(1, d.lineWidth)).Color(ink);
			if(d.doubleLine)
				ln.Double(true, 16);
		}
		else if(kind == "box") {
			band.AddBox().Rect(x, d.y, x + w, d.y + d.h)
			    .Fill(paper).Border(border, d.borderWidth);
		}
		else {
			ReportValue val = ci.expr.Eval(ctx);
			String txt = d.format.IsEmpty() ? val.AsString()
			                                : val.FormatValue(d.format, d.blankZero);
			bool bold = d.bold;
			if(!d.boldFormula.IsEmpty())
				bold = ci.boldExpr.Eval(ctx).AsBool();

			TextBox& tb = band.AddText();
			tb.Rect(x, d.y, x + w, d.y + d.h)
			  .Text(txt)
			  .FontHeight(max(5, d.fontSizePt))
			  .Bold(bold)
			  .Italic(d.italic)
			  .Ink(ink)
			  .Wrap(d.wordWrap);
			if(!IsNull(paper))
				tb.Paper(paper);

			String ah = ToLower(TrimBoth(d.alignH));
			String av = ToLower(TrimBoth(d.alignV));
			if(av == "top") {
				if(ah == "right")       tb.AlignTopRight();
				else if(ah == "center") tb.AlignTopCenter();
				else                    tb.AlignTopLeft();
			}
			else if(av == "bottom") {
				if(ah == "right")       tb.AlignBottomRight();
				else if(ah == "center") tb.AlignBottomCenter();
				else                    tb.AlignBottomLeft();
			}
			else {
				if(ah == "right")       tb.AlignCenterRight();
				else if(ah == "center") tb.AlignCenterCenter();
				else                    tb.AlignCenterLeft();
			}
		}
	}

	if(cs.def->height > 0)
		band.SetHeight(cs.def->height);
}

static ReportValue EvalGroupKey(const CompiledGroup& cg, const ReportDataSource& ds,
                                const String& table, int row)
{
	if(cg.keyExpr.IsFormula()) {
		FormulaContext ctx;
		ctx.data = &ds;
		ctx.activeTable = table;
		ctx.activeRow = row;
		ctx.SetCursor(table, row);
		return cg.keyExpr.Eval(ctx);
	}
	return ds.GetValue(table, row, cg.def->groupBy);
}

} // anonymous namespace

ReportEz::Document ReportEngine::Render(const ReportTemplate& tpl,
                                        const ReportDataSource& ds,
                                        String* outErr)
{
	ReportEz rpt;
	Size pg = tpl.GetPageSizeUnits();
	rpt.SetPageSize(pg.cx, pg.cy);
	rpt.SetMarginsInInch(tpl.marginLeftIn, tpl.marginTopIn, tpl.marginRightIn, tpl.marginBottomIn);

	String mainTable = tpl.primaryTable.IsEmpty() ? ds.GetDefaultTableName() : tpl.primaryTable;

	// Compile all sections
	CompiledSection csReportHdr, csPageHdr, csColHdr, csDetail, csPageFtr, csReportFtr;
	csReportHdr.Compile(tpl.reportHeader);
	csPageHdr.Compile(tpl.pageHeader);
	csColHdr.Compile(tpl.columnHeader);
	csDetail.Compile(tpl.detail);
	csPageFtr.Compile(tpl.pageFooter);
	csReportFtr.Compile(tpl.reportFooter);

	Array<CompiledGroup> cgroups;
	cgroups.Reserve(tpl.groups.GetCount());
	for(const ReportGroupDef& g : tpl.groups) {
		CompiledGroup& cg = cgroups.Add();
		cg.def = &g;
		if(TrimLeft(g.groupBy).StartsWith("="))
			cg.keyExpr.Parse(g.groupBy);
		cg.header.Compile(g.header);
		cg.footer.Compile(g.footer);
	}

	Array<CompiledChildDetail> cchildren;
	cchildren.Reserve(tpl.childDetails.GetCount());
	for(const ReportChildDetailDef& cd : tpl.childDetails) {
		CompiledChildDetail& cc = cchildren.Add();
		cc.def = &cd;
		ReportRelationDef rel;
		rel.name        = cd.name;
		rel.parentTable = mainTable;
		rel.parentKey   = cd.parentKey;
		rel.childTable  = cd.childTable;
		rel.childKey    = cd.childKey;
		cc.index = ds.BuildRelationIndex(rel);
		cc.header.Compile(cd.header);
		cc.detail.Compile(cd.detail);
		cc.footer.Compile(cd.footer);
	}

	// Collect and filter primary rows
	Vector<int> allRows;
	int rawCount = ds.GetRowCount(mainTable);
	allRows.Reserve(rawCount);

	ReportFormula filterExpr;
	bool hasFilter = !TrimBoth(tpl.filterFormula).IsEmpty();
	if(hasFilter) {
		String ferr;
		String rawF = TrimLeft(tpl.filterFormula);
		if(!rawF.StartsWith("=")) rawF = "=" + rawF;
		if(!filterExpr.Parse(rawF, &ferr)) {
			if(outErr) *outErr = "Filter formula error: " + ferr;
			hasFilter = false;
		}
	}

	Date printDate = GetSysDate();
	Time printTime = GetSysTime();

	for(int r = 0; r < rawCount; ++r) {
		if(hasFilter) {
			FormulaContext fctx;
			fctx.data = &ds;
			fctx.activeTable = mainTable;
			fctx.activeRow = r;
			fctx.SetCursor(mainTable, r);
			fctx.printDate = printDate;
			fctx.printTime = printTime;
			if(!filterExpr.Eval(fctx).AsBool())
				continue;
		}
		allRows.Add(r);
	}

	// Sort rows by any group with sortByGroup=true, followed by tpl.sortBy (precomputing sort keys once)
	Vector<bool> sortDesc;
	for(const auto& cg : cgroups)
		if(cg.def->sortByGroup) sortDesc.Add(cg.def->descending);
	for(const ReportSortDef& sd : tpl.sortBy)
		sortDesc.Add(sd.descending);

	if(!sortDesc.IsEmpty() && allRows.GetCount() > 1) {
		struct SortEntry : public Moveable<SortEntry> {
			int                 row = 0;
			Vector<ReportValue> keys;
		};
		Vector<SortEntry> entries;
		entries.Reserve(allRows.GetCount());
		for(int r : allRows) {
			SortEntry& e = entries.Add();
			e.row = r;
			e.keys.Reserve(sortDesc.GetCount());
			for(const auto& cg : cgroups)
				if(cg.def->sortByGroup)
					e.keys.Add(EvalGroupKey(cg, ds, mainTable, r));
			for(const ReportSortDef& sd : tpl.sortBy)
				e.keys.Add(ds.GetValue(mainTable, r, sd.field));
		}

		std::stable_sort(entries.begin(), entries.end(), [&](const SortEntry& a, const SortEntry& b) {
			for(int k = 0; k < sortDesc.GetCount(); ++k) {
				int c = ReportValue::CompareForSort(a.keys[k], b.keys[k]);
				if(c != 0)
					return sortDesc[k] ? (c > 0) : (c < 0);
			}
			return false;
		});

		for(int i = 0; i < entries.GetCount(); ++i)
			allRows[i] = entries[i].row;
	}

	FormulaContext baseCtx;
	baseCtx.data        = &ds;
	baseCtx.activeTable = mainTable;
	baseCtx.activeRow   = allRows.IsEmpty() ? -1 : allRows[0];
	baseCtx.scopeRows   = &allRows;
	baseCtx.allRows     = &allRows;
	baseCtx.printDate   = printDate;
	baseCtx.printTime   = printTime;
	if(baseCtx.activeRow >= 0)
		baseCtx.SetCursor(mainTable, baseCtx.activeRow);

	// Page Header / Footer callbacks (evaluated with exact pageNo / pageCount during Pass 2!)
	if(!tpl.pageHeader.IsEmpty()) {
		rpt.SetPageHeader([&](ReportEz::Band& hdr, int pageNo, int pageCount) {
			FormulaContext pctx = baseCtx;
			pctx.pageNumber = pageNo;
			pctx.pageCount  = pageCount;
			bool emitted = false;
			EmitSectionIntoBand(csPageHdr, pctx, hdr, emitted);
		});
	}
	if(!tpl.pageFooter.IsEmpty()) {
		rpt.SetPageFooter([&](ReportEz::Band& ftr, int pageNo, int pageCount) {
			FormulaContext pctx = baseCtx;
			pctx.pageNumber = pageNo;
			pctx.pageCount  = pageCount;
			bool emitted = false;
			EmitSectionIntoBand(csPageFtr, pctx, ftr, emitted);
		});
	}
	if(!tpl.columnHeader.IsEmpty()) {
		ReportEz::Band ch;
		bool emitted = false;
		EmitSectionIntoBand(csColHdr, baseCtx, ch, emitted);
		if(emitted)
			rpt.SetRepeatingHeader(std::move(ch));
	}

	bool pendingPageBreak = false;

	auto emitBodySection = [&](const CompiledSection& cs, const FormulaContext& ctx,
	                           bool extraBreakBefore = false) -> bool {
		bool wantBreak = pendingPageBreak || extraBreakBefore;
		if(!cs.def || cs.def->IsEmpty()) {
			if(extraBreakBefore)
				pendingPageBreak = true;
			return false;
		}
		ReportEz::Band tmp;
		bool emitted = false;
		EmitSectionIntoBand(cs, ctx, tmp, emitted);
		if(!emitted) {
			if(extraBreakBefore)
				pendingPageBreak = true;
			return false;
		}
		if(wantBreak) {
			tmp.PageBreakBefore(true);
			pendingPageBreak = false;
		}
		rpt.AddBand() = std::move(tmp);
		if(cs.def->pageBreakAfter)
			pendingPageBreak = true;
		return true;
	};

	// Report Header
	emitBodySection(csReportHdr, baseCtx);

	int globalRowCounter = 0;

	// Recursive group & detail traversal
	auto walkGroups = [&](this auto&& self, int gIdx, const Vector<int>& slice) -> void {
		if(slice.IsEmpty())
			return;

		if(gIdx >= cgroups.GetCount()) {
			// Detail rows for this leaf slice
			for(int pos = 0; pos < slice.GetCount(); ++pos) {
				int r = slice[pos];
				++globalRowCounter;
				FormulaContext dctx = baseCtx;
				dctx.activeTable    = mainTable;
				dctx.activeRow      = r;
				dctx.scopeRows      = &slice;
				dctx.scopePos       = pos;
				dctx.rowNumber      = globalRowCounter;
				dctx.groupRowNumber = pos + 1;
				dctx.SetCursor(mainTable, r);

				emitBodySection(csDetail, dctx);

				// Emit any master-detail child bands linked to this parent row
				for(const CompiledChildDetail& cc : cchildren) {
					String pkey = ds.GetValue(mainTable, r, cc.def->parentKey).KeyString();
					const Vector<int>& childRows = cc.index.FindRows(pkey);
					if(childRows.IsEmpty())
						continue;

					FormulaContext cbase = dctx;
					cbase.activeTable = cc.def->childTable;
					cbase.activeRow   = childRows[0];
					cbase.scopeRows   = &childRows;
					cbase.scopePos    = 0;
					cbase.SetCursor(cc.def->childTable, childRows[0]);
					emitBodySection(cc.header, cbase);

					for(int cp = 0; cp < childRows.GetCount(); ++cp) {
						int cr = childRows[cp];
						FormulaContext crctx = cbase;
						crctx.activeRow      = cr;
						crctx.scopePos       = cp;
						crctx.groupRowNumber = cp + 1;
						crctx.SetCursor(cc.def->childTable, cr);
						emitBodySection(cc.detail, crctx);
					}

					FormulaContext cftr = cbase;
					cftr.activeRow = childRows.Top();
					cftr.scopePos  = childRows.GetCount() - 1;
					cftr.SetCursor(cc.def->childTable, childRows.Top());
					emitBodySection(cc.footer, cftr);
				}
			}
			return;
		}

		// Partition slice into contiguous runs sharing the same group key
		const CompiledGroup& cg = cgroups[gIdx];
		int start = 0;
		while(start < slice.GetCount()) {
			String curKey = EvalGroupKey(cg, ds, mainTable, slice[start]).KeyString();
			int end = start + 1;
			while(end < slice.GetCount() &&
			      EvalGroupKey(cg, ds, mainTable, slice[end]).KeyString() == curKey)
				++end;

			Vector<int> sub;
			sub.Reserve(end - start);
			for(int k = start; k < end; ++k)
				sub.Add(slice[k]);

			FormulaContext ghCtx = baseCtx;
			ghCtx.activeTable = mainTable;
			ghCtx.activeRow   = sub[0];
			ghCtx.scopeRows   = &sub;
			ghCtx.scopePos    = 0;
			ghCtx.SetCursor(mainTable, sub[0]);

			bool grpBreakBefore = (cg.def->pageBreakBefore && start > 0);
			emitBodySection(cg.header, ghCtx, grpBreakBefore);

			self(gIdx + 1, sub);

			FormulaContext gfCtx = baseCtx;
			gfCtx.activeTable = mainTable;
			gfCtx.activeRow   = sub.Top();
			gfCtx.scopeRows   = &sub;
			gfCtx.scopePos    = sub.GetCount() - 1;
			gfCtx.SetCursor(mainTable, sub.Top());
			emitBodySection(cg.footer, gfCtx);

			if(cg.def->pageBreakAfter)
				pendingPageBreak = true;

			start = end;
		}
	};

	walkGroups(0, allRows);

	// Report Footer
	{
		FormulaContext rfCtx = baseCtx;
		rfCtx.activeRow = allRows.IsEmpty() ? -1 : allRows.Top();
		rfCtx.scopeRows = &allRows;
		rfCtx.scopePos  = allRows.GetCount() - 1;
		if(rfCtx.activeRow >= 0)
			rfCtx.SetCursor(mainTable, rfCtx.activeRow);
		emitBodySection(csReportFtr, rfCtx);
	}

	return rpt.Build();
}

ReportEz::Document ReportEngine::Render(const ReportTemplate& tpl,
                                        lz::DataSet& ds,
                                        String* outErr)
{
	ReportDataSource src(ds);
	return Render(tpl, src, outErr);
}

ReportEz::Document ReportEngine::Render(const ReportTemplate& tpl,
                                        lz::RecordSet& rs,
                                        const String& alias,
                                        String* outErr)
{
	ReportDataSource src(rs, alias);
	return Render(tpl, src, outErr);
}

END_UPP_NAMESPACE
