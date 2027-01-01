#include <CtrlLib/CtrlLib.h>
#include <CtrlLibExt/CtrlLibExt.h>

using namespace Upp;
using namespace lz;

#define LAYOUTFILE <GridEzExample/main.lay>
#include <CtrlCore/lay.h>
// problem
// tab.Add(apple.SizePos());
// run normally in Debug, but will crash with stack overflow
// in release mode.
///
// put SizePos() at the end is fine;
// Directly add to TopWindow is fine.
//
struct MyApp :  WithMainLayout<TopWindow>
{
	MyApp(){
		CtrlLayout(*this,t_("GridEz Example"));

		CtrlLayout(ctrl);
		CtrlLayout(coord);
		CtrlLayout(layout);
		tab.Add(accounts, t_("Tree grid"));
		tab.Add(sortable, t_("Sortable Table"));
		tab.Add(fs,t_("Apple Income Statement"));
		tab.Add(ctrl,"Ctrls Layout");
		tab.Add(coord, t_("Coordinate Translation"));
		tab.Add(layout, t_("More Controls"));
		accounts.SizePos();
		sortable.SizePos();
		fs.SizePos();
		ctrl.SizePos();
		layout.SizePos();
		coord.SizePos();

		InitAccounts();
		InitSortableTab();
		AppleFS();
		InitCtrlTab();
		InitLayoutTab();
		
		coord.ez.DefaultColWidth(100).DefaultRowHeight(40);
		for(int c=0; c<30; ++c)
			coord.ez.AddColumn();
		for(int r=0; r<5000; ++r)
		{
			auto& row=coord.ez.AddRow(nullptr);
			for(int c=0; c<30; ++c)
				row.At(c)=String().Cat()<<r<<','<<c;
		}
		coord.ez.SetFixedTopRowCount(3);
		coord.ez.SetFixedBottomRowCount(2);
		coord.ez.SetFixedLeftColCount(2);
		coord.ez.SetFixedRightColCount(3);
		coord.ez.WhenMouseMove << [this](Point p, dword){
			String s;
			GridEz::CellPoint cp=coord.ez.GridToCell(p);
			s << "Mouse at point " << p.ToString()<<
				"; row=" << cp.row << ", col=" << cp.col
				<<"; Mouse coordinate inside the cell is "
				<<cp.point.ToString();
			coord.prompt1.SetLabel(s);
		};
	}
	
	bool PaintCell(CellPainter& info);
	
	void InitAccounts();
	void InitSortableTab();
	void AppleFS();
	void InitCtrlTab();
	void InitLayoutTab();
	
public:
	EditString edit;
	GridEz accounts;
	GridEz sortable;
	GridEz fs;
	WithGridEzLayout<Ctrl> ctrl;
	WithCoordinateTranslationLayout<Ctrl> coord;
	WithCtrlLayout<Ctrl> layout;
};


GUI_APP_MAIN
{
	Ctrl::SkinChangeSensitive(true);
	
	MyApp p;
	DUMP(sizeof(GridEz::JoinedCellManager));
	DUMP(sizeof(Upp::Ctrl));
	DUMP(sizeof(Upp::ScrollBar));
	DUMP(sizeof(CellFormat));
	DUMP(sizeof(GridEz::CAManager));
	DUMP(sizeof(GridEz));
	DUMP(sizeof(Image));
	DUMP(sizeof(GridEz::CachedData));
	
	p.Sizeable().MinimizeBox().MaximizeBox().Maximize();
	p.Run();
}

static String Format(double number, unsigned decimal, const char * zeroAs="");

