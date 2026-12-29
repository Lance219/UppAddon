
#include "Test1.h"


TEST(CellFormatTest, Basic)
{
	using namespace lz;

	CellFormat c(nullptr);
	EXPECT_TRUE(c.NoPropertiesSet());
	EXPECT_TRUE(c.NoFontPropertiesSet());
	EXPECT_TRUE(IsNull(c.Paper()));
	EXPECT_TRUE(IsNull(c.Ink()));
	EXPECT_TRUE(IsNull(c.BorderColor()));
	EXPECT_TRUE(IsNull(c.PaddingLeft()));
	EXPECT_TRUE(IsNull(c.PaddingRight()));
	EXPECT_TRUE(IsNull(c.PaddingTop()));
	EXPECT_TRUE(IsNull(c.PaddingBottom()));
	EXPECT_TRUE(IsNull(c.FontHeight()));
	EXPECT_TRUE(IsNull(c.FontWidth()));

	EXPECT_EQ(c.BorderLeft(), BORDER_NULL);
	EXPECT_EQ(c.BorderRight(), BORDER_NULL);
	EXPECT_EQ(c.BorderTop(), BORDER_NULL);
	EXPECT_EQ(c.BorderBottom(), BORDER_NULL);

	EXPECT_EQ(c.HorzAlign(), ALIGN_NULL);
	EXPECT_EQ(c.VertAlign(), ALIGN_NULL);

	EXPECT_TRUE(IsNull(c.FaceName()));
	EXPECT_EQ(c.Underline(), tribool::Null);
	EXPECT_TRUE(IsNull(c.FontHeight()));
	EXPECT_TRUE(IsNull(c.FontWidth()));
	EXPECT_EQ(c.Italic(), tribool::Null);
	EXPECT_EQ(c.Strikeout(), tribool::Null);

	// set face
	c.FaceName("serif");

	EXPECT_FALSE(IsNull(c.FaceName()));
	//DUMP(c.FaceName());
	//EXPECT_EQ(c.FaceName(), "serif");
	EXPECT_EQ(c.Underline(), tribool::Null);
	EXPECT_TRUE(IsNull(c.FontHeight()));
	EXPECT_TRUE(IsNull(c.FontWidth()));
	EXPECT_EQ(c.Italic(), tribool::Null);
	EXPECT_EQ(c.Strikeout(), tribool::Null);

	c.ClearFont();
	EXPECT_TRUE(IsNull(c.Paper()));
	EXPECT_TRUE(IsNull(c.Ink()));
	EXPECT_TRUE(IsNull(c.BorderColor()));
	EXPECT_TRUE(IsNull(c.PaddingLeft()));
	EXPECT_TRUE(IsNull(c.PaddingRight()));
	EXPECT_TRUE(IsNull(c.PaddingTop()));
	EXPECT_TRUE(IsNull(c.PaddingBottom()));
	EXPECT_TRUE(IsNull(c.FontHeight()));
	EXPECT_TRUE(IsNull(c.FontWidth()));

	EXPECT_EQ(c.BorderLeft(), BORDER_NULL);
	EXPECT_EQ(c.BorderRight(), BORDER_NULL);
	EXPECT_EQ(c.BorderTop(), BORDER_NULL);
	EXPECT_EQ(c.BorderBottom(), BORDER_NULL);

	EXPECT_EQ(c.HorzAlign(), ALIGN_NULL);
	EXPECT_EQ(c.VertAlign(), ALIGN_NULL);

	EXPECT_EQ(c.Underline(), tribool::Null);
	EXPECT_TRUE(IsNull(c.FontHeight()));
	EXPECT_TRUE(IsNull(c.FontWidth()));
	EXPECT_EQ(c.Italic(), tribool::Null);
	EXPECT_EQ(c.Strikeout(), tribool::Null);

	c.ClearFont();
	c.Strikeout(tribool::Yes);
	EXPECT_TRUE(IsNull(c.FaceName()));
	EXPECT_EQ(c.Underline(), tribool::Null);
	EXPECT_EQ(c.Bold(), tribool::Null);
	EXPECT_TRUE(IsNull(c.FontHeight()));
	EXPECT_TRUE(IsNull(c.FontWidth()));
	EXPECT_EQ(c.Italic(), tribool::Null);
	EXPECT_EQ(c.Strikeout(), tribool::True);

	c.ClearFont();
	c.FontHeight(32);
	EXPECT_TRUE(IsNull(c.FaceName()));
	EXPECT_EQ(c.Underline(), tribool::Null);
	EXPECT_EQ(c.Bold(), tribool::Null);
	EXPECT_EQ(c.FontHeight(), 32);
	EXPECT_TRUE(IsNull(c.FontWidth()));
	EXPECT_EQ(c.Italic(), tribool::Null);
	EXPECT_EQ(c.Strikeout(), tribool::Null);

	c.ClearFont();
	c.FontWidth(25);
	EXPECT_TRUE(IsNull(c.FaceName()));
	EXPECT_EQ(c.Underline(), tribool::Null);
	EXPECT_EQ(c.Bold(), tribool::Null);
	EXPECT_EQ(c.FontWidth(), 25);
	EXPECT_TRUE(IsNull(c.FontHeight()));
	EXPECT_EQ(c.Italic(), tribool::Null);
	EXPECT_EQ(c.Strikeout(), tribool::Null);

	c.ClearFont();
	c.Italic(tribool::True);
	EXPECT_TRUE(IsNull(c.FaceName()));
	EXPECT_EQ(c.Underline(), tribool::Null);
	EXPECT_EQ(c.Bold(), tribool::Null);
	EXPECT_TRUE(IsNull(c.FontWidth()));
	EXPECT_TRUE(IsNull(c.FontHeight()));
	EXPECT_EQ(c.Italic(), tribool::True);
	EXPECT_EQ(c.Strikeout(), tribool::Null);

	c.ClearFont();
	c.Bold(tribool::True);
	EXPECT_TRUE(IsNull(c.FaceName()));
	EXPECT_EQ(c.Underline(), tribool::Null);
	EXPECT_EQ(c.Bold(), tribool::Yes);
	EXPECT_TRUE(IsNull(c.FontWidth()));
	EXPECT_TRUE(IsNull(c.FontHeight()));
	EXPECT_EQ(c.Italic(), tribool::Null);
	EXPECT_EQ(c.Strikeout(), tribool::Null);

	c = c.DefaultCellFormat();
	EXPECT_FALSE(IsNull(c.Paper()));
	EXPECT_FALSE(IsNull(c.Ink()));
	EXPECT_FALSE(IsNull(c.BorderColor()));
	EXPECT_FALSE(IsNull(c.PaddingLeft()));
	EXPECT_FALSE(IsNull(c.PaddingRight()));
	EXPECT_FALSE(IsNull(c.PaddingTop()));
	EXPECT_FALSE(IsNull(c.PaddingBottom()));
	EXPECT_FALSE(c.BorderLeft() == BORDER_NULL);
	EXPECT_FALSE(c.BorderRight() == BORDER_NULL);
	EXPECT_FALSE(c.BorderTop() == BORDER_NULL);
	EXPECT_FALSE(c.BorderBottom() == BORDER_NULL);
	EXPECT_FALSE(c.HorzAlign() == ALIGN_NULL);
	EXPECT_FALSE(c.VertAlign() == ALIGN_NULL);
	EXPECT_TRUE(c.AllFontPropertiesSet());
	EXPECT_TRUE(c.AllPropertiesSet());
}

