#include "../DataSet.h"
#include <algorithm>

BEGIN_NAMESPACE_LZ

RecordDef& RecordDef::AppendRecordDef(const RecordDef& rhs)
{
	for(const auto& fld : rhs.fields) {
		auto& added = Add(fld.name, fld.tid);
		added.SetNullable(fld.IsNullable());
	}
	PhysicalLayout();
	return *this;
}

int RecordDef::GetFieldIndex(const char* fldName) const
{
	if(!fldName)
		return -1;
	for(int i = 0; i < fields.GetCount(); ++i) {
		if(StrICmp(GetField(i).name, fldName) == 0)
			return i;
	}
	return -1;
}

RecordDef& RecordDef::PhysicalLayout()
{
	Vector<FieldDef*> precdef;
	Vector<int> freebits;

	precdef.Reserve(fields.GetCount());
	for(int i = 0; i < fields.GetCount(); ++i)
		precdef.Add(&fields[i]);

	if(precdef.GetCount() > 1) {
		std::stable_sort(precdef.begin(), precdef.end(),
			[](const FieldDef* a, const FieldDef* b) {
				return a->GetFieldSize() > b->GetFieldSize();
			});
	}

	int start = 0;
	int max_align = 1;

	for(int i = 0; i < precdef.GetCount() && precdef[i]->tid != FT_BIT; ++i) {
		FieldDef* f = precdef[i];
		int align = static_cast<int>(f->TypeAlign());
		if(align > max_align)
			max_align = align;
		ASSERT_(align != 0, "align should not be 0!");

		int padding = (align - start % align) % align;
		for(int j = 0; j < padding * 8; ++j)
			freebits.Add(start * 8 + j);

		start += padding;
		f->start = start;
		start += static_cast<int>(f->GetFieldSize());
	}

	start *= 8; // translate to bits
	int j = 0;

	for(int i = 0; i < precdef.GetCount(); ++i) {
		FieldDef* f = precdef[i];
		if(f->IsNullable()) {
			if(j < freebits.GetCount())
				f->nullbit = freebits[j++];
			else
				f->nullbit = start++;
		}
		if(f->tid == FT_BIT) {
			if(j < freebits.GetCount())
				f->start = freebits[j++];
			else
				f->start = start++;
		}
	}

	// An all-bit record still needs storage, even without a byte-aligned field.
	int bytes = (start + 7) / 8;
	recordSize = (bytes + max_align - 1) / max_align * max_align;
	return *this;
}

String RecordDef::ToString() const
{
	String s;
	s << "RecordDef Record Size:" << GetRecordSize() << "\n";
	for(int i = 0; i < fields.GetCount(); ++i) {
		const FieldDef& f = fields[i];
		s << "\tName: " << f.name << " Type:" << TypeName(f.tid) << "("
		  << static_cast<int>(f.tid) << ") Start: " << f.start << "\n";
	}
	return s;
}

END_NAMESPACE
