#include "../../CtrlLibExt.h"

BEGIN_NAMESPACE_LZ

CellCtrl::CellCtrl(Ctrl* c, bool owned)
	: ctrl(c)
{
	if(owned && c)
		owned_ctrl = c;
}

CellCtrl::~CellCtrl()
{
	if(Ctrl* c = ctrl) {
		Unbox(*c);
		c->Remove();
	}
	// owned_ctrl destroys the owned Ctrl automatically if owned.
}

Cell::Cell(String s)
{
	SetCellData(new CellT<String>(std::move(s)));
}

Cell::Cell(lz::StrLiteral text, bool isT)
{
	if(text.get() == nullptr) [[unlikely]] {
		raw = 0;
	}
	else if(ptruint addr = PtrToUInt(text.get()); (addr & 7u) == 0) {
		raw = addr | (isT ? ptruint(2) : ptruint(1));
	}
	else {
		SetCellData(new CellT<String>(text.get(), isT));
	}
}

void Cell::Reset() noexcept
{
	if(raw && GetFlags() == 0)
		delete GetCellData();
	raw = 0;
}

Cell::~Cell()
{
	Reset();
}

const char* Cell::GetDataPChar() const
{
	if(!raw)
		return nullptr;
	switch(GetFlags()) {
	case 1: return reinterpret_cast<const char*>(raw & ~ptruint(3));
	case 2: return t_(reinterpret_cast<const char*>(raw & ~ptruint(3)));
	default: return GetCellData()->GetDataPChar();
	}
}

END_NAMESPACE