void MyApp::InitAccounts()
{
	auto& g = accounts;
	g.TreeColumn().Sorting().FitColumns().NoBorders().DefaultRowHeight(DPI(34))
		.Font(StdFont().Height(DPI(16))).PaddingLeft(DPI(8)).PaddingRight(DPI(18));
	g.AddColumn(DPI(340)).ScaleWeight(52);
	for(int i = 0; i < 3; ++i)
		g.AddColumn(DPI(140)).HorzAlign(ALIGN_RIGHT).ScaleWeight(16);

	g.AddHeightedRow(DPI(42), "Account (USD)"_z, "Jan 2026"_z, "Feb 2026"_z, "Mar 2026"_z);
	g.SetFixedTopRowCount(1);
	g.AddRow("Revenue"_z, "120,000"_z, "135,000"_z, "150,000"_z);
	g.AddRow("Subscriptions"_z, "96,000"_z, "108,000"_z, "123,000"_z).Level(1);
	g.AddRow("Services"_z, "24,000"_z, "27,000"_z, "27,000"_z).Level(1);
	g.AddRow("Operating expenses"_z, "82,500"_z, "89,000"_z, "95,000"_z);
	g.AddRow("Payroll"_z, "60,000"_z, "64,000"_z, "68,000"_z).Level(1);
	g.AddRow("Salaries"_z, "50,000"_z, "53,000"_z, "56,000"_z).Level(2);
	g.AddRow("Benefits"_z, "10,000"_z, "11,000"_z, "12,000"_z).Level(2);
	g.AddRow("Facilities"_z, "12,500"_z, "13,000"_z, "13,000"_z).Level(1);
	g.AddRow("Rent"_z, "10,000"_z, "10,000"_z, "10,000"_z).Level(2);
	g.AddRow("Utilities"_z, "2,500"_z, "3,000"_z, "3,000"_z).Level(2);
	g.AddRow("Marketing"_z, "10,000"_z, "12,000"_z, "14,000"_z).Level(1);
	g.AddHeightedRow(DPI(42), "Operating profit"_z, "37,500"_z, "46,000"_z, "55,000"_z);
	g.SetFixedBottomRowCount(1);

	g.WhenPaintingCell << [&g](CellPainter& cell) {
		if(g.IsFixedRow(cell.row))
			cell.Bold(tribool::Yes).PaddingLeft(DPI(18));
		else if(g.HasChildren(cell.row)) {
			cell.Bold(tribool::Yes);
			if(g[cell.row].Level() == 0 && !g.IsCurRow(cell.row))
				cell.Paper(Blend(SColorPaper(), SColorHighlight(), 24));
		}
		return false;
	};
}

void MyApp::InitSortableTab()
{
	struct StatusConvert : Upp::Convert {
		Value Format(const Value& q) const override
		{
			switch(int(q)) {
			case 1:  return "Pending";
			case 2:  return "Approved";
			case 3:  return "Closed";
			default: return "Unknown";
			}
		}
	};
	static StatusConvert status_conv;

	auto& g = sortable;
	g.Sorting().AllowMultipleRowSelection().FitColumns()
		.DefaultRowHeight(DPI(28)).PaddingLeft(DPI(6)).PaddingRight(DPI(8));
	g.AddColumn("Dept", DPI(120)).ScaleWeight(2);
	g.AddColumn("Owner", DPI(130)).ScaleWeight(2);
	g.AddColumn("Amount", DPI(110)).HorzAlign(ALIGN_RIGHT).ScaleWeight(2);
	g.AddColumn("Date", DPI(120)).ScaleWeight(2);
	g.AddColumn("Status", DPI(110)).SetConvert(status_conv).ScaleWeight(2);
	g.AddColumn("Note", DPI(160)).NoSorting().ScaleWeight(3);

	g.AddRow("Sales",       "Bob",   420.50, Date(2026, 3, 15), 2, "Q1 renewal");
	g.AddRow("Engineering", "Alice", 980.00, Date(2026, 1, 22), 1, "Build servers");
	g.AddRow("Sales",       "Carol", 150.25, Date(2026, 2, 10), 3, "Travel");
	g.AddRow("Engineering", "Dave",  640.00, Date(2026, 3,  5), 2, "Monitoring");
	g.AddRow("Sales",       "Alice", 710.75, Date(2026, 1, 30), 1, "Trade show");
	g.AddRow("Finance",     "Eve",   310.00, Date(2026, 2, 28), 3, "Audit prep");
	g.AddRow("Engineering", "Bob",   420.50, Date(2026, 2, 14), 2, "Licenses");
	g.AddRow("Finance",     "Alice", 530.00, Date(2026, 3,  1), 1, "Tax filing");
	g.AddRow("Total",       "",     4162.00, Value(Null),       Value(Null), "Pinned summary")
		.GetRowFormat().Bold(tribool::Yes);
	g.SetFixedBottomRowCount(1);
}

