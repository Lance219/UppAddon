#include "RecordDef.h"
#include <algorithm>

BEGIN_NAMESPACE_LZ

RecordDef& RecordDef::AppendRecordDef(const RecordDef& rhs)
{
	fields.Reserve(fields.GetCount() + rhs.fields.GetCount());
	for(const auto& fld : rhs.fields)
		DoAdd(fld.tid, fld.name, fld.IsNullable());
	PhysicalLayout();
	return *this;
}

int RecordDef::GetFieldIndex(const char* fldName) const
{
	if(!fldName)
		return -1;
	if(!layoutDirty && !nameIndex.IsEmpty()) {
		char stackBuf[FieldDef::max_name_len + 1];
		size_t len = std::strlen(fldName);
		if(len <= FieldDef::max_name_len) {
			for(size_t i = 0; i < len; ++i) {
				unsigned char c = static_cast<unsigned char>(fldName[i]);
				stackBuf[i] = (c >= 'A' && c <= 'Z') ? static_cast<char>(c + ('a' - 'A'))
				                                     : static_cast<char>(c);
			}
			int pos = nameIndex.Find(String(stackBuf, int(len)));
			return pos >= 0 ? nameIndex[pos] : -1;
		}
		return -1; // field names cannot exceed max_name_len
	}
	for(int i = 0; i < fields.GetCount(); ++i) {
		if(StrICmp(fields[i].name, fldName) == 0)
			return i;
	}
	return -1;
}

RecordDef& RecordDef::PhysicalLayout()
{
	const int fc = fields.GetCount();
	Vector<FieldDef*> precdef;
	Vector<int> freebits;

	precdef.Reserve(fc);
	for(int i = 0; i < fc; ++i)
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
		f->start = static_cast<unsigned>(start);
		start += static_cast<int>(f->GetFieldSize());
	}

	start *= 8; // translate to bits
	int j = 0;

	for(int i = 0; i < precdef.GetCount(); ++i) {
		FieldDef* f = precdef[i];
		if(f->IsNullable()) {
			if(j < freebits.GetCount())
				f->nullbit = static_cast<unsigned>(freebits[j++]);
			else
				f->nullbit = static_cast<unsigned>(start++);
		}
		else {
			f->nullbit = unsigned(-1);
		}
		if(f->tid == FT_BIT) {
			if(j < freebits.GetCount())
				f->start = static_cast<unsigned>(freebits[j++]);
			else
				f->start = static_cast<unsigned>(start++);
		}
	}

	// An all-bit record still needs storage, even without a byte-aligned field.
	int bytes = (start + 7) / 8;
	recordSize = (bytes + max_align - 1) / max_align * max_align;

	// Precompute non-trivial constructor/destructor field lists.
	ctorFields.Clear();
	dtorFields.Clear();
	for(int i = 0; i < fc; ++i) {
		const FieldDef& f = fields[i];
		if(f.tid == FT_STRING || f.tid == FT_DATE || f.tid == FT_TIME ||
		   f.tid == FT_BLOB || f.tid == FT_VALUE) {
			ctorFields.Add(SpecialField{{}, f.start, f.tid});
			if(f.tid == FT_STRING || f.tid == FT_BLOB || f.tid == FT_VALUE)
				dtorFields.Add(SpecialField{{}, f.start, f.tid});
		}
	}

	// Build O(1) case-insensitive lookup table for wider schemas.
	nameIndex.Clear();
	if(fc > name_index_threshold) {
		nameIndex.Reserve(fc);
		char stackBuf[FieldDef::max_name_len + 1];
		for(int i = 0; i < fc; ++i) {
			const char* nm = fields[i].name;
			size_t len = std::strlen(nm);
			for(size_t k = 0; k < len; ++k) {
				unsigned char c = static_cast<unsigned char>(nm[k]);
				stackBuf[k] = (c >= 'A' && c <= 'Z') ? static_cast<char>(c + ('a' - 'A'))
				                                     : static_cast<char>(c);
			}
			String key(stackBuf, int(len));
			if(nameIndex.Find(key) < 0)
				nameIndex.Add(std::move(key), i);
		}
	}

	layoutDirty = false;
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
