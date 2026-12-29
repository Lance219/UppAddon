#include "../CtrlLibExt.h"

BEGIN_NAMESPACE_LZ

using namespace Upp;

PopSlave::~PopSlave()
{
	Upp::KillTimeCallback(this);
	if(main) {
		main->DetachSlave(this);
		main = nullptr;
	}
}

PopMainEx::~PopMainEx()
{
	if(man && man->GetMainEx() == this)
		man->SetMainEx(nullptr);
	man = nullptr;
}

Size PopSlave::GetPreferredSize() const
{
	Rect wa = Ctrl::GetPrimaryWorkArea();
	return wa.GetSize() / 5;
}

void PopSlave::PopUp(Rect& r)
{
	Ctrl* c = GetCtrl();
	if(!c)
		return;
	c->SetRect(r);
	PopUp();
}

void PopSlave::PopUp()
{
	Ctrl* c = GetCtrl();
	if(!c)
		return;
	SetPopupFocused(true);
	if(!c->IsOpen() && GetMainEx() != nullptr)
		c->PopUp(&GetMainEx()->GetMain(), true, false, true, true);
}

void PopSlave::AddHint(const PopupHint& hint, PopMainEx* ex)
{
	switch(hint_count) {
	case 0:
		hints[0] = hint;
		cur_hint_index = 0;
		++hint_count;
		Upp::PostCallback([this] { ProcessHint(); }, this);
		break;

	case 1:
		++hint_count;
		[[fallthrough]];

	case 2:
		hints[cur_hint_index == 0 ? 1 : 0] = hint;
		break;
	}
	SetMainEx(ex);
}

void PopSlave::ProcessHint()
{
	ASSERT(unsigned(cur_hint_index) < 2);
	ASSERT(unsigned(hint_count - 1) < 2);
	PopupHint& hint = hints[cur_hint_index];

	if(hint.reason != HintReason::Show && !IsOpen() && !GetAutoPopUp()) {
		Ctrl::ProcessEvents();
		if(--hint_count == 1) {
			cur_hint_index = (cur_hint_index == 1) ? 0 : 1;
			Upp::PostCallback([this] { ProcessHint(); }, this);
		}
		return;
	}

	String suffix;
	bool autocomplete = !hint.no_autocompletion && GetAutoComplete();
	int rcnt = PrepareData(hints[cur_hint_index], autocomplete ? &suffix : nullptr);

	Ctrl::ProcessEvents();

	if(--hint_count == 1) {
		cur_hint_index = (cur_hint_index == 1) ? 0 : 1;
		Upp::PostCallback([this] { ProcessHint(); }, this);
		return;
	}

	ASSERT_(hint_count == 0, "PopSlave::ProcessHint()---hint_count expected to be 0");
	if(!GetMainEx()) {
		Unpop();
		return;
	}

	switch(rcnt) {
	case 0:
		Unpop();
		return;

	case 1:
		if(GetAutoSelect() && !hint.no_autocompletion) {
			Upp::BeepExclamation();
			if(Select() && GetMainEx()) {
				if(hint.reason == HintReason::Changed && !hint.text.IsEmpty())
					GetMainEx()->SetAutoSelectedTyped(hint.text);
				else
					GetMainEx()->ClearAutoSelectedTyped();
			}
			Unpop();
			return;
		}
		break;
	}

	Rect rt;
	NegotiateSizePosition(rt);
	PopUp(rt);

	if(autocomplete && GetMainEx())
		GetMainEx()->AcceptSuffix(hint, suffix);
}