TEST(CellFormatTest, Compose)
{
	using namespace lz;
	CellFormat c(nullptr), col(nullptr), row(nullptr), grid;

	grid.DefaultCellFormat();
	c.Compose(row, col, grid);
	
	EXPECT_TRUE(c == c.DefaultCellFormat());

	col.FaceName("monospace");
	col.FontHeight(300);
	col.FontWidth(75);
	col.Bold(tribool::True);
	col.Italic(tribool::True);
	col.Underline(tribool::True);
	col.Strikeout(tribool::True);
	col.Paper(Upp::Red());
	col.Ink(Upp::Blue());
	col.BorderColor(Upp::Green());
	col.Border(BORDER_DOUBLE);
	col.Padding(50);
	col.Margin(20);
	col.HorzAlign(ALIGN_CENTER).VertAlign(ALIGN_BOTTOM);
	c.Compose(row, col, grid);

	EXPECT_TRUE(c == col);

	row.FaceName("serif");
	row.FontHeight(200);
	row.FontWidth(175);
	row.Bold(tribool::False);
	row.Italic(tribool::False);
	row.Underline(tribool::False);
	row.Strikeout(tribool::False);
	row.Paper(Upp::White());
	row.Ink(Upp::Green());
	row.BorderColor(Upp::Red());
	row.Border(BORDER_SINGLE);
	row.Padding(150);
	row.Margin(75);
	row.HorzAlign(ALIGN_RIGHT).VertAlign(ALIGN_CENTER);
	c.Compose(row, col, grid);
	EXPECT_TRUE(c == row);

	
//	row.FontHeight(20);
//	LOG("Font Name Serif");
//	LOG("SET Font Height to 20");
//	DUMP(row.FontHeight());
//	DUMP(row.FontWidth());
//	row.FontHeight(30);
//	LOG("SET Font Height to 30");
//	DUMP(row.FontHeight());
//	DUMP(row.FontWidth());
//	row.FontWidth(25);
//	LOG("SET Font Width to 25");
//	DUMP(row.FontHeight());
//	DUMP(row.FontWidth());
//	row.FontWidth(50);
//	LOG("SET Font Width to 50");
//	DUMP(row.FontHeight());
//	DUMP(row.FontWidth());
//	
//	row.FaceName("monospace");
//	LOG("");
//	LOG("Font name: monospace");
//	LOG("SET Font Height to 20");
//	row.FontHeight(20);
//	DUMP(row.FontHeight());
//	DUMP(row.FontWidth());
//	row.FontHeight(30);
//	LOG("SET Font Height to 30");
//	DUMP(row.FontHeight());
//	DUMP(row.FontWidth());
//	row.FontWidth(25);
//	LOG("SET Font Width to 25");
//	DUMP(row.FontHeight());
//	DUMP(row.FontWidth());
//	row.FontWidth(50);
//	LOG("SET Font Width to 50");
//	DUMP(row.FontHeight());
//	DUMP(row.FontWidth());
//	
//	LOG("");
//	LOG("Font Name: sansserif");
//	row.FaceName("sansserif");
//	LOG("SET Font Height to 20");
//	row.FontHeight(20);
//	DUMP(row.FontHeight());
//	DUMP(row.FontWidth());
//	row.FontHeight(30);
//	LOG("SET Font Height to 30");
//	DUMP(row.FontHeight());
//	DUMP(row.FontWidth());
//	row.FontWidth(25);
//	LOG("SET Font Width to 25");
//	DUMP(row.FontHeight());
//	DUMP(row.FontWidth());
//	row.FontWidth(50);
//	LOG("SET Font Width to 50");
//	DUMP(row.FontHeight());
//	DUMP(row.FontWidth());
}

