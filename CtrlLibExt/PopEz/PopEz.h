#pragma once

#include "bits/EditKeyValue.h"

BEGIN_NAMESPACE_LZ

struct PopMainEx;

struct PopSlave {
	PopSlave() = default;
	virtual ~PopSlave();

	enum class HintReason : IntOfSize<sizeof(bool)> {
		Show,
		Changed
	};

	struct PopupHint {
		String     text;
		int        sel_start = 0;
		int        sel_end = 0;
		HintReason reason = HintReason::Show;
		bool       no_autocompletion = false;

		bool operator==(const PopupHint& h) const
		{
			return text == h.text && sel_start == h.sel_start && sel_end == h.sel_end;
		}
		bool operator!=(const PopupHint& h) const { return !(*this == h); }

		String ToString() const
		{
			return String().Cat() << "Text:" << text << ", sel_start:" << sel_start
			                      << ", sel_end: " << sel_end;
		}
	};

	virtual bool  DoKey(dword key, int repcount);
	virtual int   PrepareData(const PopupHint& hint, String* suffix) = 0;
	virtual Size  GetPreferredSize() const;
	virtual bool  Select() { return true; }
	virtual Ctrl* GetCtrl() = 0;
	virtual void  SetPopupFocused(bool) {}

	const Ctrl* GetCtrl() const { return const_cast<PopSlave&>(*this).GetCtrl(); }

	void SetMainEx(PopMainEx* _main) { main = _main; }

	void ClearMainEx()
	{
		SetMainEx(nullptr);
		Unpop();
	}

	PopMainEx*       GetMainEx() { return main; }
	const PopMainEx* GetMainEx() const { return main; }

	Ctrl*       GetMainCtrl();
	const Ctrl* GetMainCtrl() const { return const_cast<PopSlave&>(*this).GetMainCtrl(); }

	bool IsOpen() const
	{
		const Ctrl* c = GetCtrl();
		return c && c->IsOpen();
	}

	void NegotiateSizePosition(Rect& rect);
	void PopUp(Rect& r);
	void PopUp();
	void Unpop()
	{
		if(Ctrl* c = GetCtrl())
			c->Close();
	}

	inline bool GetAutoPopUp() const;
	inline bool GetAutoComplete() const;
	inline bool GetAutoSelect() const;

	void AddHint(const PopupHint& hint, PopMainEx* main);
	void ProcessHint();

	bool IsCurHintObsolete() const { return hint_count > 1; }
	bool IsCurHintObselete() const { return IsCurHintObsolete(); } // legacy spelling alias

private:
	PopMainEx* main = nullptr;

protected:
	PopupHint hints[2];
	int16     cur_hint_index = 0;
	int16     hint_count = 0;
};

class ListPopBase : public PopSlave, public lz::GridEz {
public:
	ListPopBase();

	Ctrl* GetCtrl() override { return this; }
	void  SetPopupFocused(bool b) override { PaintAsFocused(b); }

	int  PrepareData(const PopupHint& hint, String* suffix) override;
	bool Select() override;
	void LeftDouble(Point p, dword keyflags) override;

	virtual int   GetRowCount() const = 0;
	virtual int   GetColumnCount() const = 0;
	virtual Value GetCellAt(int row, int col) const = 0;

protected:
	int batch_size;
};

class ListPopUp : public ListPopBase {
public:
	void Add(const Vector<Value>& v) { data.Add(Vector<Value>(v, 1)); }

	template <typename... Args>
	void Add(Args&&... params)
	{
		auto& vv = data.Add();
		if constexpr(sizeof...(params) != 0) {
			vv.Reserve(static_cast<int>(sizeof...(params)));
			(vv.Add(std::forward<Args>(params)), ...);
		}
	}

protected:
	int GetRowCount() const override { return data.GetCount(); }
	int GetColumnCount() const override { return data.GetCount() == 0 ? 0 : data[0].GetCount(); }
	Value GetCellAt(int row, int col) const override
	{
		if(row < 0 || row >= data.GetCount() || col < 0 || col >= data[row].GetCount())
			return Null;
		return data[row][col];
	}

	Vector<Vector<Value>> data;
};

class TreeListPopUp : public PopSlave, public Upp::Splitter {
public:
	enum ViewStyle { VS_TreeOnly, VS_ListOnly, VS_TreeList };

	TreeListPopUp();

	Ctrl* GetCtrl() override { return this; }
	void  SetPopupFocused(bool b) override { list.PaintAsFocused(b); }

	TreeListPopUp& SetViewStyle(ViewStyle style);
	TreeListPopUp& SetKeyColumn(int col);
	int            GetKeyColumn() const;

	bool DoKey(dword key, int repcount) override;
	bool Select() override;
	Size GetPreferredSize() const override;
	virtual void RefreshTree() {}

	using Parent = PopSlave;

protected:
	GridEz    list;
	TreeCtrl  tree;
	Ctrl*     fake_focus_ctrl = nullptr;
	String    hint_text;
	ViewStyle view_style = VS_TreeList;
	int       key_col = 0;

	void FakeShiftFocus();
	void TreeWhenLeft();
	void ListLeftDouble();
	void ListWhenLeft();
};

struct PopMainEx {
	PopMainEx() = default;
	virtual ~PopMainEx();

	virtual Ctrl& GetMain() = 0;
	const Ctrl&   GetMain() const { return const_cast<PopMainEx&>(*this).GetMain(); }

	virtual void GetSizePosition(Rect& rt) { rt = Null; }
	virtual void GetPopupHint(PopSlave::PopupHint& hint);
	virtual void AcceptData(const Value& key, const Value&)
	{
		ClearAutoSelectedTyped();
		GetMain().SetData(key);
		WhenSelect();
	}