void PopSlave::NegotiateSizePosition(Rect& rt)
{
	if(!GetMainEx()) {
		rt = Null;
		return;
	}

	GetMainEx()->GetSizePosition(rt);

	if(IsNull(rt)) {
		Size prefer = GetPreferredSize();
		Rect inner = GetMainEx()->GetMain().GetScreenRect();
		Rect outer = Ctrl::GetWorkArea(inner.TopLeft());
		if(outer.IsEmpty())
			outer = Ctrl::GetPrimaryWorkArea();

		++outer.left;
		++outer.top;
		--outer.right;
		--outer.bottom;
		--inner.left;
		--inner.top;
		++inner.right;
		++inner.bottom;

		if(outer.bottom - inner.bottom >= prefer.cy) {
			rt.left = inner.left;
			rt.right = rt.left + prefer.cx;
			rt.top = inner.bottom;
			rt.bottom = rt.top + prefer.cy;
			if(rt.right > outer.right) {
				rt.right = outer.right;
				rt.left = max(outer.left, rt.right - prefer.cx);
			}
		}
		else if(inner.top - outer.top >= prefer.cy) {
			rt.left = inner.left;
			rt.right = rt.left + prefer.cx;
			rt.bottom = inner.top;
			rt.top = rt.bottom - prefer.cy;
			if(rt.right > outer.right) {
				rt.right = outer.right;
				rt.left = max(outer.left, rt.right - prefer.cx);
			}
		}
		else if(outer.right - inner.right >= prefer.cx) {
			rt.left = inner.right;
			rt.right = rt.left + prefer.cx;
			rt.top = inner.top;
			rt.bottom = rt.top + prefer.cy;
			if(rt.bottom > outer.bottom) {
				rt.bottom = outer.bottom;
				rt.top = max(outer.top, rt.bottom - prefer.cy);
			}
		}
		else if(inner.left - outer.left >= prefer.cx) {
			rt.right = inner.left;
			rt.left = rt.right - prefer.cx;
			rt.top = inner.top;
			rt.bottom = rt.top + prefer.cy;
			if(rt.bottom > outer.bottom) {
				rt.bottom = outer.bottom;
				rt.top = max(outer.top, rt.bottom - prefer.cy);
			}
		}
		else {
			if(inner.top - outer.top > outer.bottom - inner.bottom) {
				rt.top = outer.top;
				rt.bottom = inner.top;
			}
			else {
				rt.top = inner.bottom;
				rt.bottom = outer.bottom;
			}
			rt.left = inner.left;
			rt.right = rt.left + prefer.cx;
			if(rt.right > outer.right) {
				rt.right = outer.right;
				rt.left = max(outer.left, rt.right - prefer.cx);
			}
		}
	}
}

Ctrl* PopSlave::GetMainCtrl()
{
	return GetMainEx() ? (&GetMainEx()->GetMain()) : nullptr;
}

bool PopSlave::DoKey(dword key, int repcount)
{
	switch(key) {
	case K_ENTER:
		if(Select())
			Unpop();
		return true;

	case K_ESCAPE:
		if(GetMainEx())
			GetMainEx()->Cancel();
		Unpop();
		return true;

	case K_UP:
	case K_DOWN:
	case K_PAGEUP:
	case K_PAGEDOWN:
		return GetCtrl() ? GetCtrl()->Key(key, repcount) : false;
	}
	return false;
}

ListPopBase::ListPopBase()
	: batch_size(200)
{
	NoWantFocus();
}

void ListPopBase::LeftDouble(Point p, dword keyflags)
{
	GridEz::LeftDouble(p, keyflags);
	DoKey(K_ENTER, 1);
}

static int common_prefix_length_i(const char* s1, const char* s2)
{
	int i = 0;
	while(s1[i] != '\0' && s2[i] != '\0' &&
	      ToUpper(static_cast<unsigned char>(s1[i])) == ToUpper(static_cast<unsigned char>(s2[i]))) {
		++i;
	}
	return i;
}

int ListPopBase::PrepareData(const PopupHint& hint, String* suffix)
{
	int rcnt = GetRowCount();
	int ccnt = GetColumnCount();
	String htext = ToUpper(hint.text);

	bool nosuffix = (suffix == nullptr);
	String tmp_suffix;
	Clear(false); // Preserve caller-configured columns.

	for(int i = 0; i < rcnt; ++i) {
		for(int j = 0; j < ccnt; ++j) {
			String s = String().Cat() << GetCellAt(i, j);
			int p = ToUpper(s).Find(htext);
			if(p != -1) {
				Row& r = AddRow();
				for(int k = 0; k < ccnt; ++k)
					r.At(k) = Cell(String().Cat() << GetCellAt(i, k));

				if(!nosuffix) {
					if(tmp_suffix.IsEmpty()) {
						tmp_suffix = s.Mid(p + htext.GetLength());
					}
					else {
						int len = common_prefix_length_i(tmp_suffix, s.Begin() + p + htext.GetLength());
						if(len == 0)
							nosuffix = true;
						else
							tmp_suffix = tmp_suffix.Left(len);
					}
				}
				break;
			}
		}

		if(i % batch_size == 0) {
			Ctrl::ProcessEvents();
			if(IsCurHintObsolete())
				break;
		}
	}

	if(GetCount() != 0)
		SetCursor(0);
	if(!nosuffix && suffix)
		*suffix = tmp_suffix;
	return GetCount();
}