void MyApp::AppleFS()
{
		fs.Font(StdFont().Height(22))
			.DefaultColWidthFromFont().DefaultRowHeightFromFont()
			.NoBorders();
		
		fs.FitColumns();
		fs.AddColumn(600/* width */,0 /* field no */).PaddingRight(20).ScaleWeight(10); // item description
		fs.AddColumn(20); // gap of 20 pixels wide
		fs.AddColumn(150,1).HorzAlign(ALIGN_RIGHT).PaddingRight(20).ScaleWeight(7); // 3months ends march 26 ,2016
		fs.AddColumn(20); // gap
		fs.AddColumn(150,2).HorzAlign(ALIGN_RIGHT).PaddingRight(20).ScaleWeight(7); // 3months ends march 28 ,2015
		fs.AddColumn(20); // separator
		fs.AddColumn(150,3).HorzAlign(ALIGN_RIGHT).PaddingRight(20).ScaleWeight(7); // 6 months ends march 26 ,2016
		fs.AddColumn(20);
		fs.AddColumn(150,4).HorzAlign(ALIGN_RIGHT).ScaleWeight(7); // 6 months ends march 28 ,2015

		//fs.SetFixedLeftColCount(1);
		
		fs.AddHeightedRow(200,"Apple Inc"_z).HorzAlign(ALIGN_CENTER).VertAlign(ALIGN_BOTTOM);
		fs.AddRow("UNAUDITED CONDENSED STATEMENTS OF OPERATIONS"_z)
				.HorzAlign(ALIGN_CENTER).Bold(tribool::Yes);
		fs.AddHeightedRow(80,"(In millions, except number of shares which are reflected in "
			"thousands and per share amounts)"_z).HorzAlign(ALIGN_CENTER);
		fs.JoinCells(0,0,9,1);
		fs.JoinCells(0,1,9,1);
		fs.JoinCells(0,2,9,1);
		fs.AddHeightedRow(80,nullptr,nullptr,"Three Months ended"_z,nullptr,nullptr,nullptr,
		    "Three Months ended"_z).HorzAlign(ALIGN_CENTER)
		    .VertAlign(ALIGN_BOTTOM).Bold(tribool::Yes);
		fs.JoinCells(2,3,3,1).JoinCells(6,3,3,1);
		fs.AddRow(nullptr,nullptr,"March 26,"_z,nullptr,"March 28,"_z,
			nullptr,"March 26,"_z,nullptr,"March 28,"_z)
			.HorzAlign(ALIGN_CENTER).VertAlign(ALIGN_BOTTOM).Bold(tribool::Yes);
		fs.AddRow(nullptr,nullptr,"2016"_z,nullptr,"2015"_z,
			nullptr,"2016"_z,nullptr,"2015"_z)
			.HorzAlign(ALIGN_CENTER).VertAlign(ALIGN_BOTTOM).Bold(tribool::Yes);
			
		fs.SetFixedTopRowCount(fs.GetRowCount());
		fs.AddExternalRow(0,60).VertAlign(ALIGN_BOTTOM);
		fs.AddExternalRow(1);
		fs.AddExternalRow(2);
		fs.AddRow("Operating expenses:"_z);
		for(int i=3; i<11; ++i)
			fs.AddExternalRow(i);
		fs.AddRow("Earnings per share:"_z/*,60*/);
		fs.AddExternalRow(11);
		fs.AddExternalRow(12);
		fs.AddRow("Earnings used in computing earnings per share:"_z);
		fs.AddExternalRow(13);
		fs.AddExternalRow(14);
		fs.AddRow("Cash dividends declared per share"_z);
		fs.AddRow(" Includes share-based compensation expense as follows:"_z);
		fs.AddExternalRow(15);
		fs.AddExternalRow(16);
		fs.AddExternalRow(17);
		
		fs.WhenPaintingCell << [this](CellPainter& info){ return PaintCell(info); };
}


bool MyApp::PaintCell(CellPainter& info)
{
	if(info.row==3 || info.row==5 || info.row==7 || info.row==8 ||
		info.row==11 || info.row==12 || info.row==14 || info.row==16
	)
	{
		if(info.datacol>0 )
			info.BorderBottom(BORDER_SINGLE);
	}else if(info.row==17 && info.datacol>0)
		info.BorderBottom(BORDER_DOUBLE);
	
	if(info.RequestingData())
	{
		// faking the situation where data is retrieved from
		// a database
		struct row{ const char * item; double data[4];};
		static row data[]={
			{"Net sales", 50557,58010,12642,132609},
			{"Cost of sales",30636,34354,76085,79212},
			{"\tGross margin",19921,23656,50344,53397},
			{" Research and development",2511,1918,4915,3813},
			{" Selling, general and administrative", 3423,3460,7271,7060},
			{"\t Total operation expenses",5934,5378,12186,10873},
			{"Operating income",13987,18278,38158,42524},
			{"Other income(expense), net", 155, 286, 557, 456},
			{"Income before provision for income taxes", 14142, 18564, 38715, 42980},
			{"Provision for income taxes", 3626, 4995, 9838, 11387},
			{"Net income",10516,13569,28877,31593},
			{"  Basic",1.91,2.34,5.22,5.43},
			{"  Diluted",1.90,2.33,5.19,5.39},
			{"  Basic", 5514381, 5793799, 5536656, 5818441},
			{"  Diluted", 5540886, 5834858, 5567506, 5858330},
			{"Cash dividends delcared per share", 0.52, 0.47, 1.04, 0.94},
			{"  Cost of sales", 191, 142, 395,282},
			{"  Research and development", 468, 384, 934, 758},
			{"  Selling, general and administrative", 389, 401, 797, 775}
		};
		if(info.datacol==0)
			info.text<<data[info.datarow].item;
		else{
			double d=data[info.datarow].data[info.datacol-1];
			info.text<<Format(d, d == double(int(d)) ? 0 : 2 );
		}
	}
	return false;
}

