#include "DataSet.h"

BEGIN_NAMESPACE_LZ

int DataSet::IndexOf(const char* RecordSetName) const
{
	if(!RecordSetName)
		return -1;
	for(int i = 0; i < recordSets.GetCount(); ++i)
		if(StrICmp(RecordSetName, recordSets[i].GetName()) == 0)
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
	Upp::StringBuffer out;
	const int n = recordSets.GetCount();
	if(!pretty) {
		out << "{\"recordsets\":[";
		for(int i = 0; i < n; ++i) {
			if(i > 0)
				out << ',';
			out << recordSets[i].ToJson(false);
		}
		out << "]}";
		return String(out);
	}

	out << "{\n  \"recordsets\": [";
	if(n > 0) {
		out << '\n';
		for(int i = 0; i < n; ++i) {
			String rsJson = recordSets[i].ToJson(true);
			const char* p = rsJson.Begin();
			const char* end = rsJson.End();
			while(p < end) {
				out.Cat("    ", 4);
				const char* nl = static_cast<const char*>(std::memchr(p, '\n', size_t(end - p)));
				if(!nl) {
					out.Cat(p, int(end - p));
					break;
				}
				out.Cat(p, int(nl - p + 1));
				p = nl + 1;
			}
			if(i + 1 < n)
				out << ',';
			out << '\n';
		}
		out << "  ";
	}
	out << "]\n}";
	return String(out);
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