TEST(JoinedCellManagerTest, Add)
{
	using namespace lz;
	GridEz::JoinedCellManager m;
	m.Add(0,0,5,5);
	EXPECT_EQ(m.GetCount(), 1);
	m.Add(1,1,5,5);
	EXPECT_EQ(m.GetCount(), 1);
	m.Add(1,5,3,7);
	m.Add(5,3,7,5);
	m.Add(5,5,7,7);
	EXPECT_EQ(m.GetCount(), 4);
	m.Add(2,2,6,6);
	EXPECT_EQ(m.GetCount(), 1);
	
	m.Clear();
	for(int r=0; r<100; r+=2)
		for(int t=0; t<100; t+=2)
			m.Add(r,t,r+2, t+2);
	EXPECT_EQ(m.GetCount(),2500);
	m.Clear();
	for(int r=100; r>0; r-=2)
		for(int t=100; t>0; t-=2)
			m.Add(r-2,t-2,r, t);
	EXPECT_EQ(m.GetCount(),2500);
	
	m.Add(1,1,99,99);
	EXPECT_EQ(m.GetCount(),1);
	
}

TEST(JoinedCellManagerTest, RemoveRows)
{
	using namespace lz;
	GridEz::JoinedCellManager m;

	// Region above, horizontal region on removed row, vertical 1x3, 2x2, region below
	m.Add(0, 0, 2, 1); // rows [0, 1) - above r=2
	m.Add(0, 2, 3, 3); // rows [2, 3) - single row on r=2 (should be removed)
	m.Add(3, 1, 4, 4); // rows [1, 4) - 1x3 spanning r=2 (shrinks to [1, 3))
	m.Add(4, 2, 6, 4); // rows [2, 4) - 2x2 starting at r=2 (shrinks to [2, 3))
	m.Add(0, 5, 2, 7); // rows [5, 7) - below r=2 (shifts to [4, 6))

	m.RemoveRows(2, 1);
	ASSERT_EQ(m.GetCount(), 4);
	EXPECT_EQ(m[0], Rect(0, 0, 2, 1));
	EXPECT_EQ(m[1], Rect(0, 4, 2, 6));
	EXPECT_EQ(m[2], Rect(3, 1, 4, 3));
	EXPECT_EQ(m[3], Rect(4, 2, 6, 3));

	// Removing row 1 shrinks 1x2 region [1, 3) at col 3 down to 1x1 -> removed!
	// Region [2, 3) at cols 4..6 shifts up to [1, 2); [4, 6) shifts to [3, 5).
	m.RemoveRows(1, 1);
	ASSERT_EQ(m.GetCount(), 3);
	EXPECT_EQ(m[0], Rect(0, 0, 2, 1));
	EXPECT_EQ(m[1], Rect(0, 3, 2, 5));
	EXPECT_EQ(m[2], Rect(4, 1, 6, 2));

	// Range removal [1, 3) removes [1, 2) and shifts [3, 5) to [1, 3).
	m.RemoveRows(1, 2);
	ASSERT_EQ(m.GetCount(), 2);
	EXPECT_EQ(m[0], Rect(0, 0, 2, 1));
	EXPECT_EQ(m[1], Rect(0, 1, 2, 3));
}

