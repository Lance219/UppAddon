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

Value DataSet::ToJsonValue() const
{
	Upp::ValueArray arr;
	for(int i = 0; i < recordSets.GetCount(); ++i)
		arr.Add(recordSets[i].ToJsonValue());
	Upp::ValueMap root;
	root.Add("recordsets", arr);
	return root;
}

String DataSet::ToJson(bool pretty) const
{
	return Upp::AsJSON(ToJsonValue(), pretty);
}

bool DataSet::FromJsonValue(const Value& v, String* err)
{
	if(err)
		err->Clear();
	if(!IsValueMap(v)) {
		if(err)
			*err = "DataSet JSON must be an object.";
		return false;
	}
	const Upp::ValueMap root(v);
	const int idx = root.Find("recordsets");
	if(idx < 0 || !IsValueArray(root.GetValue(idx))) {
		if(err)
			*err = "DataSet JSON missing 'recordsets' array.";
		return false;
	}
	const Upp::ValueArray arr = root.GetValue(idx);
	DataSet tmp;
	tmp.Reserve(arr.GetCount());
	for(int i = 0; i < arr.GetCount(); ++i) {
		RecordSet rs;
		String rsErr;
		if(!rs.FromJsonValue(arr[i], &rsErr)) {
			if(err)
				*err = Upp::Format("RecordSet[%d]: %s", i, rsErr);
			return false;
		}
		tmp.Add(std::move(rs));
	}
	*this = std::move(tmp);
	return true;
}

bool DataSet::FromJson(const String& json, String* err)
{
	if(err)
		err->Clear();
	Value v = Upp::ParseJSON(json);
	if(IsError(v)) {
		if(err)
			*err = GetErrorText(v);
		return false;
	}
	return FromJsonValue(v, err);
}

END_NAMESPACE
