#include "../../CtrlLibExt.h"

BEGIN_NAMESPACE_LZ

void GridEz::JoinedCellManager::Add(int leftCol, int topRow, int rightCol, int btmRow)
{
	Rect r(leftCol, topRow, rightCol, btmRow);
	int insertion_point = -1;

	int j = 0;
	for(int i = 0; i < joinedCells.size(); ++i) {
		if(!r.Intersects(joinedCells[i])) {
			if(insertion_point==-1 &&
				(r.left < joinedCells[i].left ||
					(r.left==joinedCells[i].left && r.top < joinedCells[i].top)
				)
			){
				insertion_point = j;
			}
			if(i != j)
				joinedCells[j] = joinedCells[i];
			++j;
			
		}
	}
	
	joinedCells.SetCount(j);
	if(insertion_point==-1)
		joinedCells.Add(r);
	else
		joinedCells.Insert(insertion_point, r);
}

bool GridEz::JoinedCellManager::RemoveRegionContainsCell(int col, int row)
{
	for(int i = 0; i < joinedCells.size(); ++i)
		if(joinedCells[i].Contains(col, row))
		{
			joinedCells.Remove(i);
			return true;
		}
	return false;
}

void GridEz::JoinedCellManager::RemoveRows(int row, int count)
{
	if(count <= 0)
		return;
	int end = row + count;
	auto map_row = [&](int y) {
		if(y <= row)
			return y;
		if(y >= end)
			return y - count;
		return row;
	};

	int j = 0;
	for(int i = 0; i < joinedCells.size(); ++i) {
		Rect r = joinedCells[i];
		r.top = map_row(r.top);
		r.bottom = map_row(r.bottom);
		if(r.top < r.bottom && (r.Width() > 1 || r.Height() > 1)) {
			joinedCells[j] = r;
			++j;
		}
	}
	joinedCells.SetCount(j);
}


END_NAMESPACE