TEST(GridEzTest, RemoveUpdatesJoinedCells)
{
	using namespace lz;
	GridEz g;
	g.AddColumn(60);
	g.AddColumn(60);
	g.AddColumn(60);
	g.AddRow("GroupA", "Item1", "10");
	g.AddRow(nullptr,  "Item2", "20");
	g.AddRow(nullptr,  "Item3", "30");
	g.AddRow("Footer", nullptr, "60");
	g.JoinCells(0, 0, 1, 3); // GroupA across rows 0..2
	g.JoinCells(0, 3, 2, 1); // Footer across cols 0..1 on row 3

	// Remove anchor row 0: GroupA text should transfer to surviving row (new row 0).
	g.Remove(0);
	EXPECT_EQ(g.GetRowCount(), 3);
	EXPECT_EQ(g.Get0(0, 0), Value("GroupA"));
	EXPECT_EQ(g.Get0(0, 1), Value("Item2"));
	EXPECT_EQ(g.Get0(2, 0), Value("Footer"));

	// Remove row 0 again: GroupA shrinks from 1x2 to 1x1 (unjoined), text still preserved.
	g.Remove(0);
	EXPECT_EQ(g.GetRowCount(), 2);
	EXPECT_EQ(g.Get0(0, 0), Value("GroupA"));
	EXPECT_EQ(g.Get0(0, 1), Value("Item3"));
	EXPECT_EQ(g.Get0(1, 0), Value("Footer"));

	// Remove row 1 (Footer joined row) cleanly.
	g.Remove(1);
	EXPECT_EQ(g.GetRowCount(), 1);
	EXPECT_EQ(g.Get0(0, 0), Value("GroupA"));
}