bool ListPopBase::Select()
{
	if(IsCursor() && GetMainEx())
		GetMainEx()->AcceptData(Get(0), GetColumnCount() == 1 ? Get(0) : Get(1));
	return true;
}

TreeListPopUp::TreeListPopUp()
	: fake_focus_ctrl(&list)
	, key_col(0)
{
	Horz(tree, list);
	tree.NoWantFocus();
	list.NoWantFocus();
	list.WhenRowColor = [](int r, Color&, Color& paper, int) {
		if(r % 4 == 3)
			paper = Gray();
	};

	list.WhenLeftDouble = [this](Point&, dword) { ListLeftDouble(); };
	list.WhenLeftClick  = [this](Point&, dword) { ListWhenLeft(); };
	tree.WhenLeftClick  = [this] { TreeWhenLeft(); };

	SetViewStyle(VS_TreeList);
	list.PaintAsFocused(true);
}

Size TreeListPopUp::GetPreferredSize() const
{
	int cx = list.GetTotalCx();
	if(const Ctrl* c = GetMainCtrl())
		cx = max(cx, c->GetRect().Width());
	return Size(cx, list.GetTotalCy());
}

bool TreeListPopUp::DoKey(dword key, int repcount)
{
	switch(key) {
	case K_TAB:
		if(view_style == VS_TreeList) {
			FakeShiftFocus();
			return true;
		}
		return false;

	case K_UP:
	case K_DOWN:
	case K_PAGEUP:
	case K_PAGEDOWN:
		if(fake_focus_ctrl == &list && list.GetCursor() < 0) {
			list.SetCursor((key == K_UP || key == K_PAGEUP)
			                   ? list.GetCount() - list.GetFixedBottomRowCount() - 1
			                   : list.GetFixedTopRowCount());
			if(key != K_PAGEUP && key != K_PAGEDOWN)
				return true;
		}
		if(fake_focus_ctrl && fake_focus_ctrl->Key(key, repcount))
			return true;
		break;
	}
	return Parent::DoKey(key, repcount);
}

TreeListPopUp& TreeListPopUp::SetViewStyle(TreeListPopUp::ViewStyle style)
{
	view_style = style;
	fake_focus_ctrl = &list;
	switch(style) {
	case VS_TreeOnly:
		Zoom(0);
		fake_focus_ctrl = &tree;
		break;
	case VS_ListOnly:
		Zoom(1);
		break;
	default:
		Zoom(-1);
		SetPos(3000);
	}
	return *this;
}

bool TreeListPopUp::Select()
{
	if(GetMainEx() && list.GetCount() != 0) {
		if(!list.IsCursor())
			list.SetCursor(list.GetFixedTopRowCount());
		GetMainEx()->AcceptData(list.Get(GetKeyColumn()), Null);
		return true;
	}
	return false;
}

TreeListPopUp& TreeListPopUp::SetKeyColumn(int col)
{
	key_col = max(0, col);
	return *this;
}

int TreeListPopUp::GetKeyColumn() const { return key_col; }

void TreeListPopUp::FakeShiftFocus()
{
	if(fake_focus_ctrl == &tree) {
		fake_focus_ctrl = &list;
		list.PaintAsFocused(true);
	}
	else {
		fake_focus_ctrl = &tree;
		list.PaintAsFocused(false);
	}
}

void TreeListPopUp::TreeWhenLeft()
{
	fake_focus_ctrl = &tree;
	list.PaintAsFocused(false);
}

void TreeListPopUp::ListWhenLeft()
{
	fake_focus_ctrl = &list;
	list.PaintAsFocused(true);
}

void TreeListPopUp::ListLeftDouble() { DoKey(K_ENTER, 1); }

