// Internal header: clips partially visible child Ctrls inside GridEz.
// A Box never owns its contained child; Boxes created by Box() are always heap-owned and freed by Unbox().
namespace _detail {

class Box : public Ctrl {
public:
	Box(Ctrl& c, const Rect& rect, const Rect& visible_rect)
	{
		Hold(c, rect, visible_rect);
	}

	void Unbox()
	{
		if(Ctrl* p = GetParent(); contained && p != nullptr) {
			Ctrl* f = contained->HasFocusDeep() ? Ctrl::GetFocusCtrl() : nullptr;
			p->AddChild(contained, this);
			if(f)
				f->SetFocus();
		}
		contained = nullptr;
		Remove();
	}

	Box& Hold(Ctrl& c, const Rect& rect, const Rect& visible_rect)
	{
		Ctrl* f = c.HasFocusDeep() ? Ctrl::GetFocusCtrl() : nullptr;
		contained = &c;
		if(Ctrl* p = c.GetParent(); p != nullptr)
			p->AddChild(this, contained);
		Add(c);
		SetRects(rect, visible_rect);
		if(f)
			f->SetFocus();
		return *this;
	}

	void SetRects(const Rect& rect, const Rect& visible_rect)
	{
		ASSERT(contained != nullptr);
		SetRect(visible_rect);
		contained->SetRect(rect - visible_rect.TopLeft());
	}

private:
	Ctrl* contained = nullptr;
};

} // namespace _detail

inline bool IsBoxed(Ctrl& c)
{
	Ctrl* p = c.GetParent();
	return p != nullptr && dynamic_cast<_detail::Box*>(p) != nullptr;
}

inline void Box(Ctrl& c, const Rect& rect, const Rect& visible_rect)
{
	ASSERT(c.GetParent() && dynamic_cast<GridEz*>(c.GetParent()) != nullptr);
	One<_detail::Box> b;
	b.Create(c, rect, visible_rect);
	b.Detach(); // Freed when Unbox() is called or the cell Ctrl is destroyed.
}

inline void Unbox(Ctrl& c)
{
	if(IsBoxed(c)) {
		auto* b = static_cast<_detail::Box*>(c.GetParent());
		b->Unbox();
		delete b;
	}
}

inline void CheckBox(Ctrl& c, const Rect& rect, const Rect& visible_rect)
{
	if(IsBoxed(c)) {
		auto* b = static_cast<_detail::Box*>(c.GetParent());
		b->SetRects(rect, visible_rect);
	}
	else {
		Box(c, rect, visible_rect);
	}
}
