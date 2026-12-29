#pragma once

#include "ReportEz.h"
#include "TextBox.h"
#include "ReportDataSource.h"
#include "ReportFormula.h"

NAMESPACE_UPP

struct ReportItemDef : public Moveable<ReportItemDef> {
	String id;
	String kind = "text";       // "text", "line", "box"
	int    x = 0;
	int    y = 0;
	int    w = 900;
	int    h = 130;
	String xFormula;            // optional dynamic left coordinate (600-DPI units)
	String wFormula;            // optional dynamic width (600-DPI units)

	String expression;          // literal text or "=formula"
	String format;              // "", "accounting", "currency", "number", "int", "percent", "date", "datetime"
	bool   blankZero = false;

	int    fontSizePt = 9;
	bool   bold = false;
	bool   italic = false;
	String alignH = "left";     // "left", "center", "right"
	String alignV = "center";   // "top", "center", "bottom"
	bool   wordWrap = false;

	String inkColor = "#000000";
	String paperColor;          // empty = transparent
	String borderColor;
	int    borderWidth = 0;
	int    lineWidth = 4;
	bool   doubleLine = false;

	// Optional conditional styling formulas (evaluated per row/band)
	String visibleFormula;
	String boldFormula;
	String inkFormula;
	String paperFormula;

	void Jsonize(JsonIO& jio);
};

struct ReportSectionDef : public Moveable<ReportSectionDef> {
	int    height = 0;          // 600-DPI units; 0 = auto from items
	bool   enabled = true;
	bool   keepWithNext = false;
	String keepWithNextFormula;
	bool   pageBreakBefore = false;
	bool   pageBreakAfter = false;
	String visibleFormula;
	Vector<ReportItemDef> items;

	ReportSectionDef() = default;
	ReportSectionDef(const ReportSectionDef& o)
		: height(o.height), enabled(o.enabled), keepWithNext(o.keepWithNext),
		  keepWithNextFormula(o.keepWithNextFormula), pageBreakBefore(o.pageBreakBefore),
		  pageBreakAfter(o.pageBreakAfter), visibleFormula(o.visibleFormula),
		  items(clone(o.items))
	{
	}
	ReportSectionDef& operator=(const ReportSectionDef& o)
	{
		if(this != &o) {
			height              = o.height;
			enabled             = o.enabled;
			keepWithNext        = o.keepWithNext;
			keepWithNextFormula = o.keepWithNextFormula;
			pageBreakBefore     = o.pageBreakBefore;
			pageBreakAfter      = o.pageBreakAfter;
			visibleFormula      = o.visibleFormula;
			items               = clone(o.items);
		}
		return *this;
	}
	ReportSectionDef(ReportSectionDef&&) = default;
	ReportSectionDef& operator=(ReportSectionDef&&) = default;

	bool IsEmpty() const { return !enabled || (height <= 0 && items.IsEmpty()); }
	void Jsonize(JsonIO& jio);
};

struct ReportGroupDef : public Moveable<ReportGroupDef> {
	String name;
	String groupBy;             // field name (e.g. "section_code") or "=formula"
	bool   descending = false;
	bool   sortByGroup = true;  // false preserves incoming row order (break on key change)
	bool   pageBreakBefore = false;
	bool   pageBreakAfter = false;
	ReportSectionDef header;
	ReportSectionDef footer;

	void Jsonize(JsonIO& jio);
};

struct ReportChildDetailDef : public Moveable<ReportChildDetailDef> {
	String name;
	String parentKey;
	String childTable;
	String childKey;
	ReportSectionDef header;
	ReportSectionDef detail;
	ReportSectionDef footer;

	void Jsonize(JsonIO& jio);
};

struct ReportSortDef : public Moveable<ReportSortDef> {
	String field;
	bool   descending = false;

	void Jsonize(JsonIO& jio);
};

struct ReportTemplate {
	String name;
	String description;
	String category = "Custom";

	String pageSize = "Letter";      // "Letter", "A4", "Legal"
	String orientation = "portrait"; // "portrait", "landscape"
	double marginLeftIn   = 0.6;
	double marginTopIn    = 0.55;
	double marginRightIn  = 0.6;
	double marginBottomIn = 0.55;

	String primaryTable;
	String filterFormula;
	Vector<ReportSortDef>        sortBy;
	Vector<ReportGroupDef>       groups;
	Vector<ReportChildDetailDef> childDetails;

	ReportSectionDef reportHeader;
	ReportSectionDef pageHeader;
	ReportSectionDef columnHeader;   // repeats at top of each page
	ReportSectionDef detail;
	ReportSectionDef pageFooter;
	ReportSectionDef reportFooter;

	void   Jsonize(JsonIO& jio);
	String ToJson(bool pretty = true) const;
	bool   FromJson(const String& json, String* outErr = nullptr);

	Size GetPageSizeUnits() const;
	Size GetPrintAreaUnits() const;

	static Color  ParseColorHex(const String& s, Color def = Null);
	static String FormatColorHex(Color c);

	// Auto-generate a clean starter banded template from any RecordSet/DataSet schema.
	static ReportTemplate CreateDefaultFromSchema(const String& title,
	                                              const ReportDataSource& ds,
	                                              const String& table = String());
};

// Crystal-Reports-style banded execution engine over ReportTemplate + ReportDataSource.
class ReportEngine {
public:
	static ReportEz::Document Render(const ReportTemplate& tpl,
	                                 const ReportDataSource& ds,
	                                 String* outErr = nullptr);

	static ReportEz::Document Render(const ReportTemplate& tpl,
	                                 lz::DataSet& ds,
	                                 String* outErr = nullptr);

	static ReportEz::Document Render(const ReportTemplate& tpl,
	                                 lz::RecordSet& rs,
	                                 const String& alias = String(),
	                                 String* outErr = nullptr);
};

END_UPP_NAMESPACE
