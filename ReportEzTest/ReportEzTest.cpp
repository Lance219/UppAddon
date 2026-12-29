#include <plugin/gtest/gtest.h>
#include <ReportEz/ReportEz.h>
#include <ReportEz/TextBox.h>
#include <ReportEz/ReportDataSource.h>
#include <ReportEz/ReportFormula.h>
#include <ReportEz/ReportTemplate.h>
#include <cmath>
#include <limits>

using namespace Upp;

namespace {

lz::DataSet BuildSampleInvoiceDataSet()
{
	lz::DataSet ds;
	{
		lz::RecordSet& meta = ds.Add("meta");
		meta.AddField("company", lz::FT_STRING);
		meta.AddField("as_of", lz::FT_DATE);
		meta.PhysicalLayout();
		meta.Append();
		meta["company"].Set("Acme Holdings Ltd.");
		meta["as_of"].Set(Date(2025, 12, 31));
	}
	{
		lz::RecordSet& inv = ds.Add("invoice");
		inv.AddField("id", lz::FT_INT32);
		inv.AddField("region", lz::FT_STRING);
		inv.AddField("number", lz::FT_STRING);
		inv.AddField("total", lz::FT_DOUBLE);
		inv.PhysicalLayout();
		auto addInv = [&](int id, const char* reg, const char* num, double tot) {
			inv.Append();
			inv["id"].Set(id);
			inv["region"].Set(reg);
			inv["number"].Set(num);
			inv["total"].Set(tot);
		};
		addInv(1, "East", "INV-101", 300.0);
		addInv(2, "West", "INV-102", 150.0);
		addInv(3, "East", "INV-103", 450.0);
	}
	{
		lz::RecordSet& ln = ds.Add("inv_line");
		ln.AddField("invoice_id", lz::FT_INT32);
		ln.AddField("item", lz::FT_STRING);
		ln.AddField("qty", lz::FT_DOUBLE);
		ln.AddField("price", lz::FT_DOUBLE);
		ln.PhysicalLayout();
		auto addLn = [&](int iid, const char* item, double q, double p) {
			ln.Append();
			ln["invoice_id"].Set(iid);
			ln["item"].Set(item);
			ln["qty"].Set(q);
			ln["price"].Set(p);
		};
		addLn(1, "Widget A", 2.0, 100.0);
		addLn(1, "Widget B", 1.0, 100.0);
		addLn(2, "Gadget C", 3.0,  50.0);
		addLn(3, "Widget A", 4.5, 100.0);
	}
	return ds;
}

} // namespace

TEST(ReportEzTest, AccountingAndPercentFormatting)
{
	EXPECT_STREQ(ReportEz::FormatAccounting(12345.67).Begin(), "12,345.67");
	EXPECT_STREQ(ReportEz::FormatAccounting(-9876.5).Begin(), "(9,876.50)");
	EXPECT_STREQ(ReportEz::FormatAccounting(-0.0001).Begin(), "0.00");
	EXPECT_TRUE(ReportEz::FormatAccounting(0.0, 2, true).IsEmpty());
	EXPECT_TRUE(ReportEz::FormatAccounting(DOUBLE_NULL, 2, false).IsEmpty());
	EXPECT_TRUE(ReportEz::FormatAccounting(std::numeric_limits<double>::quiet_NaN()).IsEmpty());
	EXPECT_TRUE(ReportEz::FormatAccounting(std::numeric_limits<double>::infinity()).IsEmpty());
	EXPECT_TRUE(ReportEz::FormatAccounting(-0.4, 0, true).IsEmpty());
	EXPECT_STREQ(ReportEz::FormatAccounting(-0.4, 0, false).Begin(), "0");
	EXPECT_STREQ(ReportEz::FormatPercent(12.34, 1).Begin(), "12.3%");
	EXPECT_TRUE(ReportEz::FormatPercent(std::numeric_limits<double>::quiet_NaN(), 1).IsEmpty());
}

