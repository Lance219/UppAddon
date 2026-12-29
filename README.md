# UppAddon

Some small utilities. Included is a test implementation of std::vector (imcomplete) that can house non-trivially relocatable class objects with possibly better than move construct performance.

## GridEz tree rows

Open the **Tree grid** tab in `GridEzExample` for a working example. Tree mode is optional.

```cpp
using namespace lz;
GridEz grid;
grid.TreeColumn(0);
grid.AddColumn("Account"_z, 240);
grid.AddColumn("Amount"_z, 100);
grid.AddRow("Expenses"_z, 1200);           // Row 1, after the fixed header
grid.AddRow("Facilities"_z, 1200).Level(1);
grid.AddRow("Rent"_z, 1000).Level(2);
grid.AddRow("Utilities"_z, 200).Level(2);
grid.Close(2);
```

List parents before their children. A row starts at level zero by default. Its descendants
continue until the next row at the same or a lower level. Fixed headers and footers stay
outside the tree. Collapsing a branch preserves row indexes, data, and nested open states.

Click a branch's **+** or **−** button, double-click its label, or press **Space** to toggle it.
In the tree column, **Right** opens a branch or moves to its first child. **Left** closes
the branch or moves to its parent. Up, Down, Page Up and Page Down skip hidden rows.

Use `Open(row)`, `Close(row)`, `Toggle(row)`, `HasChildren(row)`, `IsOpen(row)` and
`GetParentRow(row)` with the original row indexes. `TreeColumn(-1)` restores the flat view.
The `GridEzTest` package uses UppHub's `plugin/gtest` and requires a GUI display.

## ReportEz

`ReportEz` is a standalone 600-DPI banded reporting library (`DataSet`, `CtrlLib`, `PdfDraw`)
mirroring U++'s `Report` package. It provides vector band pagination, PDF export, a `DataSet`
adapter (`ReportDataSource`), an expression engine (`ReportFormula`), JSON-serializable banded
templates (`ReportTemplate` / `ReportEngine`), and a print-preview widget (`ReportPreviewCtrl`).
Headless unit tests live in `ReportEzTest` (`plugin/gtest`).
