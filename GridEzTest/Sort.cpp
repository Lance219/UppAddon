#include "Test1.h"

namespace {

using namespace lz;
using namespace Upp;

static Vector<String> SortTestColTexts(const GridEz& g, int col)
{
	Vector<String> out;
	for(int r = g.GetIndexOfFirstNonfixedRow(); r <= g.GetIndexOfLastNonfixedRow(); ++r)
		out.Add(g[r].GetText(col));
	return out;
}

static Vector<String> SortTestMakeStrings(std::initializer_list<const char*> il)
{
	Vector<String> v;
	for(const char* s : il)
		v.Add(String(s));
	return v;
}

static Vector<int> SortTestMakeInts(std::initializer_list<int> il)
{
	Vector<int> v;
	for(int x : il)
		v.Add(x);
	return v;
}

static void SortTestClick(GridEz& g, Point p, dword flags = 0)
{
	g.LeftDown(p, flags);
	g.LeftUp(p, flags);
}

static void SortTestDoubleClick(GridEz& g, Point p, dword flags = 0)
{
	g.LeftDouble(p, flags);
	g.LeftUp(p, flags);
}

struct SortTestStatusConvert : Upp::Convert {
	Value Format(const Value& q) const override
	{
		switch(int(q)) {
		case 1:  return "Zebra";
		case 2:  return "Alpha";
		case 3:  return "Mango";
		default: return "Other";
		}
	}
};

TEST(GridEzSort, OptInAndPerColumnControl)
{
	GridEz g;
	g.SetRect(0, 0, 320, 200);
	g.DefaultRowHeight(20);
	g.AddColumn("Name", 100);
	g.AddColumn("Score", 100);
	g.AddRow("Charlie", 30);
	g.AddRow("Alpha", 10);
	g.AddRow("Bravo", 20);

	EXPECT_FALSE(g.IsSorting());
	EXPECT_FALSE(g.IsColSortable(0));
	EXPECT_FALSE(g.IsColSortable(1));

	// Default grid ignores header clicks
	SortTestClick(g, Point(50, 10));
	EXPECT_FALSE(g.IsSorted());
	EXPECT_EQ(SortTestColTexts(g, 0), SortTestMakeStrings({"Charlie", "Alpha", "Bravo"}));

	// Per-column opt-in works without grid.Sorting()
	g.SetColSortable(1, true);
	EXPECT_FALSE(g.IsColSortable(0));
	EXPECT_TRUE(g.IsColSortable(1));
	SortTestClick(g, Point(50, 10));
	EXPECT_FALSE(g.IsSorted());
	SortTestClick(g, Point(150, 10));
	EXPECT_TRUE(g.IsSorted());
	EXPECT_EQ(g.GetSortColumn(), 1);
	EXPECT_EQ(SortTestColTexts(g, 0), SortTestMakeStrings({"Alpha", "Bravo", "Charlie"}));

	// Grid-wide Sorting() enables columns except explicit NoSorting()
	GridEz g2;
	g2.SetRect(0, 0, 320, 200);
	g2.DefaultRowHeight(20);
	g2.Sorting();
	g2.AddColumn("A", 100);
	g2.AddColumn("B", 100).NoSorting();
	g2.AddRow("b", 2);
	g2.AddRow("a", 1);

	EXPECT_TRUE(g2.IsColSortable(0));
	EXPECT_FALSE(g2.IsColSortable(1));
	SortTestClick(g2, Point(150, 10));
	EXPECT_FALSE(g2.IsSorted());
	SortTestClick(g2, Point(50, 10));
	EXPECT_EQ(SortTestColTexts(g2, 0), SortTestMakeStrings({"a", "b"}));

	// NoSorting() clears sorting and disables clicks
	g2.NoSorting();
	EXPECT_FALSE(g2.IsSorting());
	EXPECT_FALSE(g2.IsSorted());
	EXPECT_FALSE(g2.IsColSortable(0));
	SortTestClick(g2, Point(50, 10));
	EXPECT_FALSE(g2.IsSorted());
}

TEST(GridEzSort, SingleColumnThreeStateCycleAndEdgeCases)
{
	GridEz g;
	g.SetRect(0, 0, 440, 240);
	g.DefaultRowHeight(20);
	g.Sorting().AllowMultipleRowSelection();
	g.AddColumn("Name", 100);
	g.AddColumn("Num", 100);
	g.AddColumn("Price", 100);
	g.AddColumn("When", 100);

	g.AddRow("Charlie", 30, 12.5, Date(2026, 3, 10));
	g.AddRow("Alpha",   10,  2.2, Date(2026, 1,  5));
	g.AddRow("Bravo",    2,  Value(Null), Date(2026, 2, 15));
	g.AddRow("Delta",   20,  7.8, Date(2026, 1, 20));
	g.AddRow("TOTAL",   99, 99.9, Date(2099, 1,  1));
	g.SetFixedBottomRowCount(1);

	// 1st click: Asc
	SortTestClick(g, Point(50, 10));
	EXPECT_EQ(g.GetSortColumn(), 0);
	EXPECT_EQ(g.GetColumnSortOrder(0), GridEz::SORT_ASC);
	EXPECT_FALSE(g.IsSortDescending());
	EXPECT_EQ(SortTestColTexts(g, 0), SortTestMakeStrings({"Alpha", "Bravo", "Charlie", "Delta"}));
	EXPECT_EQ(g[5].GetText(0), "TOTAL");

	// 2nd click (via LeftDouble simulating fast second click): Desc
	SortTestDoubleClick(g, Point(50, 10));
	EXPECT_EQ(g.GetColumnSortOrder(0), GridEz::SORT_DESC);
	EXPECT_TRUE(g.IsSortDescending());
	EXPECT_EQ(SortTestColTexts(g, 0), SortTestMakeStrings({"Delta", "Charlie", "Bravo", "Alpha"}));
	EXPECT_EQ(g[5].GetText(0), "TOTAL");

	// 3rd click: Unsorted restores exact original order
	SortTestClick(g, Point(50, 10));
	EXPECT_FALSE(g.IsSorted());
	EXPECT_EQ(g.GetColumnSortOrder(0), GridEz::SORT_NONE);
	EXPECT_EQ(SortTestColTexts(g, 0), SortTestMakeStrings({"Charlie", "Alpha", "Bravo", "Delta"}));

	// Numeric sorting compares numerically (2 < 10 < 20 < 30), not lexicographically
	SortTestClick(g, Point(150, 10));
	EXPECT_EQ(SortTestColTexts(g, 0), SortTestMakeStrings({"Bravo", "Alpha", "Delta", "Charlie"}));

	// Double with Null
	SortTestClick(g, Point(250, 10));
	EXPECT_EQ(g.GetColumnSortOrder(2), GridEz::SORT_ASC);
	EXPECT_EQ(g.GetSortColumn(), 2);
	SortTestClick(g, Point(250, 10));
	EXPECT_EQ(g.GetColumnSortOrder(2), GridEz::SORT_DESC);
	EXPECT_EQ(g[1].GetText(0), "Charlie");
	EXPECT_EQ(g[2].GetText(0), "Delta");
	EXPECT_EQ(g[3].GetText(0), "Alpha");
	EXPECT_EQ(g[4].GetText(0), "Bravo");

	// Date sorting
	SortTestClick(g, Point(350, 10));
	EXPECT_EQ(SortTestColTexts(g, 0), SortTestMakeStrings({"Alpha", "Delta", "Bravo", "Charlie"}));

	// Press on header, release outside -> cancels without sorting
	SortTestClick(g, Point(50, 10)); // clear date -> Name Asc
	g.LeftDown(Point(50, 10), 0);
	g.LeftUp(Point(50, 80), 0);
	EXPECT_EQ(g.GetSortColumn(), 0);
	EXPECT_EQ(g.GetColumnSortOrder(0), GridEz::SORT_ASC);

	// Hover/click on column resize edge does not sort
	EXPECT_EQ(g.CursorImage(Point(99, 10), 0).GetSerialId(), Image::SizeHorz().GetSerialId());
	g.LeftDown(Point(99, 10), 0);
	g.LeftUp(Point(99, 10), 0);
	EXPECT_EQ(g.GetSortColumn(), 0);
	EXPECT_EQ(g.GetColumnSortOrder(0), GridEz::SORT_ASC);

	// Non-resize header cell shows hand cursor
	EXPECT_EQ(g.CursorImage(Point(150, 10), 0).GetSerialId(), Image::Hand().GetSerialId());
}

TEST(GridEzSort, MultiColumnCtrlClick)
{
	GridEz g;
	g.SetRect(0, 0, 360, 240);
	g.DefaultRowHeight(20);
	g.Sorting();
	g.AddColumn("Dept", 100);
	g.AddColumn("Rank", 100);
	g.AddColumn("Name", 100);

	g.AddRow("Sales", 2, "Zoe");
	g.AddRow("Eng",   1, "Bob");
	g.AddRow("Sales", 1, "Amy");
	g.AddRow("Sales", 1, "Dan");
	g.AddRow("Eng",   1, "Ada");
	g.AddRow("Eng",   2, "Max");

	// Click Dept -> [Dept Asc]
	SortTestClick(g, Point(50, 10));
	EXPECT_EQ(g.GetSortColumns().GetCount(), 1);
	EXPECT_EQ(g.GetColumnSortPriority(0), 1);

	// Ctrl+click Rank -> [Dept Asc (1), Rank Asc (2)]
	SortTestClick(g, Point(150, 10), K_CTRL);
	EXPECT_EQ(g.GetSortColumns().GetCount(), 2);
	EXPECT_EQ(g.GetColumnSortPriority(0), 1);
	EXPECT_EQ(g.GetColumnSortPriority(1), 2);
	EXPECT_EQ(SortTestColTexts(g, 2), SortTestMakeStrings({"Bob", "Ada", "Max", "Amy", "Dan", "Zoe"}));

	// Ctrl+click Rank -> [Dept Asc (1), Rank Desc (2)]
	SortTestClick(g, Point(150, 10), K_CTRL);
	EXPECT_EQ(g.GetColumnSortOrder(1), GridEz::SORT_DESC);
	EXPECT_EQ(SortTestColTexts(g, 2), SortTestMakeStrings({"Max", "Bob", "Ada", "Zoe", "Amy", "Dan"}));

	// Ctrl+click Name -> [Dept Asc (1), Rank Desc (2), Name Asc (3)]
	SortTestClick(g, Point(250, 10), K_CTRL);
	EXPECT_EQ(g.GetColumnSortPriority(2), 3);
	EXPECT_EQ(SortTestColTexts(g, 2), SortTestMakeStrings({"Max", "Ada", "Bob", "Zoe", "Amy", "Dan"}));

	// Ctrl+click Dept twice -> removes Dept, shifts Rank->1, Name->2
	SortTestClick(g, Point(50, 10), K_CTRL);
	EXPECT_EQ(g.GetColumnSortOrder(0), GridEz::SORT_DESC);
	SortTestClick(g, Point(50, 10), K_CTRL);
	EXPECT_EQ(g.GetColumnSortOrder(0), GridEz::SORT_NONE);
	EXPECT_EQ(g.GetColumnSortPriority(0), 0);
	EXPECT_EQ(g.GetColumnSortPriority(1), 1);
	EXPECT_EQ(g.GetColumnSortPriority(2), 2);
	EXPECT_EQ(SortTestColTexts(g, 2), SortTestMakeStrings({"Max", "Zoe", "Ada", "Amy", "Bob", "Dan"}));

	// Plain click on Rank (already primary) cycles Desc->Unsorted and drops Name
	SortTestClick(g, Point(150, 10));
	EXPECT_FALSE(g.IsSorted());
	EXPECT_EQ(SortTestColTexts(g, 2), SortTestMakeStrings({"Zoe", "Bob", "Amy", "Dan", "Ada", "Max"}));

	// NoMultiSort() treats Ctrl+click as single-column sort
	g.NoMultiSort();
	SortTestClick(g, Point(50, 10));
	SortTestClick(g, Point(150, 10), K_CTRL);
	EXPECT_EQ(g.GetSortColumns().GetCount(), 1);
	EXPECT_EQ(g.GetSortColumn(), 1);
}

TEST(GridEzSort, ConvertAndCustomComparator)
{
	static SortTestStatusConvert conv;

	GridEz g;
	g.SetRect(0, 0, 320, 200);
	g.DefaultRowHeight(20);
	g.Sorting();
	g.AddColumn("Status", 100).SetConvert(conv);
	g.AddColumn("Code", 100).Sorting([](const Value& a, const Value& b) {
		return SgnCompare(AsString(a).GetLength(), AsString(b).GetLength());
	});

	g.AddRow(1, "bbbb");
	g.AddRow(2, "aa");
	g.AddRow(3, "ccc");

	// By default, Convert column sorts by formatted text: Alpha (2), Mango (3), Zebra (1)
	SortTestClick(g, Point(50, 10));
	EXPECT_EQ(SortTestColTexts(g, 0), SortTestMakeStrings({"2", "3", "1"}));

	// With SortByConverted(false), sorts by raw int: 1, 2, 3
	g.ClearSort();
	SortTestClick(g, Point(50, 10)); // ensure reset before modifying option
	g.ClearSort();
	// Recreate with SortByConverted(false) via column API test
	GridEz g2;
	g2.SetRect(0, 0, 320, 200);
	g2.DefaultRowHeight(20);
	g2.Sorting();
	g2.AddColumn("Status", 100).SetConvert(conv).SortByConverted(false);
	g2.AddRow(3, "c");
	g2.AddRow(1, "a");
	g2.AddRow(2, "b");
	SortTestClick(g2, Point(50, 10));
	EXPECT_EQ(SortTestColTexts(g2, 0), SortTestMakeStrings({"1", "2", "3"}));

	// Custom comparator sorts by string length
	SortTestClick(g, Point(150, 10));
	EXPECT_EQ(SortTestColTexts(g, 1), SortTestMakeStrings({"aa", "ccc", "bbbb"}));
	SortTestClick(g, Point(150, 10));
	EXPECT_EQ(SortTestColTexts(g, 1), SortTestMakeStrings({"bbbb", "ccc", "aa"}));
}

TEST(GridEzSort, TreeGridPreservesHierarchyAndOpenState)
{
	GridEz g;
	g.SetRect(0, 0, 320, 300);
	g.DefaultRowHeight(24);
	g.TreeColumn(0).Sorting();
	g.AddColumn("Name", 200);
	g.AddRow("ZRoot", 10);
	g.AddRow("ZChildB", 2).Level(1);
	g.AddRow("ZChildA", 1).Level(1);
	g.AddRow("ZGrand2", 2).Level(2);
	g.AddRow("ZGrand1", 1).Level(2);
	g.AddRow("ARoot", 5);
	g.AddRow("AChildB", 2).Level(1);
	g.AddRow("AChildA", 1).Level(1);

	g.Close(1); // collapse ZRoot (row 0 is header)
	EXPECT_FALSE(g.IsOpen(1));
	EXPECT_TRUE(g.IsOpen(6));

	// Sort Asc: ARoot subtree first, ZRoot subtree second; children sorted within each parent
	SortTestClick(g, Point(60, 12));
	EXPECT_EQ(SortTestColTexts(g, 0), SortTestMakeStrings({
		"ARoot", "AChildA", "AChildB",
		"ZRoot", "ZChildA", "ZGrand1", "ZGrand2", "ZChildB"
	}));
	EXPECT_TRUE(g.IsOpen(1));   // ARoot stays open
	EXPECT_FALSE(g.IsOpen(4));  // ZRoot stays collapsed
	EXPECT_EQ(g[4].Level(), 0);
	EXPECT_EQ(g[5].Level(), 1);
	EXPECT_EQ(g[6].Level(), 2);

	// Sort Desc
	SortTestClick(g, Point(60, 12));
	EXPECT_EQ(SortTestColTexts(g, 0), SortTestMakeStrings({
		"ZRoot", "ZChildB", "ZChildA", "ZGrand2", "ZGrand1",
		"ARoot", "AChildB", "AChildA"
	}));
	EXPECT_FALSE(g.IsOpen(1));  // ZRoot stays collapsed
	EXPECT_TRUE(g.IsOpen(6));   // ARoot stays open

	// 3rd click restores original tree order
	SortTestClick(g, Point(60, 12));
	EXPECT_FALSE(g.IsSorted());
	EXPECT_EQ(SortTestColTexts(g, 0), SortTestMakeStrings({
		"ZRoot", "ZChildB", "ZChildA", "ZGrand2", "ZGrand1",
		"ARoot", "AChildB", "AChildA"
	}));
	EXPECT_FALSE(g.IsOpen(1));
	EXPECT_TRUE(g.IsOpen(6));
}

TEST(GridEzSort, ExternalRowsCallbacks)
{
	GridEz g;
	g.SetRect(0, 0, 320, 200);
	g.DefaultRowHeight(20);
	g.Sorting();
	g.AddColumn("A", 100);
	g.AddColumn("B", 100);
	g.AddExternalRow(100);
	g.AddExternalRow(200);
	g.AddExternalRow(300);

	int when_sort = 0;
	int when_sorted = 0;
	Vector<GridEz::SortKey> observed;
	g.WhenSort = [&] {
		++when_sort;
		observed = clone(g.GetSortColumns());
		return true;
	};
	g.WhenSorted = [&] { ++when_sorted; };

	SortTestClick(g, Point(50, 10));
	EXPECT_EQ(when_sort, 1);
	EXPECT_EQ(when_sorted, 1);
	ASSERT_EQ(observed.GetCount(), 1);
	EXPECT_EQ(observed[0].col, 0);
	EXPECT_EQ(observed[0].order, GridEz::SORT_ASC);

	SortTestClick(g, Point(150, 10), K_CTRL);
	EXPECT_EQ(when_sort, 2);
	EXPECT_EQ(when_sorted, 2);
	ASSERT_EQ(observed.GetCount(), 2);
	EXPECT_EQ(observed[1].col, 1);
	EXPECT_EQ(observed[1].order, GridEz::SORT_ASC);

	SortTestClick(g, Point(50, 10)); // Desc
	SortTestClick(g, Point(50, 10)); // Unsorted
	EXPECT_EQ(when_sort, 4);
	EXPECT_EQ(when_sorted, 4);
	EXPECT_TRUE(observed.IsEmpty());
}

TEST(GridEzSort, PreservesSelectionEditJoinedCellsAndPaint)
{
	GridEz g;
	g.SetRect(0, 0, 360, 240);
	g.DefaultRowHeight(20);
	g.Sorting().AllowMultipleRowSelection();
	g.AddColumn("Name", 120).EditWith<EditString>();
	g.AddColumn("Note", 120);
	g.AddColumn("Tag", 100);
	g.AddRow("Charlie", "nC", "tC");
	g.AddRow("Alpha",   "nA", "tA");
	g.AddRow("Bravo",   "nB", "tB");

	// Select Alpha (row 2) and Charlie (row 1), cursor on Alpha
	g.Select(1, true).Select(2, true).SetCursor(2);
	// Single-row horizontal join on Charlie (row 1, cols 1..2)
	g.JoinCells(1, 1, 2, 1);

	// Multi-selection and cursor follow logical rows across Asc -> Desc -> Unsorted
	SortTestClick(g, Point(50, 10)); // Alpha(1), Bravo(2), Charlie(3)
	EXPECT_EQ(g.GetCursor(), 1);
	EXPECT_EQ(g.GetSelectedRows(), SortTestMakeInts({1, 3}));
	SortTestClick(g, Point(50, 10)); // Charlie(1), Bravo(2), Alpha(3)
	EXPECT_EQ(g.GetCursor(), 3);
	EXPECT_EQ(g.GetSelectedRows(), SortTestMakeInts({1, 3}));
	SortTestClick(g, Point(50, 10)); // Charlie(1), Alpha(2), Bravo(3)
	EXPECT_EQ(g.GetCursor(), 2);
	EXPECT_EQ(g.GetSelectedRows(), SortTestMakeInts({1, 2}));

	// Active edit vetoed by WhenAcceptEdit blocks sorting
	g.WhenAcceptEdit = [](int, int, const Value&) { return false; };
	ASSERT_TRUE(g.StartEdit(2, 0));
	g.GetEditCtrl()->SetData("Zeta");
	g.GetEditCtrl()->SetModify();
	SortTestClick(g, Point(50, 10));
	EXPECT_TRUE(g.IsEditing());
	EXPECT_FALSE(g.IsSorted());

	// Allow edit to commit before sorting
	g.WhenAcceptEdit = [&g](int r, int c, const Value& v) { g.Set(r, c, v); return true; };
	SortTestClick(g, Point(50, 10)); // commits "Zeta" for row 2, then sorts Asc: Bravo, Charlie, Zeta
	EXPECT_FALSE(g.IsEditing());
	EXPECT_EQ(SortTestColTexts(g, 0), SortTestMakeStrings({"Bravo", "Charlie", "Zeta"}));
	EXPECT_EQ(g.GetCursor(), 3); // Zeta moved to row 3
	EXPECT_EQ(g.GetSelectedRows(), SortTestMakeInts({3})); // StartEdit narrowed selection to edited row

	// Verify Paint with single-sort arrow, multi-sort priority badge, and remapped joined cell on Charlie (row 2)
	{
		int joined_width = 0;
		g.WhenPaintingCell << [&](CellPainter& cell) {
			if(cell.row == 2 && cell.col == 1)
				joined_width = cell.cellrect.Width();
			return false;
		};
		ImageDraw iw(360, 240);
		g.Paint(iw);
		EXPECT_EQ(joined_width, 220); // cols 1 (120) + 2 (100) followed Charlie to row 2
		SortTestClick(g, Point(160, 10), K_CTRL);
		EXPECT_EQ(g.GetSortColumns().GetCount(), 2);
		g.Paint(iw);
		g.WhenPaintingCell.Clear();
	}

	// Multi-row joined header cell is clickable on any of its rows; multi-col header join is not sortable
	GridEz gh;
	gh.SetRect(0, 0, 360, 240);
	gh.DefaultRowHeight(20);
	gh.Sorting();
	gh.AddColumn("A", 100);
	gh.AddColumn("B", 100);
	gh.AddColumn("C", 100);
	gh.AddRow("B1", "C1");
	gh.SetFixedTopRowCount(2);
	gh.JoinCells(0, 0, 1, 2); // vertical join for col A
	gh.JoinCells(1, 0, 2, 1); // horizontal join spanning B..C on row 0
	gh.AddRow("z", 2, 2);
	gh.AddRow("a", 1, 1);

	SortTestClick(gh, Point(50, 10)); // top row of vertical join
	EXPECT_EQ(gh.GetSortColumn(), 0);
	EXPECT_EQ(gh.GetColumnSortOrder(0), GridEz::SORT_ASC);
	EXPECT_EQ(SortTestColTexts(gh, 0), SortTestMakeStrings({"a", "z"}));

	SortTestClick(gh, Point(50, 30)); // bottom row of vertical join
	EXPECT_EQ(gh.GetColumnSortOrder(0), GridEz::SORT_DESC);

	// Multi-column joined header cell on row 0 is not sortable
	SortTestClick(gh, Point(160, 10));
	EXPECT_EQ(gh.GetSortColumn(), 0);

	// Paint vertically joined header with sort indicator
	{
		ImageDraw iw2(360, 240);
		gh.Paint(iw2);
	}
}

} // namespace
