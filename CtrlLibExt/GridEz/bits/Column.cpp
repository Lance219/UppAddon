#include "../../CtrlLibExt.h"

BEGIN_NAMESPACE_LZ

GridEz::Column& GridEz::Column::Width ( int w )
{
	// Reserve 0xffff for the default width.
	w = Upp::clamp(w, int(DEFAULT_COL_WIDTH), 0xfffe);
	naturalwidth = width = static_cast<uint16>(w);

	return *this;
}

END_NAMESPACE