	void SetAutoSelectedTyped(const String& typed) { auto_selected_typed = typed.ToWString(); }
	void ClearAutoSelectedTyped() { auto_selected_typed.Clear(); }
	bool IsAutoSelected() const { return !auto_selected_typed.IsEmpty(); }

	bool HandleAutoSelectedKey(dword key, int count, PopSlave::PopupHint& hint, bool& send_hint);

	virtual void AcceptSuffix(const PopSlave::PopupHint& hint, String suffix);
	virtual bool UnacceptSuffix();
	virtual void Cancel() {}

	virtual PopMainEx& SetAutoPopUp(bool popup = true) { noautopopup = !popup; return *this; }
	virtual bool       GetAutoPopup() const { return !noautopopup; }

	virtual PopMainEx& SetAutoComplete(bool v = true) { autocomplete = v; return *this; }
	virtual bool       GetAutoComplete() const { return autocomplete; }

	virtual PopMainEx& SetAutoSelect(bool v = true) { noautoselect = !v; return *this; }
	virtual bool       GetAutoSelect() const { return !noautoselect; }

	PopSlave*       GetSlave() { return man; }
	const PopSlave* GetSlave() const { return man; }

	void SetPopSlave(PopSlave* _new)
	{
		if(man == _new)
			return;
		if(man && man->GetMainEx() == this)
			man->ClearMainEx();
		man = _new;
		if(man)
			man->SetMainEx(this);
	}

	void DetachSlave(const PopSlave* s)
	{
		if(man == s)
			man = nullptr;
	}

	Event<> WhenSelect;

protected:
	PopSlave* man = nullptr;
	bool      noautopopup : 1 = false;
	bool      autocomplete : 1 = false;
	bool      noautoselect : 1 = false;
	bool      leaf_only : 1 = false;
	int       len_of_suffix_just_accepted = 0;
	WString   auto_selected_typed;
};

inline bool PopSlave::GetAutoPopUp() const
{
	return GetMainEx() && GetMainEx()->GetAutoPopup();
}

inline bool PopSlave::GetAutoComplete() const
{
	return GetMainEx() && GetMainEx()->GetAutoComplete();
}

inline bool PopSlave::GetAutoSelect() const
{
	return GetMainEx() && GetMainEx()->GetAutoSelect();
}

void WithPopupSetup(Ctrl& c, MultiButtonFrame& frame, PopMainEx& ex);

template <CtrlClass T>
class WithPopup : public T, public PopMainEx {
public:
	using Self   = WithPopup<T>;
	using Parent = T;

	WithPopup() { WithPopupSetup(*this, frame, *this); }

	Ctrl& GetMain() override { return *this; }

	Self& SetButtonStyle(const MultiButton::Style& style)
	{
		frame.SetStyle(style);
		return *this;
	}

	bool Key(dword key, int count) override;

	bool IsPopupOpen() const { return man && man->IsOpen(); }

	bool  LeafOnly() const { return leaf_only; }
	Self& LeafOnly(bool b) { leaf_only = b; return *this; }

	Upp::Gate<dword, int> OnMainKey;

protected:
	void Unpop()
	{
		if(man && man->GetMainCtrl() == this)
			man->Unpop();
	}

	void GotFocus() override
	{
		Parent::GotFocus();
		frame.RefreshFrame();
	}

	void LostFocus() override
	{
		ClearAutoSelectedTyped();
		Unpop();
		Parent::LostFocus();
		frame.RefreshFrame();
	}

	void State(int reason) override
	{
		if(reason == static_cast<int>(Ctrl::POSITION) && IsPopupOpen()) {
			Rect rt;
			man->NegotiateSizePosition(rt);
			man->PopUp(rt);
		}
		else if(!this->IsVisible()) {
			Unpop();
		}
		this->Parent::State(reason);
	}

	MultiButtonFrame frame;
};

template <CtrlClass T>
bool WithPopup<T>::Key(dword key, int count)
{
	if(man) {
		PopSlave::PopupHint hint;
		switch(key) {
		case K_ALT_DOWN:
		case K_ALT_UP:
			ClearAutoSelectedTyped();
			if(IsPopupOpen()) {
				Unpop();
			}
			else {
				hint.reason = PopSlave::HintReason::Show;
				this->GetPopupHint(hint);
				hint.text.Clear();
				man->AddHint(hint, this);
			}
			return true;

		default:
			if(IsPopupOpen() && man->DoKey(key, count))
				return true;
		}

		if(OnMainKey && OnMainKey(key, count))
			return true;

		if(!IsPopupOpen()) {
			bool send_hint = false;
			if(HandleAutoSelectedKey(key, count, hint, send_hint)) {
				if(send_hint && GetAutoPopup())
					man->AddHint(hint, this);
				len_of_suffix_just_accepted = 0;
				return true;
			}
		}

		if((key == K_BACKSPACE && len_of_suffix_just_accepted != 0 && UnacceptSuffix()) ||
		   this->T::Key(key, count)) {
			ClearAutoSelectedTyped();
			hint.reason = PopSlave::HintReason::Changed;
			this->GetPopupHint(hint);
			hint.no_autocompletion = (key == K_BACKSPACE);

			if(IsPopupOpen() || GetAutoPopup())
				man->AddHint(hint, this);

			len_of_suffix_just_accepted = 0;
			return true;
		}
	}

	return (OnMainKey && OnMainKey(key, count)) || this->T::Key(key, count);
}

using EditEz = WithPopup<EditKeyValue>;

END_NAMESPACE
