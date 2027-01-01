#pragma once

#include "RecordIndex.h"
#include "RecordSet.h"
#include "RecordView.h"

BEGIN_NAMESPACE_LZ

// Backend-agnostic, read-only local table cache backed by a chunked RecordSet,
// free-list slot reuse, a primary-key index, and an optional delta-loader hook.
//
// Works identically whether backed by PostgreSQL (e.g. triggered via LISTEN/NOTIFY
// or manual refresh) or standalone SQLite3 (e.g. invalidated directly in-process
// after writes, or checked with PRAGMA data_version).
class TableCache {
public:
	using DeltaLoader = Upp::Function<RecordSet(const String& lastSync)>;

	TableCache() = default;

	void Init(RecordDef&& schema, int pkColumn, int deletedColumn = -1)
	{
		if(pkColumn < 0 || pkColumn >= schema.GetFieldCount())
			throw std::out_of_range("Invalid primary key column");
		if(deletedColumn < -1 || deletedColumn >= schema.GetFieldCount())
			throw std::out_of_range("Invalid deleted column");
		Clear();
		data.SetRecordDef(std::move(schema)).PhysicalLayout();
		pkCol = pkColumn;
		delCol = deletedColumn;
		pkIndex.Bind(data, pkCol);
	}

	void Init(const RecordDef& schema, const char* pkField, const char* deletedField = nullptr)
	{
		RecordDef copy(schema);
		int pk = copy.GetFieldIndex(pkField);
		if(pk < 0)
			throw std::out_of_range("Unknown primary key field");
		int del = -1;
		if(deletedField && deletedField[0]) {
			del = copy.GetFieldIndex(deletedField);
			if(del < 0)
				throw std::out_of_range("Unknown deleted field");
		}
		Init(std::move(copy), pk, del);
	}

	void SetLoader(DeltaLoader fn) { loader = std::move(fn); }

	// Mark the cache stale so the next Refresh() reloads (or pulls delta).
	void Invalidate() noexcept { dirty = true; }
	void MarkClean() noexcept { dirty = false; }
	bool IsDirty() const noexcept { return dirty; }

	const String& GetLastSync() const noexcept { return lastSync; }
	void SetLastSync(const String& token) { lastSync = token; }

	// Pulls delta rows via the configured loader callback and applies them.
	// Returns the number of rows processed, or 0 if no loader is set or not dirty.
	int Refresh(bool force = false)
	{
		if(pkCol < 0)
			throw std::logic_error("TableCache is not initialized");
		if(!loader || (!force && !dirty && liveCount > 0))
			return 0;
		RecordSet delta = loader(lastSync);
		int applied = ApplyDelta(delta);
		dirty = false;
		return applied;
	}

	// Applies a batch of inserted/updated/soft-deleted rows matching the cache schema.
	// Returns the number of rows processed.
	int ApplyDelta(const RecordSet& delta)
	{
		if(pkCol < 0)
			throw std::logic_error("TableCache is not initialized");
		const int fc = data.GetFieldCount();
		if(delta.GetFieldCount() != fc)
			throw std::invalid_argument("Delta schema does not match cache schema");
		for(int c = 0; c < fc; ++c) {
			if(delta.GetRecordDef().GetFieldDef(c).GetFieldType() !=
			   data.GetRecordDef().GetFieldDef(c).GetFieldType())
				throw std::invalid_argument("Delta column type does not match cache schema");
		}
		const int n = delta.RecordCount();
		for(int r = 0; r < n; ++r) {
			const RecordSet::ConstRecord src = delta.ConstRow(r);
			if(src[pkCol].IsNull())
				continue;
			Value key;
			src[pkCol].Get(key);

			bool isDeleted = false;
			if(delCol >= 0 && !src[delCol].IsNull()) {
				bool flag = false;
				src[delCol].Get(flag);
				isDeleted = flag;
			}

			if(isDeleted)
				Remove(key);
			else
				UpsertFromRecord(key, src);
		}
		return n;
	}

