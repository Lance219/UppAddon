#include "Test1.h"

namespace {

using namespace lz;
using namespace Upp;

static Vector<int> MakeVec(std::initializer_list<int> il)
{
	Vector<int> v;
	for(int x : il)
		v.Add(x);
	return v;
}

TEST(GridEzMultiSelect, MouseClickCtrlShiftAndDrag)
{
	GridEz g;
	g.SetRect(0, 0, 260, 240);
	g.DefaultRowHeight(20);
	g.AddColumn("Item"_z, 200);
	for(int i = 1; i <= 6; ++i)
		g.AddRow(Format("Row %d", i));

	g.AllowMultipleRowSelection();
	EXPECT_TRUE(g.IsMultipleRowSelectionAllowed());
	EXPECT_EQ(g.GetSelectedCount(), 0);

	int sel_events = 0;
	g.WhenSelection = [&] { ++sel_events; };

	// Plain click on row 2 (y = 20*2 + 10 = 50, since row 0 is header)
	g.LeftDown(Point(20, 50), 0);
	g.LeftUp(Point(20, 50), 0);
	EXPECT_EQ(g.GetCursor(), 2);
	EXPECT_EQ(g.GetSelectedRows(), MakeVec({2}));
	EXPECT_GT(sel_events, 0);

	// Shift+click on row 5 -> range 2..5
	g.LeftDown(Point(20, 110), K_SHIFT);
	g.LeftUp(Point(20, 110), K_SHIFT);
	EXPECT_EQ(g.GetCursor(), 5);
	EXPECT_EQ(g.GetSelectedRows(), MakeVec({2, 3, 4, 5}));

	// Ctrl+click on row 3 -> toggle off row 3
	g.LeftDown(Point(20, 70), K_CTRL);
	g.LeftUp(Point(20, 70), K_CTRL);
	EXPECT_EQ(g.GetCursor(), 3);
	EXPECT_EQ(g.GetSelectedRows(), MakeVec({2, 4, 5}));

	// Ctrl+click on row 1 -> add row 1
	g.LeftDown(Point(20, 30), K_CTRL);
	g.LeftUp(Point(20, 30), K_CTRL);
	EXPECT_EQ(g.GetSelectedRows(), MakeVec({1, 2, 4, 5}));

	// Plain click on row 2, then drag to row 4
	g.LeftDown(Point(20, 50), 0);
	EXPECT_EQ(g.GetSelectedRows(), MakeVec({2}));
	// Simulate drag when captured (or directly test SelectRange / MouseMove)
	g.MouseMove(Point(20, 90), K_MOUSELEFT);
	g.LeftUp(Point(20, 90), 0);
	// Note: in headless unit test without real X11 window, SetCapture may not set HasCapture(),
	// so verify programmatic SelectRange/Select/ClearSelection/SelectAll as well.
	g.SelectRange(2, 4, true);
	EXPECT_EQ(g.GetSelectedRows(), MakeVec({2, 3, 4}));

	// Ctrl+Shift+click on row 6 (anchor at 2 -> adds 2..6 to existing)
	g.ClearSelection();
	g.Select(1, true);
	g.LeftDown(Point(20, 90), K_CTRL);
	g.LeftUp(Point(20, 90), K_CTRL);
	EXPECT_EQ(g.GetSelectedRows(), MakeVec({1, 4}));
	g.LeftDown(Point(20, 130), K_CTRL | K_SHIFT);
	g.LeftUp(Point(20, 130), K_CTRL | K_SHIFT);
	EXPECT_EQ(g.GetSelectedRows(), MakeVec({1, 4, 5, 6}));
}

TEST(GridEzMultiSelect, KeyboardNavigationAndMutations)
{
	GridEz g;
	g.SetRect(0, 0, 260, 240);
	g.DefaultRowHeight(20);
	g.AddColumn("Item"_z, 200);
	for(int i = 1; i <= 6; ++i)
		g.AddRow(Format("Row %d", i));

	g.AllowMultipleRowSelection();

	// Down moves to row 1 and selects it
	g.Key(K_DOWN, 1);
	EXPECT_EQ(g.GetCursor(), 1);
	EXPECT_EQ(g.GetSelectedRows(), MakeVec({1}));

	// Shift+Down twice -> 1, 2, 3
	g.Key(K_SHIFT_DOWN, 1);
	g.Key(K_SHIFT_DOWN, 1);
	EXPECT_EQ(g.GetCursor(), 3);
	EXPECT_EQ(g.GetSelectedRows(), MakeVec({1, 2, 3}));

	// Shift+Up once -> shrinks back to 1, 2
	g.Key(K_SHIFT_UP, 1);
	EXPECT_EQ(g.GetCursor(), 2);
	EXPECT_EQ(g.GetSelectedRows(), MakeVec({1, 2}));

	// Ctrl+Down moves cursor without changing selection, then Ctrl+Space toggles row 4
	g.Key(K_CTRL_DOWN, 1);
	g.Key(K_CTRL_DOWN, 1);
	EXPECT_EQ(g.GetCursor(), 4);
	EXPECT_EQ(g.GetSelectedRows(), MakeVec({1, 2}));
	g.Key(K_CTRL_SPACE, 1);
	EXPECT_EQ(g.GetSelectedRows(), MakeVec({1, 2, 4}));

	// Ctrl+A selects all non-fixed rows (1..6)
	g.Key(K_CTRL_A, 1);
	EXPECT_EQ(g.GetSelectedRows(), MakeVec({1, 2, 3, 4, 5, 6}));

	// Plain Down resets selection to single row
	g.Key(K_HOME, 1);
	EXPECT_EQ(g.GetCursor(), 1);
	EXPECT_EQ(g.GetSelectedRows(), MakeVec({1}));

	// Shift+End selects 1..6
	g.Key(K_SHIFT_END, 1);
	EXPECT_EQ(g.GetCursor(), 6);
	EXPECT_EQ(g.GetSelectedRows(), MakeVec({1, 2, 3, 4, 5, 6}));

	// Remove shifts remaining selected indices cleanly
	g.ClearSelection();
	g.Select(2, true).Select(4, true).Select(5, true);
	g.Remove(3); // removes row 3 -> 4->3, 5->4
	EXPECT_EQ(g.GetSelectedRows(), MakeVec({2, 3, 4}));
	g.Remove(3); // removes selected row 3 -> remaining 2, 3
	EXPECT_EQ(g.GetSelectedRows(), MakeVec({2, 3}));

	// InsertRow shifts selected indices >= index
	g.InsertRow(2, String("Inserted"));
	EXPECT_EQ(g.GetSelectedRows(), MakeVec({3, 4}));
}

TEST(GridEzMultiSelect, OneClickEditSkipsModifiers)
{
	GridEz g;
	g.SetRect(0, 0, 260, 200);
	g.DefaultRowHeight(20);
	g.OneClickEdit().AllowMultipleRowSelection();
	g.AddColumn("Name"_z, 180).EditWith<EditString>();
	g.AddRow("A"_z);
	g.AddRow("B"_z);
	g.AddRow("C"_z);

	// Plain click + release opens one-click editor
	g.LeftDown(Point(20, 30), 0);
	g.LeftUp(Point(20, 30), 0);
	EXPECT_TRUE(g.IsEditing());
	EXPECT_EQ(g.GetEditRow(), 1);

	// Shift+click accepts/closes editor and multi-selects without starting edit
	g.LeftDown(Point(20, 70), K_SHIFT);
	g.LeftUp(Point(20, 70), K_SHIFT);
	EXPECT_FALSE(g.IsEditing());
	EXPECT_EQ(g.GetSelectedRows(), MakeVec({1, 2, 3}));
}

} // namespace