TEST(ReportEzTest, MultiPagePaginationAndPdfExport)
{
	ReportEz rpt;
	rpt.LetterPortrait().SetMarginsInInch(0.5, 0.5, 0.5, 0.5);
	int W = rpt.GetPrintAreaSize().cx;
	rpt.SetPageHeader([W](ReportEz::Band& hdr, int pageNo, int pageCount) {
		hdr.AddText().Rect(0, 0, W, 160).Text(Format("Header %d/%d", pageNo, pageCount)).FontHeight(12).Bold();
		hdr.SetHeight(200);
	});
	rpt.SetPageFooter([W](ReportEz::Band& ftr, int pageNo, int pageCount) {
		ftr.AddText().Rect(0, 0, W, 120).Text(Format("Page %d of %d", pageNo, pageCount)).FontHeight(8).AlignCenterRight();
		ftr.SetHeight(140);
	});
	{
		ReportEz::Band rep;
		rep.AddBox().Rect(0, 0, W, 140).Fill(Color(235, 240, 248));
		rep.AddText().Rect(20, 0, W - 20, 140).Text("Col Header").FontHeight(9).Bold();
		rep.SetHeight(160);
		rpt.SetRepeatingHeader(std::move(rep));
	}
	// Add enough bands to span multiple pages
	for(int i = 0; i < 65; ++i) {
		ReportEz::Band& b = rpt.AddBand();
		b.AddText().Rect(20, 0, W - 20, 130).Text(Format("Row %d", i)).FontHeight(9);
		if(i == 64)
			b.AddLine().Horz(20, 135, W - 40).Width(5).Double(true, 16);
		b.SetHeight(160);
	}
	ReportEz::Document doc = rpt.Build();
	EXPECT_GE(doc.GetPageCount(), 2);
	String pdf = doc.ToPdf();
	EXPECT_TRUE(pdf.StartsWith("%PDF-"));
	EXPECT_GT(pdf.GetCount(), 500);

	// Explicit PageBreakBefore forces a page boundary even for short content.
	ReportEz rptBreak;
	rptBreak.LetterPortrait();
	rptBreak.AddBand().SetHeight(120).AddText().Rect(0, 0, 1000, 120).Text("Page 1");
	rptBreak.AddBand().SetHeight(120).PageBreakBefore(true).AddText().Rect(0, 0, 1000, 120).Text("Page 2");
	EXPECT_EQ(rptBreak.Build().GetPageCount(), 2);
}

TEST(ReportEzTest, DataSourceAccessAndSortOrdering)
{
	lz::DataSet ds = BuildSampleInvoiceDataSet();
	ReportDataSource src(ds);

	EXPECT_EQ(src.GetTableCount(), 3);
	EXPECT_STREQ(src.GetValue("invoice", 0, "number").AsString().Begin(), "INV-101");
	EXPECT_STREQ(src.GetValue("invoice", 0, "#2").AsString().Begin(), "INV-101"); // 0-based index ref
	EXPECT_STREQ(src.GetValue("meta", 0, "company").AsString().Begin(), "Acme Holdings Ltd.");

	// ReportValue::CompareForSort strict weak ordering & KeyString case folding
	ReportValue nanV = ReportValue::Number(std::numeric_limits<double>::quiet_NaN());
	ReportValue numV = ReportValue::Number(10.0);
	ReportValue strA = ReportValue::Str("  East ");
	ReportValue strB = ReportValue::Str("east");
	EXPECT_EQ(ReportValue::CompareForSort(nanV, nanV), 0);
	EXPECT_EQ(ReportValue::CompareForSort(nanV, numV), -ReportValue::CompareForSort(numV, nanV));
	EXPECT_NE(ReportValue::CompareForSort(nanV, numV), 0);
	EXPECT_STREQ(strA.KeyString().Begin(), strB.KeyString().Begin());
	EXPECT_EQ(ReportValue::CompareForSort(strA, strB), 0);
}

