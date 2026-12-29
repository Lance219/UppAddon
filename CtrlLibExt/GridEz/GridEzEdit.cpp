#include "../CtrlLibExt.h"

namespace lz {

void GridEz::PlaceEditCtrl()
{
	if(!IsEditing())
		return;
	const auto& map = CellMap();
	Rect cellrect(map.Left(editcol), map.Top(editrow), map.Right(editcol), map.Bottom(editrow));
	Rect visible = cellrect;
	map.translateRect(cellrect, visible,
	                  IsFixedTopRow(editrow) ? 0 : IsFixedBtmRow(editrow) ? 2 : 1,
	                  IsFixedLeftCol(editcol) ? 0 : IsFixedRightCol(editcol) ? 2 : 1);

	CellFormat fmt(nullptr);
	fmt.Compose(rows[editrow].GetFormat(editcol), cols[editcol], format);
	Rect r(cellrect);
	r.left += fmt.MarginLeft();
	r.right -= fmt.MarginRight();
	r.top += fmt.MarginTop();
	r.bottom -= fmt.MarginBottom();
	if(editcol == treecol && IsTreeRow(editrow))
		r.left += TreeButtonRect(editrow).right;
	r.left += fmt.PaddingLeft();
	r.right -= fmt.PaddingRight();
	r.top += fmt.PaddingTop();
	r.bottom -= fmt.PaddingBottom();

	if(r.IsEmpty() || visible.IsEmpty()) {
		if(IsBoxed(*editctrl))
			Unbox(*editctrl);
		editctrl->SetRect(0, 0, 0, 0);
	}
	else if(cellrect != visible) {
		CheckBox(*editctrl, r, visible);
	}
	else {
		if(IsBoxed(*editctrl))
			Unbox(*editctrl);
		editctrl->SetRect(r);
	}
}

void GridEz::EndEdit()
{
	Ctrl* c = editctrl;
	bool had_focus = c && c->HasFocusDeep();
	editrow = -1;
	editcol = -1;
	editctrl = nullptr;
	if(c) {
		Unbox(*c);
		c->Remove();
	}
	if(had_focus && IsWantFocus())
		SetFocus();
	Refresh();
	if(WhenEndEdit)
		WhenEndEdit();
}

bool GridEz::StartEdit(int row, int col)
{
	if(row < 0 || row >= GetCount() || col < 0 || col >= GetColCount())
		return false;
	if(IsFixedRow(row) || IsFixedCol(col) || cols[col].IsHidden())
		return false;
	if(rows[row].DataStorage() == DT_EXTERNAL || rows[row].GetCell(col).GetCtrl() != nullptr)
		return false;
	if(VisibleAncestor(row) != row)
		return false;

	Ctrl* ctrl = cols[col].Edit();
	if(!ctrl)
		return false;

	if(IsEditing()) {
		if(editrow == row && editcol == col && editctrl == ctrl) {
			ctrl->SetFocus();
			return true;
		}
		if(!AcceptEdit())
			return false;
	}

	if(WhenBeforeEdit && !WhenBeforeEdit(row, col))
		return false;

	currow = row;
	curcol = static_cast<int16>(col);
	if(multiselect && (selected_rows.GetCount() != 1 || selected_rows.Find(row) < 0)) {
		selected_rows.Clear();
		selected_rows.Add(row);
		select_anchor = row;
		if(WhenSelection)
			WhenSelection();
	}
	ScrollInto(row);
	if(!IsFitColumns())
		scrollx.Set(CellMap().col.MakeVisible(col));

	editrow = row;
	editcol = static_cast<int16>(col);
	editctrl = ctrl;

	ctrl->SetData(Get0(row, col));
	ctrl->ClearModify();
	if(!HasChildDeep(ctrl))
		Add(*ctrl);
	PlaceEditCtrl();
	ctrl->Show();
	ctrl->SetFocus();
	if(auto* ef = dynamic_cast<EditField*>(ctrl))
		ef->SelectAll();
	Refresh();
	return true;
}

bool GridEz::AcceptEdit()
{
	if(!IsEditing() || accepting_edit)
		return true;
	struct AcceptGuard {
		GridEz& g;
		~AcceptGuard() { g.accepting_edit = false; }
	};
	accepting_edit = true;
	AcceptGuard guard{*this};
	int r = editrow;
	int c = editcol;
	Ctrl* ctrl = editctrl;
	if(ctrl->IsModified()) {
		Value v = ctrl->GetData();
		if(WhenAcceptEdit) {
			if(!WhenAcceptEdit(r, c, v)) {
				if(IsEditing() && editctrl == ctrl)
					ctrl->SetFocus();
				return false;
			}
		}
		else {
			Set(r, c, v);
		}
		SetModify();
	}
	if(IsEditing() && editrow == r && editcol == c && editctrl == ctrl) {
		ctrl->ClearModify();
		EndEdit();
	}
	return true;
}

void GridEz::CancelEdit()
{
	if(!IsEditing())
		return;
	editctrl->ClearModify();
	EndEdit();
}

bool GridEz::MoveEdit(int direction)
{
	int r = editrow;
	int c = editcol;
	if(!AcceptEdit())
		return false;
	if(r < GetIndexOfFirstNonfixedRow() || r > GetIndexOfLastNonfixedRow())
		return false;
	for(int next = c + direction; next >= 0 && next < GetColCount(); next += direction) {
		if(StartEdit(r, next))
			return true;
	}

	const auto& axis = CellMap().row;
	int first = GetIndexOfFirstNonfixedRow();
	int last = GetIndexOfLastNonfixedRow();
	int target_row = -1;
	for(int nr = r + direction; nr >= first && nr <= last; nr += direction) {
		if(axis.width(nr) > 0) {
			target_row = nr;
			break;
		}
	}
	if(target_row < 0 && direction > 0 && WhenAppendRow) {
		int before = GetCount();
		WhenAppendRow();
		if(GetCount() > before)
			target_row = GetIndexOfLastNonfixedRow();
	}
	if(target_row >= 0) {
		int start_col = direction > 0 ? 0 : GetColCount() - 1;
		for(int nc = start_col; nc >= 0 && nc < GetColCount(); nc += direction) {
			if(StartEdit(target_row, nc))
				return true;
		}
	}
	return false;
}

} // namespace lz