	// Inserts or updates a row by primary key using a caller-supplied setter.
	// Returns the stable slot index.
	template <class Setter>
	int Upsert(const Value& key, Setter&& setter)
	{
		if(pkCol < 0)
			throw std::logic_error("TableCache is not initialized");
		int slot = pkIndex.Find(key);
		const bool isNew = (slot < 0);
		if(isNew) {
			slot = AllocateSlot();
			pkIndex.Set(key, slot);
		}
		else {
			data.ResetRow(slot);
		}
		try {
			setter(data.Row(slot));
		}
		catch(...) {
			if(isNew) {
				pkIndex.Remove(key);
				data.ResetRow(slot);
				alive[slot] = false;
				freeSlots.Add(slot);
				--liveCount;
			}
			throw;
		}
		return slot;
	}

	// Marks the row dead in O(1) and pushes its slot onto the free list (no memmove).
	bool Remove(const Value& key)
	{
		int slot = pkIndex.Find(key);
		if(slot < 0)
			return false;
		pkIndex.Remove(key);
		if(alive[slot]) {
			alive[slot] = false;
			data.ResetRow(slot);
			freeSlots.Add(slot);
			--liveCount;
		}
		return true;
	}

	int FindSlot(const Value& key) const { return pkIndex.Find(key); }
	bool Contains(const Value& key) const { return pkIndex.Contains(key); }

	bool IsAlive(int slot) const noexcept
	{
		return slot >= 0 && slot < alive.GetCount() && alive[slot];
	}

	RecordSet::Record GetRow(const Value& key)
	{
		int slot = pkIndex.Find(key);
		if(slot < 0)
			throw std::out_of_range("Key not found in TableCache");
		return data.Row(slot);
	}

	RecordSet::ConstRecord GetRow(const Value& key) const
	{
		int slot = pkIndex.Find(key);
		if(slot < 0)
			throw std::out_of_range("Key not found in TableCache");
		return data.ConstRow(slot);
	}

	// Returns a non-destructive RecordView containing only live slot indices.
	RecordView MakeView() const
	{
		RecordView v;
		Vector<int> slots;
		slots.Reserve(liveCount);
		for(int i = 0; i < alive.GetCount(); ++i)
			if(alive[i])
				slots.Add(i);
		v.Bind(data, std::move(slots));
		return v;
	}

	const RecordSet& GetRecordSet() const noexcept { return data; }
	int GetCount() const noexcept { return liveCount; }
	int GetSlotCount() const noexcept { return data.RecordCount(); }
	int GetFreeSlotCount() const noexcept { return freeSlots.GetCount(); }
	bool IsEmpty() const noexcept { return liveCount == 0; }

	void Clear()
	{
		data.Clear();
		pkIndex.Clear();
		alive.Clear();
		freeSlots.Clear();
		liveCount = 0;
		pkCol = -1;
		delCol = -1;
		lastSync.Clear();
		dirty = true;
	}

private:
	int AllocateSlot()
	{
		int slot;
		if(!freeSlots.IsEmpty()) {
			slot = freeSlots.Pop();
			alive[slot] = true;
		}
		else {
			data.AppendRecord();
			slot = data.RecordCount() - 1;
			alive.Add(true);
		}
		++liveCount;
		return slot;
	}

	// Updates in-place without calling ResetRow() to avoid buffer churn on existing rows.
	void UpsertFromRecord(const Value& key, const RecordSet::ConstRecord& src)
	{
		int slot = pkIndex.Find(key);
		const bool isNew = (slot < 0);
		if(isNew) {
			slot = AllocateSlot();
			pkIndex.Set(key, slot);
		}
		try {
			data.CopyRowFrom(slot, src);
		}
		catch(...) {
			if(isNew) {
				pkIndex.Remove(key);
				data.ResetRow(slot);
				alive[slot] = false;
				freeSlots.Add(slot);
				--liveCount;
			}
			throw;
		}
	}

	RecordSet data;
	RecordIndex pkIndex;
	Vector<bool> alive;
	Vector<int> freeSlots;
	int liveCount = 0;
	int pkCol = -1;
	int delCol = -1;
	String lastSync;
	bool dirty = true;
	DeltaLoader loader;
};

END_NAMESPACE