TEST(ReportEzTest, FormulaValidationEvaluationAndEdgeCases)
{
	lz::DataSet ds = BuildSampleInvoiceDataSet();
	ReportDataSource src(ds);

	String ferr;
	EXPECT_TRUE(ReportFormula::Validate("=2 + 3 * 4 ^ 2", ferr));
	EXPECT_FALSE(ReportFormula::Validate("=SUM([total", ferr));
	EXPECT_FALSE(ferr.IsEmpty());
	EXPECT_FALSE(ReportFormula::Validate("=", ferr));

	FormulaContext ctx;
	ctx.data        = &src;
	ctx.activeTable = "invoice";
	ctx.activeRow   = 0;
	ctx.SetCursor("invoice", 0);
	Vector<int> allInv = { 0, 1, 2 };
	ctx.scopeRows  = &allInv;
	ctx.scopePos   = 1; // up to row index 1 -> 300 + 150 = 450
	ctx.pageNumber = 2;
	ctx.pageCount  = 5;

	auto evalF = [&](const char* expr) {
		ReportFormula f;
		EXPECT_TRUE(f.Parse(expr)) << "Failed to parse: " << expr;
		return f.Eval(ctx);
	};

	EXPECT_NEAR(evalF("=2 + 3 * 4 ^ 2").AsNumber(), 50.0, 1e-6);
	EXPECT_STREQ(evalF("=[meta.company] & \" - \" & [invoice.#2]").AsString().Begin(),
	             "Acme Holdings Ltd. - INV-101");
	EXPECT_STREQ(evalF("=\"Page \" & [@PageNumber] & \" of \" & [@PageCount]").AsString().Begin(),
	             "Page 2 of 5");
	EXPECT_NEAR(evalF("=SUM([total])").AsNumber(), 900.0, 1e-6);
	EXPECT_NEAR(evalF("=SUMIF([total], [region] = \"East\")").AsNumber(), 750.0, 1e-6);
	EXPECT_NEAR(evalF("=COUNTIF([region] = \"East\")").AsNumber(), 2.0, 1e-6);
	EXPECT_NEAR(evalF("=AVG([total])").AsNumber(), 300.0, 1e-6);
	EXPECT_NEAR(evalF("=RUNNING_SUM([total])").AsNumber(), 450.0, 1e-6);
	EXPECT_STREQ(evalF("=IF([total] > 200, \"High\", \"Low\")").AsString().Begin(), "High");
	EXPECT_STREQ(evalF("=FMT_ACCT(-1234.5, 2)").AsString().Begin(), "(1,234.50)");
	EXPECT_STREQ(evalF("=REPT(\"--\", 3) & UPPER(\"ok\")").AsString().Begin(), "------OK");

	// Formula regressions: ROUND negative, unary !, scientific notation, error propagation,
	// short-circuiting, and SUM_ALL across report scope.
	EXPECT_NEAR(evalF("=ROUND(-5, 0)").AsNumber(), -5.0, 1e-9);
	EXPECT_NEAR(evalF("=ROUND(-1.2, 0)").AsNumber(), -1.0, 1e-9);
	EXPECT_NEAR(evalF("=ROUND(-1.5, 0)").AsNumber(), -2.0, 1e-9);
	EXPECT_FALSE(evalF("=!ISBLANK(\"\")").AsBool());
	EXPECT_TRUE(evalF("=!ISBLANK(\"x\")").AsBool());
	EXPECT_NEAR(evalF("=1.5e2 + 2.5e-1").AsNumber(), 150.25, 1e-9);
	EXPECT_TRUE(evalF("=1/0 + 5").IsError());

	ReportValue andShort = evalF("=AND(false, 1/0)");
	EXPECT_FALSE(andShort.IsError());
	EXPECT_FALSE(andShort.AsBool());

	ReportValue orShort = evalF("=OR(true, 1/0)");
	EXPECT_FALSE(orShort.IsError());
	EXPECT_TRUE(orShort.AsBool());

	ReportValue ifShort = evalF("=IF(true, 42, 1/0)");
	EXPECT_FALSE(ifShort.IsError());
	EXPECT_NEAR(ifShort.AsNumber(), 42.0, 1e-9);

	Vector<int> subRows = { 0 };
	ctx.scopeRows = &subRows;
	ctx.allRows   = &allInv;
	EXPECT_NEAR(evalF("=SUM([total])").AsNumber(), 300.0, 1e-6);
	EXPECT_NEAR(evalF("=SUM_ALL([total])").AsNumber(), 900.0, 1e-6);
}

