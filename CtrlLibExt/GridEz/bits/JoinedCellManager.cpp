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

int GridEz::JoinedCellManager::FindRegionContaining(int col, int row) const
{
	for(int i = 0; i < joinedCells.size(); ++i)
		if(joinedCells[i].Contains(col, row))
			return i;
	return -1;
}

bool GridEz::JoinedCellManager::HasMultiRowJoinInRange(int first_row, int last_row) const
{
	for(int i = 0; i < joinedCells.size(); ++i) {
		const Rect& r = joinedCells[i];
		if(r.Height() > 1 && r.top <= last_row && r.bottom > first_row)
			return true;
	}
	return false;
}

void GridEz::JoinedCellManager::RemapSingleRowJoins(const Vector<int>& inv_perm,
                                                     int first_row, int last_row)
{
	bool changed = false;
	for(int i = 0; i < joinedCells.size(); ++i) {
		Rect& r = joinedCells[i];
		if(r.Height() == 1 && r.top >= first_row && r.top <= last_row) {
			int new_top = inv_perm[r.top];
			if(new_top != r.top) {
				r.top = new_top;
				r.bottom = new_top + 1;
				changed = true;
			}
		}
	}
	if(changed) {
		std::sort(joinedCells.begin(), joinedCells.end(), [](const Rect& a, const Rect& b) {
			return a.left != b.left ? a.left < b.left : a.top < b.top;
		});
	}
}


END_NAMESPACE