void PopMainEx::AcceptSuffix(const PopSlave::PopupHint& hint, String suffix)
{
	PopSlave::PopupHint h;
	GetPopupHint(h);
	if(h != hint || suffix.IsEmpty())
		return;

	EditField* d = dynamic_cast<EditField*>(&GetMain());
	if(!d)
		return;

	WString ws = suffix.ToWString();
	len_of_suffix_just_accepted = ws.GetLength();
	d->Insert(h.sel_end, ws);
	d->SetSelection(h.sel_end, h.sel_end + len_of_suffix_just_accepted);
	d->Refresh();
}

bool PopMainEx::UnacceptSuffix()
{
	EditField* e = dynamic_cast<EditField*>(&GetMain());
	if(!e || len_of_suffix_just_accepted <= 0)
		return false;

	int pos = max(0, e->GetLength() - len_of_suffix_just_accepted);
	e->Remove(pos, min(len_of_suffix_just_accepted, e->GetLength() - pos));
	e->CancelSelection();
	e->Refresh();
	len_of_suffix_just_accepted = 0;
	return true;
}

bool PopMainEx::HandleAutoSelectedKey(dword key, int count, PopSlave::PopupHint& hint,
                                      bool& send_hint)
{
	send_hint = false;
	if(auto_selected_typed.IsEmpty())
		return false;

	EditField* e = dynamic_cast<EditField*>(&GetMain());
	if(!e) {
		auto_selected_typed.Clear();
		return false;
	}

	int l = 0, h = 0;
	bool has_sel = e->GetSelection(l, h);
	if(!has_sel || l != 0 || h != e->GetLength()) {
		auto_selected_typed.Clear();
		return false;
	}

	if(key == K_BACKSPACE || key == (K_SHIFT | K_BACKSPACE)) {
		WString next = auto_selected_typed;
		int drop = min(count, next.GetLength());
		next.Trim(next.GetLength() - drop);
		auto_selected_typed.Clear();
		e->SetText(next);
		e->SetSelection(next.GetLength(), next.GetLength());
		hint.reason = PopSlave::HintReason::Changed;
		GetPopupHint(hint);
		hint.no_autocompletion = true;
		send_hint = true;
		return true;
	}

	if((key >= ' ' && key < K_CHAR_LIM) || key == K_SHIFT_SPACE) {
		wchar ch = key == K_SHIFT_SPACE ? ' ' : static_cast<wchar>(key);
		WString candidate = auto_selected_typed;
		for(int i = 0; i < count; ++i)
			candidate.Cat(ch);

		WString display = e->GetText();
		if(ToUpper(display).Find(ToUpper(candidate)) >= 0) {
			auto_selected_typed = candidate;
			return true;
		}

		auto_selected_typed.Clear();
		e->SetText(candidate);
		e->SetSelection(candidate.GetLength(), candidate.GetLength());
		hint.reason = PopSlave::HintReason::Changed;
		GetPopupHint(hint);
		hint.no_autocompletion = false;
		send_hint = true;
		return true;
	}

	if(key == K_ENTER || key == K_ESCAPE || key == K_TAB || key == K_SHIFT_TAB)
		auto_selected_typed.Clear();
	return false;
}

void PopMainEx::GetPopupHint(PopSlave::PopupHint& hint)
{
	hint.text.Clear();
	EditField* e = dynamic_cast<EditField*>(&GetMain());
	if(e) {
		hint.text << e->GetText();
		e->GetSelection(hint.sel_start, hint.sel_end);
		hint.no_autocompletion = false;
	}
}

void WithPopupSetup(Ctrl& c, MultiButtonFrame& frame, PopMainEx& ex)
{
	frame.AddTo(c);
	frame.AddButton().Main() <<= [&] {
		c.SetFocus();
		if(ex.GetSlave()) {
			if(ex.GetSlave()->GetMainEx() != &ex)
				ex.GetSlave()->Unpop();
			c.Key(K_ALT_DOWN, 1);
		}
	};
	frame.NoDisplay()
		.SetStyle(frame.StyleFrame())
		.GetButton(0)
		.SetMonoImage(Grayscale(CtrlsImg::DA()));
}

END_NAMESPACE