TEST(ReportEzTest, TemplateGroupingMasterDetailJsonAndRender)
{
	lz::DataSet ds = BuildSampleInvoiceDataSet();

	// Color hex round-trip
	Color c = ReportTemplate::ParseColorHex("#3C4B64");
	EXPECT_EQ(c, Color(0x3C, 0x4B, 0x64));
	EXPECT_STREQ(ReportTemplate::FormatColorHex(c).Begin(), "#3C4B64");

	// Banded ReportTemplate with Grouping + Master-Detail Child Band + dynamic wFormula
	ReportTemplate tpl;
	tpl.name         = "Invoices by Region (Master-Detail)";
	tpl.primaryTable = "invoice";
	tpl.pageHeader.height = 200;
	{
		auto& it = tpl.pageHeader.items.Add();
		it.x = 0; it.y = 0; it.w = 4000; it.h = 150;
		it.expression = "=[meta.company] & \" — Invoices\"";
		it.fontSizePt = 13;
		it.bold = true;
	}
	tpl.pageFooter.height = 140;
	{
		auto& it = tpl.pageFooter.items.Add();
		it.x = 0; it.y = 20; it.w = 4000; it.h = 110;
		it.expression = "=\"Page \" & [@PageNumber] & \" of \" & [@PageCount]";
		it.alignH = "right";
		it.fontSizePt = 8;
	}
	{
		auto& grp = tpl.groups.Add();
		grp.name = "Region";
		grp.groupBy = "region";
		grp.header.height = 140;
		auto& gh = grp.header.items.Add();
		gh.x = 0; gh.y = 0; gh.w = 3000; gh.h = 130;
		gh.expression = "=\"Region: \" & [region]";
		gh.bold = true;
		grp.footer.height = 140;
		auto& gf = grp.footer.items.Add();
		gf.x = 2000; gf.y = 0; gf.w = 2000; gf.h = 130;
		gf.expression = "=SUM([total])";
		gf.format = "accounting";
		gf.bold = true;
		gf.alignH = "right";
	}
	tpl.detail.height = 130;
	{
		auto& d1 = tpl.detail.items.Add();
		d1.x = 100; d1.y = 0; d1.w = 1800; d1.h = 120;
		d1.xFormula = "=100";
		d1.wFormula = "=1800";
		d1.expression = "=[number]";
		d1.bold = true;
		auto& d2 = tpl.detail.items.Add();
		d2.x = 2000; d2.y = 0; d2.w = 2000; d2.h = 120;
		d2.expression = "=[total]";
		d2.format = "accounting";
		d2.alignH = "right";
	}
	{
		auto& ch = tpl.childDetails.Add();
		ch.name = "Lines";
		ch.parentKey = "id";
		ch.childTable = "inv_line";
		ch.childKey = "invoice_id";
		ch.detail.height = 115;
		auto& c1 = ch.detail.items.Add();
		c1.x = 300; c1.y = 0; c1.w = 1800; c1.h = 110;
		c1.expression = "=[invoice.number] & \": \" & [item]";
		auto& c2 = ch.detail.items.Add();
		c2.x = 2200; c2.y = 0; c2.w = 1800; c2.h = 110;
		c2.expression = "=[qty] * [price]";
		c2.format = "accounting";
		c2.alignH = "right";
		ch.footer.height = 120;
		auto& cf = ch.footer.items.Add();
		cf.x = 2200; cf.y = 0; cf.w = 1800; cf.h = 110;
		cf.expression = "=SUM([qty] * [price])";
		cf.format = "accounting";
		cf.bold = true;
		cf.alignH = "right";
	}
	tpl.reportFooter.height = 160;
	{
		auto& rf = tpl.reportFooter.items.Add();
		rf.x = 2000; rf.y = 10; rf.w = 2000; rf.h = 130;
		rf.expression = "=SUM([total])";
		rf.format = "accounting";
		rf.bold = true;
		rf.alignH = "right";
	}

	String json = tpl.ToJson(true);
	ReportTemplate parsed;
	ASSERT_TRUE(parsed.FromJson(json));
	EXPECT_EQ(parsed.groups.GetCount(), 1);
	EXPECT_EQ(parsed.childDetails.GetCount(), 1);
	EXPECT_STREQ(parsed.detail.items[0].wFormula.Begin(), "=1800");

	// Atomic FromJson failure: invalid JSON must leave existing template untouched
	String perr;
	EXPECT_FALSE(parsed.FromJson("{ not valid json", &perr));
	EXPECT_FALSE(perr.IsEmpty());
	EXPECT_STREQ(parsed.name.Begin(), "Invoices by Region (Master-Detail)");
	EXPECT_EQ(parsed.groups.GetCount(), 1);

	String rerr;
	ReportEz::Document mdoc = ReportEngine::Render(parsed, ds, &rerr);
	EXPECT_TRUE(rerr.IsEmpty());
	EXPECT_GE(mdoc.GetPageCount(), 1);
	String mpdf = mdoc.ToPdf();
	EXPECT_TRUE(mpdf.StartsWith("%PDF-"));
	EXPECT_GT(mpdf.GetCount(), 500);

	// Auto-generated schema template renders cleanly without AcctEz coupling
	ReportDataSource src(ds);
	ReportTemplate autoTpl = ReportTemplate::CreateDefaultFromSchema("Invoice Summary", src, "invoice");
	EXPECT_STREQ(autoTpl.primaryTable.Begin(), "invoice");
	EXPECT_FALSE(autoTpl.ToJson(false).Find("AcctEz") >= 0);
	String aerr;
	ReportEz::Document adoc = ReportEngine::Render(autoTpl, src, &aerr);
	EXPECT_TRUE(aerr.IsEmpty());
	EXPECT_GE(adoc.GetPageCount(), 1);
	EXPECT_TRUE(adoc.ToPdf().StartsWith("%PDF-"));
}