TEST(GridEzTest, AddColumn)
{
	using namespace lz;

	GridEz grid;
	{
		auto& c = grid.AddColumn();
		EXPECT_EQ(c.Width(), -1);
		EXPECT_EQ(grid.GetColCount(), 1);
	}
	{
		auto& c = grid.AddColumn("abc"_z, 200);
		EXPECT_EQ(c.Width(), 200u);
		EXPECT_EQ(grid.GetColCount(), 2);
	}
}

TEST(GridEzTest, FitColumnsMatchesAvailableWidth)
{
	using namespace lz;

	GridEz g;
	g.FitColumns().AutoHideSb(false);
	g.AddColumn(110).ScaleWeight(1);
	g.AddColumn(240).ScaleWeight(24);
	g.AddColumn(68).HorzAlign(ALIGN_CENTER).ScaleWeight(6);
	for(int i = 0; i < 6; ++i) {
		g.AddColumn(140).HorzAlign(ALIGN_RIGHT).ScaleWeight(16);
		g.AddColumn(130).HorzAlign(ALIGN_RIGHT).ScaleWeight(14);
	}
	g.AddRow();

	// Shrinking across 15 weighted columns must not overflow GetSize().cx.
	g.SetRect(0, 0, 1100, 300);
	EXPECT_EQ(g.GetTotalCx(), g.GetSize().cx);

	// Expanding must also match GetSize().cx without leaving a gap.
	g.SetRect(0, 0, 2500, 300);
	EXPECT_EQ(g.GetTotalCx(), g.GetSize().cx);
}

TEST(GridEzTest, ResizeColShrinkPastZeroClampsCleanly)
{
	using namespace lz;

	GridEz g;
	g.FitColumns().AutoHideSb(false);
	g.AddColumn(100).ScaleWeight(1);
	g.AddColumn(100).ScaleWeight(1);
	g.AddColumn(100).ScaleWeight(1);
	g.AddRow("A", "B", "C");
	g.SetRect(0, 0, 300, 100);
	g.GetTotalCx();

	// Initialize drag state via CursorImage + LeftDown on the right edge of column 0,
	// then call ResizeCol directly (SetCapture is a no-op without a mapped X11 window).
	int edge = g.GetColWidth(0) - 1;
	g.CursorImage(Point(edge, 10), 0);
	g.LeftDown(Point(edge, 10), 0);
	g.ResizeCol(0, -120);
	g.LeftUp(Point(edge - 120, 10), 0);

	// Column 0 must clamp to 0 instead of wrapping to DEFAULT_COL_WIDTH (0xffff -> defaultcolwidth).
	EXPECT_EQ(g.GetColFullWidth(0), 0);
	EXPECT_EQ(g.GetColWidth(0), 0);
	EXPECT_EQ(g.GetColFullWidth(1) + g.GetColFullWidth(2), 300);
}

//TEST(GridEzTest, FullPictureToGrid)
//{
//	using namespace lz;
//
//	GridEz grid;
//	grid.NoFitColumns();
//	for(int i=0; i<20; ++i)
//		grid.AddColumn(100);
//	for(int i=0; i<200; ++i)
//		grid.AddRow();
//	grid.SetRect(0,0,1000,800);
//	
//	DUMP(grid.GetSize());
//}
