#include "DataSet.h"

BEGIN_NAMESPACE_LZ

int DataSet::IndexOf(const char* RecordSetName) const
{
	if(!RecordSetName)
		return -1;
	for(int i = 0; i < recordSets.GetCount(); ++i)
		if(StrICmp(RecordSetName, (*this)[i].GetName()) == 0)
			return i;
	return -1;
}

END_NAMESPACE
