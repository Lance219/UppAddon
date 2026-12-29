#include <CtrlLib/CtrlLib.h>
#include <CtrlCoreExt/Barcode/Barcode.h>
#include <CtrlCoreExt/Barcode/QtfBarcode.h>

using namespace Upp;
using namespace lz;

#define LAYOUTFILE <BarcodeTest/BarcodeTest.lay>
#include <CtrlCore/lay.h>

struct MyApp : WithBarcodeTestLayout<TopWindow> {
	MyApp()
	{
		CtrlLayout(*this, "Barcode Test");
		input.WhenAction = [this] { Updated(); };
		print.SetImage(CtrlImg::print());
		print.WhenPush = [this] { Print(); };
		top <<= 2;
		left <<= 2;
	}

	void Paint(Draw& w) override;
	void Print();

	void Updated()
	{
		Refresh();
		String text = AsString(~input);
		Code128 c(text.Begin());
		EAN ean(text.Begin());
		ITF itf(text.Begin());
		PDF417 pdf(text.Begin());
		richview.SetQTF(
			String("[ ").Cat()
				<< c.DisplayText("Hi, U++ user!").Color(Red()).BarHeight(36)
				<< "&&"
				<< ean.Type(EAN::EAN8UPCAEAN13).DisplayText("Best Seller")
				<< "&&"
				<< itf.WideBarWidth(3)
				<< "&&"
				<< pdf.FixedAspectRatio(3, 2));
	}
};

GUI_APP_MAIN
{
	MyApp a;
	a.Sizeable().MaximizeBox().MinimizeBox();
	a.Maximize();
	a.Run();
}

void MyApp::Paint(Draw& w)
{
	w.DrawRect(GetSize(), SColorFace());

	String text = ~input;
	if(!text.IsEmpty()) {
		Code128 c(text.Begin());
		c.Color(Black()).BarRatio(36).Font(StdFont().Height(13).Bold());

		Rect r(c.GetSize() * 2);
		r += Point(5, 50);

		w.DrawRect(r, LtGreen());
		w.DrawDrawing(r, c);
		{
			int h = GetTextSize("H", StdFont()).cy;
			w.DrawText(r.right + 5, r.top + r.GetHeight() / 2 - h, "Code128 drawn");
			w.DrawText(r.right + 5, r.top + r.GetHeight() / 2, "to 2 times ");
			w.DrawText(r.right + 5, r.top + r.GetHeight() / 2 + h, "regular size");
		}

		EAN ean(text.Begin());
		ean.Type(EAN::EAN8UPCAEAN13).DisplayText("The Product's Name goes Here").BarRatio(25);
		if(!ean.IsEmpty()) {
			Size sz = ean.GetSize() * 2;
			w.DrawRect(Rect(sz) + Point(5, 170), LtGreen());
			w.DrawDrawing(Rect(sz) + Point(5, 170), ean);
			w.DrawText(sz.cx + 10, sz.cy / 2 + 170, "EAN drawn to 2 times unit width");
		}

		ITF itf(text.Begin());
		itf.WideBarWidth(3);
		if(!itf.IsEmpty()) {
			Size sz = itf.GetSize() * 2;
			w.DrawRect(Rect(sz) + Point(5, 300), LtGreen());
			w.DrawDrawing(Rect(sz) + Point(5, 300), itf);
			w.DrawText(sz.cx + 10, sz.cy / 2 + 300, "ITF drawn to 2 times unit width");
		}

		PDF417 pdf(text.Begin());
		pdf.FixedColumnCount(2)
			.ErrorCorrectionLevel(0)
			.Truncated()
			.BarHeight(5)
			.DisplayText(text)
			.NoQuietZone();
		w.DrawRect(Rect(pdf.GetSize() * 2) + Point(5, 520), White());
		w.DrawDrawing(Rect(pdf.GetSize() * 2) + Point(5, 520), pdf);
	}
}

void MyApp::Print()
{
	String text = ~input;
	if(text.IsEmpty())
		return;

	int l = ~left;
	if(IsNull(l)) {
		l = 2;
		left <<= 2;
	}
	int t = ~top;
	if(IsNull(t)) {
		t = 2;
		top <<= 2;
	}

	PrinterJob prn;
	if(!prn.Execute())
		return;

	Drawing draw = ITF(text.Begin()).WideBarWidth(3);
	Draw& w = prn;
	w.StartPage();
	w.DrawDrawing(int(l * 600 / 25.4), int(t * 600 / 25.4),
	              draw.GetSize().cx * 600 / 72, draw.GetSize().cy * 600 / 72, draw);

	draw = EAN(text.Begin()).DisplayText("Product X");
	w.DrawDrawing(int(l * 600 / 25.4), int(t * 600 / 25.4) + 700,
	              draw.GetSize().cx * 600 / 72, draw.GetSize().cy * 600 / 72, draw);
	w.EndPage();
}
