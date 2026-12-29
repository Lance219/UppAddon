#include "../../CtrlLibExt.h"

namespace lz {

constexpr ptruint max_combined_id =
	(static_cast<ptruint>(1) << (sizeof(ptruint) * 8 - 10)) - 1;

GridEz::Row::~Row()
{
	if(HasRowData())
		delete InfoPtr();
}

int GridEz::Row::DataStorage() const
{
	if(info_raw == 0)
		return DT_NODATA;
	if(info_raw & 1u)
		return (info_raw >> 1) >= 1024 ? DT_EXTERNAL : DT_NODATA;
	if(info_raw & 2u)
		return DT_EXTERNAL;
	return InfoPtr()->data_type;
}

String GridEz::Row::GetText(int col) const
{
	if(HasRowData() && col >= 0 && col < InfoPtr()->cells.GetCount())
		return InfoPtr()->cells[col].GetDataString();
	return String();
}

Value GridEz::Row::GetData(int col) const
{
	if(HasRowData() && col >= 0 && col < InfoPtr()->cells.GetCount())
		return InfoPtr()->cells[col].GetData();
	return Value();
}

int GridEz::Row::Height() const
{
	if(!HasRowData()) {
		int h;
		int64 id;
		GetCombinedDataIdNHeight(id, h);
		return h;
	}
	return InfoPtr()->height;
}

GridEz::Row& GridEz::Row::Height(int h)
{
	if(!HasRowData()) {
		int old_h;
		int64 id;
		GetCombinedDataIdNHeight(id, old_h);
		StoreDataIDAndHeight(id, h);
	}
	else {
		InfoPtr()->height = h;
	}
	return *this;
}

GridEz::Row& GridEz::Row::StoreDataIDAndHeight(int64 dataid, int h)
{
	ASSERT(h >= DEFAULT_ROW_HEIGHT);
	ASSERT(dataid >= -1);

	if(HasRowData()) {
		delete InfoPtr();
		info_raw = 0;
	}

	if(dataid == -1 && h == DEFAULT_ROW_HEIGHT)
		info_raw = 0;
	else if(dataid == -1 && h < 1024)
		info_raw = (ptruint(h) << 1) | 1u;
	else if(dataid >= 0 && h == DEFAULT_ROW_HEIGHT &&
	        uint64(dataid) < (ptruint(1) << (sizeof(ptruint) * 8 - 1)) - 1024)
		info_raw = ((ptruint(dataid) + 1024) << 1) | 1u;
	else if(dataid >= 0 && h >= 0 && h < 256 && uint64(dataid) <= max_combined_id)
		info_raw = (ptruint(h) << (sizeof(ptruint) * 8 - 8)) | (ptruint(dataid) << 2) | 2u;
	else
		SetInfoPtr(RowData::NewFrom(dataid, h));
	return *this;
}

int64 GridEz::Row::RowDataId() const
{
	if(!HasRowData()) {
		int h;
		int64 id;
		GetCombinedDataIdNHeight(id, h);
		return id;
	}
	return InfoPtr()->DataRowId();
}

GridEz::Row& GridEz::Row::RowDataId(int64 id)
{
	if(!HasRowData()) {
		int h;
		int64 oldid;
		GetCombinedDataIdNHeight(oldid, h);
		StoreDataIDAndHeight(id, h);
	}
	else {
		InfoPtr()->DataRowId(id);
	}
	return *this;
}

void GridEz::Row::GetCombinedDataIdNHeight(int64& dataid, int& height) const
{
	ASSERT(!HasRowData());
	if(info_raw == 0) {
		dataid = -1;
		height = DEFAULT_ROW_HEIGHT;
	}
	else if(info_raw & 1u) {
		ptruint v = info_raw >> 1;
		if(v < 1024) {
			dataid = -1;
			height = static_cast<int>(v);
		}
		else {
			dataid = static_cast<int64>(v - 1024);
			height = DEFAULT_ROW_HEIGHT;
		}
	}
	else {
		height = static_cast<int>(info_raw >> (sizeof(ptruint) * 8 - 8));
		dataid = static_cast<int64>((info_raw >> 2) & max_combined_id);
	}
}

CellFormat& GridEz::Row::GetRowFormat()
{
	if(!HasRowData())
		AllocRowFormat();
	return InfoPtr()->rowfmt;
}

void GridEz::Row::AllocRowFormat()
{
	if(!HasRowData()) {
		int64 id;
		int h;
		GetCombinedDataIdNHeight(id, h);
		RowData* rd = new RowData;
		rd->data_type = (id == -1) ? DT_NODATA : DT_EXTERNAL;
		rd->datarowid = id;
		rd->height = h;
		SetInfoPtr(rd);
	}
}

GridEz::Row::RowData* GridEz::Row::RowData::NewFrom(int64 dataid, int height)
{
	RowData* p = new RowData;
	p->data_type = dataid < 0 ? DT_NODATA : DT_EXTERNAL;
	p->datarowid = dataid;
	p->Height(height);
	return p;
}

int64 GridEz::Row::RowData::DataRowId() const
{
	return data_type == DT_EXTERNAL ? datarowid : -1;
}

GridEz::Row::RowData& GridEz::Row::RowData::DataRowId(int64 id)
{
	ASSERT(data_type != DT_LOCAL);
	data_type = id < 0 ? DT_NODATA : DT_EXTERNAL;
	datarowid = id;
	return *this;
}

GridEz::Row::RowData& GridEz::Row::RowData::Height(int h)
{
	height = h;
	return *this;
}

} // namespace lz