static String Format(double number, unsigned decimal, const char * zeroAs)
{
	unsigned long long ipart,fract,mult=1ULL;
	String s;
	char buff[20];
	bool sign = number < 0;

	if(IsNull(number))
		number = 0.;

	if(number < -1e10 || number > 1e10)
		return String("ERROR");

	if(sign)
		number = -number;

	double f=.5;

	for(unsigned i=0; i<decimal; i++){
		mult*=10;
		f/=10.;
	}
	number+=f;
	ipart=(unsigned long long)number;
	fract=(unsigned long long)((number-ipart)*mult);
	if(ipart == 0uLL && fract == 0uLL && zeroAs != nullptr)
		return s << zeroAs;

	if(decimal > 0)
		s << fract;
	
	if((unsigned)s.GetLength() < decimal)
		s = String('0', decimal - s.GetLength()).Cat() << s;

	if(decimal > 0)
		s = '.' + s;
	if(ipart == 0)
		s = "0" + s;
	while(ipart)
	{
		int j = static_cast<int>(ipart % 1000);
		ipart /= 1000;
		if(ipart)
		{
			std::snprintf(buff, sizeof(buff), ",%03d", j);
		}else{
			std::snprintf(buff, sizeof(buff), "%d", j);
		}
		s = buff + s;
	}
	if(sign)
		s.Insert(0,'-');
	return s;
}

void MyApp::InitCtrlTab()
{
	GridEz& g=ctrl.fs;
	
	g.Font(StdFont().Height(22))
			.DefaultColWidthFromFont().DefaultRowHeightFromFont()
			.NoBorders()
			.NoFitColumns()
			.HighlightCurRow(false);
		
	g.AddColumn(200);
	g.AddColumn(200);
	g.AddColumn(200);
	g.AddColumn(200);
	g.AddRow(); // an empty row
	g.AddRow("Hello"_z, &edit, "World"_z,nullptr);// row 1
	GridEz::Row& s=g.AddRow("Name"_z,nullptr,"Age"_z); // row 2
	s.At(1).Create<EditInt>().SetFrame(NullFrame()).SetData(156);
	s.At(3).Create<EditDouble>().SetData(100.35);
	GridEz::Row& t=g.AddHeightedRow(200); // row 3
	Clock& clock=t.At(1).Create<Clock>();
	g.SetFixedLeftColCount(1);
	g.JoinCells(1,3,3,1);
	SetTimeCallback(-1000,[&clock]{clock.Reset();},1);
}

static void fillfonts(DropList& face)
{
	struct DisplayFace : public Display {
		void Paint(Draw& w, const Rect& r, const Value& q, Color ink, Color paper, dword) const override {
			int ii = q;
			Font fnt = StdFont();
			if(!(Font::GetFaceInfo(ii) & Font::SPECIAL))
				fnt.Face(ii);
			w.DrawRect(r, paper);
			w.DrawText(r.left, r.top + (r.Height() - fnt.Info().GetHeight()) / 2,
			           Font::GetFaceName((int)q), fnt, ink);
		}
	};
	face.Add(Font::ARIAL);
	face.Add(Font::ROMAN);
	face.Add(Font::COURIER);
	for(int i = Font::COURIER + 1; i < Font::GetFaceCount(); i++)
		if(Font::GetFaceInfo(i) & Font::SCALEABLE)
			face.Add(i);
	face.SetDisplay(Single<DisplayFace>());
}

static void fillsizes(DropList& h)
{
	for(int i = 6; i < 64; i++)
		h.Add(i);
}

void MyApp::InitLayoutTab()
{
	auto& g = layout.grid;

	g.FontHeight(22)
			.DefaultColWidthFromFont().DefaultRowHeightFromFont()
			.NoBorders()
			.PaddingTop(2).PaddingRight(5)
			.FitColumns()
			.HighlightCurRow(false);
//			.FitRows()
			
			;//.NoFitColumns();
	g.AddColumn(50).HorzAlign(ALIGN_CENTER).ScaleWeight(10);
	g.AddColumn(200).ScaleWeight(40);
	g.AddColumn(70).ScaleWeight(10);
	g.AddColumn(50).ScaleWeight(10);
	g.AddColumn(50).ScaleWeight(10);
	for(int i=0; i<6; ++i)
	{
		static const char * prompts[]={"Normal", "V.split", "Small", "Special",
			"Console", ".t file"};
		auto& r = g.AddRow(lz::StrLiteral(prompts[i]));
		fillfonts(r.At(1).Create<DropList>());
		fillsizes(r.At(2).Create<DropList>());
		r.At(3).Create<Option>().SetLabel(t_("Bold"));
		r.At(4).Create<Option>().SetLabel(t_("Italic"));
	}
}
