#include "Test1.h"

namespace {

using namespace lz;

TEST(GridEzTree, NestedBranchesPreserveRows)
{
	GridEz g;
	g.SetRect(0, 0, 300, 300);
	g.TreeColumn().DefaultRowHeight(20);
	g.AddColumn(180);
	g.AddRow("Assets"_z);
	g.AddExternalRow(42, 30).Level(1);
	g.AddHeightedRow(15, "Checking"_z).Level(2);
	g.AddHeightedRow(25).Level(1);
	g.AddRow("Liabilities"_z);

	EXPECT_EQ(g.GetTotalCy(), 110);
	EXPECT_TRUE(g.IsOpen(0));
	EXPECT_TRUE(g.IsOpen(1));
	EXPECT_FALSE(g.HasChildren(2));
	EXPECT_EQ(g.GetParentRow(2), 1);
	EXPECT_EQ(g.GetParentRow(3), 0);
	EXPECT_EQ(g.GetParentRow(4), -1);

	g.SetCursor(2).Close(1);
	EXPECT_EQ(g.GetCursor(), 1);
	EXPECT_EQ(g.GetTotalCy(), 95);
	EXPECT_EQ(g.GetRowIndexAt(50), 3);
	g.Close(0);
	EXPECT_EQ(g.GetCursor(), 0);
	EXPECT_EQ(g.GetTotalCy(), 40);
	EXPECT_EQ(g.GetRowIndexAt(20), 4);
	EXPECT_EQ(g.GetCount(), 5);
	EXPECT_EQ(g.GetRowHeight(2), 15);
	EXPECT_EQ(g[1].RowDataId(), 42);
	EXPECT_EQ(g[2].GetText(0), "Checking");
	g.SetCursor(2);
	EXPECT_EQ(g.GetCursor(), 0);

	g.Open(0);
	EXPECT_FALSE(g.IsOpen(1));
	EXPECT_EQ(g.GetTotalCy(), 95);
	g.Toggle(1);
	EXPECT_EQ(g.GetTotalCy(), 110);
	EXPECT_EQ(g.GetRowIndexAt(50), 2);
}

TEST(GridEzTree, FlatModeAndFixedRows)
{
	GridEz g;
	g.SetRect(0, 0, 250, 200);
	g.DefaultRowHeight(24);
	g.AddColumn("Header"_z, 150);
	g.AddRow("Group"_z);
	g.AddRow("Detail"_z).Level(1);
	g.AddRow("Footer"_z).Level(1);
	g.SetFixedBottomRowCount(1);

	g.Close(1);
	EXPECT_EQ(g.GetTotalCy(), 96);
	g.TreeColumn();
	EXPECT_FALSE(g.HasChildren(0));
	EXPECT_FALSE(g.HasChildren(2));
	EXPECT_EQ(g.GetParentRow(3), -1);
	g.Close(1);
	EXPECT_EQ(g.GetTotalCy(), 72);
	EXPECT_EQ(g.GridToCell(Point(5, 48)).row, 3);
	g.TreeColumn(-1);
	EXPECT_EQ(g.GetTotalCy(), 96);
	g.TreeColumn();
	EXPECT_EQ(g.GetTotalCy(), 72);
	g.ClearNonfixedRows();
	EXPECT_EQ(g.GetTotalCy(), 48);
	g.Clear();
	EXPECT_EQ(g.GetTotalCy(), 0);
}

TEST(GridEzTree, MouseAndKeyboard)
{
	GridEz g;
	g.SetRect(0, 0, 360, 240);
	g.TreeColumn(1).DefaultRowHeight(32);
	g.AddColumn(80);
	g.AddColumn(200);
	g.AddRow(1, "Parent"_z);
	g.AddRow(2, "Child"_z).Level(1);
	g.AddRow(3, "Grandchild"_z).Level(2);
	g.AddRow(4, "Sibling"_z);

	g.LeftDown(Point(10, 16), 0);
	EXPECT_TRUE(g.IsOpen(0));
	g.LeftDown(Point(80 + Upp::DPI(10), 16), 0);
	EXPECT_FALSE(g.IsOpen(0));
	g.Key(K_DOWN, 1);
	EXPECT_EQ(g.GetCursor(), 3);
	g.Key(K_UP, 1);
	EXPECT_EQ(g.GetCursor(), 0);
	g.Key(K_RIGHT, 1);
	EXPECT_TRUE(g.IsOpen(0));
	g.Key(K_RIGHT, 1);
	EXPECT_EQ(g.GetCursor(), 1);
	g.Key(Upp::K_SPACE, 1);
	EXPECT_FALSE(g.IsOpen(1));
	g.Key(K_LEFT, 1);
	EXPECT_EQ(g.GetCursor(), 0);
	g.Key(K_LEFT, 1);
	EXPECT_FALSE(g.IsOpen(0));
	g.LeftDouble(Point(160, 16), 0);
	EXPECT_TRUE(g.IsOpen(0));
	EXPECT_FALSE(g.IsOpen(1));
	g.LeftDown(Point(80 + Upp::DPI(30), 48), 0);
	EXPECT_TRUE(g.IsOpen(1));
}

TEST(GridEzTree, CollapseAfterScrollingAndPaging)
{
	GridEz g;
	g.SetRect(0, 0, 220, 100);
	g.TreeColumn().DefaultRowHeight(20);
	g.AddColumn("Name"_z, 120);
	g.AddRow("Parent"_z);
	for(int i = 0; i < 50; ++i)
		g.AddRow(i).Level(1);
	g.AddRow("Next"_z);
	g.AddRow("Footer"_z);
	g.SetFixedBottomRowCount(1);

	g.SetCursor(51).ScrollInto(51);
	EXPECT_EQ(g.GetRowIndexAt(79), 51);
	g.Close(1);
	EXPECT_EQ(g.GetCursor(), 1);
	EXPECT_EQ(g.GetRowIndexAt(0), 0);
	EXPECT_EQ(g.GetRowIndexAt(20), 1);
	EXPECT_EQ(g.GetRowIndexAt(40), 52);
	EXPECT_EQ(g.GetRowIndexAt(60), 53);
	g.Key(K_PAGEDOWN, 1);
	EXPECT_EQ(g.GetCursor(), 52);
	g.Key(K_PAGEUP, 1);
	EXPECT_EQ(g.GetCursor(), 1);
}

TEST(GridEzTree, HitTestingAcrossGridsBeforePaint)
{
	GridEz tree, flat;
	tree.SetRect(0, 0, 200, 120);
	flat.SetRect(0, 0, 200, 120);
	tree.TreeColumn().DefaultRowHeight(30);
	tree.AddColumn(150);
	tree.AddRow("Root"_z);
	tree.AddRow("Child"_z).Level(1);
	tree.AddRow("Next"_z);
	flat.DefaultRowHeight(10).SetRowCount(10).SetColCount(1);

	EXPECT_EQ(tree.GetRowIndexAt(35), 1);
	EXPECT_EQ(flat.GetRowIndexAt(35), 3);
	tree.Close(0);
	EXPECT_EQ(tree.GetRowIndexAt(35), 2);
	EXPECT_EQ(flat.GetRowIndexAt(35), 3);
	tree.Open(0);
	EXPECT_EQ(tree.GetRowIndexAt(35), 1);
}

TEST(GridEzTree, HiddenJoinedCellDoesNotCoverSibling)
{
	GridEz g;
	g.SetRect(0, 0, 250, 200);
	g.TreeColumn().DefaultRowHeight(32);
	g.AddColumn(120);
	g.AddColumn(100);
	g.AddRow("Root"_z);
	g.AddRow("Child"_z, "Hidden"_z).Level(1);
	g.AddRow("Next"_z, "Visible"_z);
	g.JoinCells(1, 1, 1, 2).Close(0);
	String text;
	g.WhenPaintingCell << [&](CellPainter& cell) {
		if(cell.col == 1)
			text << cell.text;
		return false;
	};
	Upp::ImageDraw w(250, 200);
	g.Paint(w);
	EXPECT_EQ(text, "Visible");
}

TEST(GridEzTree, EditorSurvivesCollapse)
{
	Upp::EditInt edit;
	GridEz g;
	g.SetRect(0, 0, 250, 200);
	g.TreeColumn().DefaultRowHeight(32);
	g.AddColumn(170);
	g.AddRow("Parent"_z);
	g.AddRow(&edit).Level(1);
	edit.SetData(123);
	Upp::ImageDraw w(250, 200);
	g.Paint(w);
	EXPECT_TRUE(g.HasChildDeep(&edit));
	g.Close(0);
	g.Paint(w);
	EXPECT_FALSE(g.HasChildDeep(&edit));
	g.Open(0);
	g.Paint(w);
	EXPECT_TRUE(g.HasChildDeep(&edit));
	EXPECT_EQ(int(edit.GetData()), 123);
	EXPECT_EQ(int(g.Get0(1, 0)), 123);
}


TEST(GridEzColumn, DefaultAndUnsignedWidths)
{
	GridEz::Column c;
	EXPECT_EQ(c.Width(), -1);
	EXPECT_EQ(c.FullWidth(), -1);
	for(int width : {0, 32767, 32768, 50000, 65534}) {
		c.Width(width);
		EXPECT_EQ(c.Width(), width);
		EXPECT_EQ(c.FullWidth(), width);
	}
	c.Width(-1);
	EXPECT_EQ(c.Width(), -1);
	EXPECT_TRUE(c.HasDefaultWidth());
}

TEST(GridEzTree, EmptyRowsAndWideColumns)
{
	GridEz g;
	g.DefaultRowHeight(26);
	auto& column = g.AddColumn(50000);
	EXPECT_EQ(column.DataColumn(), -1);
	g.AddRow();
	EXPECT_FALSE(g[0].ToString().IsEmpty());
	EXPECT_EQ(g.GetColFullWidth(0), 50000);
	EXPECT_EQ(g.GetRowHeight(0), 26);
	g[0].Height(27);
	EXPECT_EQ(g[0].DataStorage(), GridEz::DT_NODATA);
	auto& row = g.AddExternalRow(43, 27);
	EXPECT_EQ(row.DataStorage(), GridEz::DT_EXTERNAL);
	EXPECT_EQ(row.RowDataId(), 43);
	row.Height(40000);
	EXPECT_EQ(row.Height(), 40000);
	EXPECT_EQ(row.RowDataId(), 43);
	EXPECT_TRUE(Upp::IsNull(g.Get0(0, 0)));
	EXPECT_TRUE(Upp::IsNull(g.Get0(-1, 0)));
	g.Clear();
	EXPECT_EQ(g.GetCount(), 0);
}

}
