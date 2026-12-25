#include "../../CtrlLibExt.h"

namespace lz{

constexpr lz::ptruint max_combined_id =
	( static_cast<lz::ptruint> ( 1 ) << ( sizeof ( void* ) * 8 - 10 ) )
	- 1;
GridEz::Row::~Row()
{
	if ( ( lz::AsInt ( info ) & 3 ) == 0 )
		delete info;
}

int  GridEz::Row::DataStorage() const
{
	if ( lz::AsInt ( info ) == 0 )
		return DT_NODATA;

	if(lz::AsUInt(info) & 1)
		return (lz::AsUInt(info) >> 1) >= 1024 ? DT_EXTERNAL : DT_NODATA;
	if(lz::AsUInt(info) & 2)
		return DT_EXTERNAL;

	return info->data_type;
}

String GridEz::Row::GetText ( int col ) const
{
	if ( info && ( lz::AsInt ( info ) &3 ) == 0 && col >= 0 && col < info->cells.GetCount() )
	{
		return info->cells[col].GetDataString();
	}

	return String();
}

Value GridEz::Row::GetData ( int col ) const
{
	if ( info && ( lz::AsInt ( info ) &3 ) == 0 && col >= 0 && col < info->cells.GetCount() )
	{
		return info->cells[col].GetData();
	}

	return String();
}


int GridEz::Row::Height() const
{
	int h;

	if ( !HasRowData() )
	{
		int64 id;
		GetCombinedDataIdNHeight ( id, h );
	}

	else
		h = info->height;

	return h;
}

GridEz::Row& GridEz::Row::Height ( int h )
{
	if ( !HasRowData() )
	{
		int _h;
		int64 id;
		GetCombinedDataIdNHeight ( id, _h );
		StoreDataIDAndHeight ( id, h );
	}

	else
		info->height = h;

	return *this;
}

GridEz::Row& GridEz::Row::StoreDataIDAndHeight ( int64 dataid, int h )
{

	using namespace lz;
	ASSERT ( h >= DEFAULT_ROW_HEIGHT );
	ASSERT ( dataid >= -1 );

	// Packed rows use the low bit for a single value, or the low two bits
	// for a combined external id and height. Larger values use RowData.
	if(dataid == -1 && h == DEFAULT_ROW_HEIGHT)
		info = nullptr;
	else if(dataid == -1 && h < 1024)
		AsUInt(info) = (ptruint(h) << 1) | 1;
	else if(dataid >= 0 && h == DEFAULT_ROW_HEIGHT &&
	        uint64(dataid) < (ptruint(1) << (sizeof(info) * 8 - 1)) - 1024)
		AsUInt(info) = ((ptruint(dataid) + 1024) << 1) | 1;
	else if(dataid >= 0 && h >= 0 && h < 256 && uint64(dataid) <= max_combined_id)
		AsUInt(info) = (ptruint(h) << (sizeof(info) * 8 - 8)) | (ptruint(dataid) << 2) | 2;
	else
		info = RowData::NewFrom(dataid, h);
	return *this;
}

int64 GridEz::Row::RowDataId() const
{
	if ( !HasRowData() )
	{
		int h;
		int64 id;
		GetCombinedDataIdNHeight ( id, h );
		return id;
	}

	return info->DataRowId();
}

GridEz::Row& GridEz::Row::RowDataId ( int64 id )
{
	if ( !HasRowData() )
	{
		int h;
		int64 oldid;
		GetCombinedDataIdNHeight ( oldid, h );
		StoreDataIDAndHeight ( id, h );

	}

	else
		info->DataRowId ( id );

	return *this;
}

void GridEz::Row::GetCombinedDataIdNHeight ( int64& dataid, int& height ) const
{
	ASSERT ( !HasRowData() );

	if ( info == nullptr )
		dataid = -1, height = DEFAULT_ROW_HEIGHT;
	else
		if ( lz::AsInt ( info ) & 1 ) // LSB is set, either dataid or height
		{
			lz::ptruint v = lz::AsUInt ( info ) >> 1;

			if ( v < 1024 )
				dataid = -1, height = static_cast<int> ( v );
			else
				dataid = v - 1024, height = DEFAULT_ROW_HEIGHT;
		}

		else
		{
			height = static_cast<int> ( lz::AsUInt ( info ) >> ( sizeof ( info ) * 8 - 8 ) );
			dataid = ( lz::AsUInt ( info ) >> 2 ) & max_combined_id;
		}
}

CellFormat& GridEz::Row::GetRowFormat()
{
        if(!HasRowData())
        {
                AllocRowFormat();
        }
        return info->rowfmt;
}


void GridEz::Row::AllocRowFormat()
{
	if ( !HasRowData() )
	{
		int64 id;
		int h;

		GetCombinedDataIdNHeight ( id, h );
		info = new RowData;
		info->data_type = ( id == -1 ) ? DT_NODATA : DT_EXTERNAL;
		info->datarowid = id;
		info->height = h;
	}
}


namespace
{
//	typedef GridEz::Row::RowData RowData;
//	// empty base class optimization doesn't work here, manually construct structs
//
//	struct fff: public RowData
//	{
//		int64 rowdataid;
//	};
//
//	struct tff: public RowData
//	{
//		void *data;
//	};
//
//	struct ftf: public RowData
//	{
//		void*	cellfmts;
//		CellFormat rowfmt;
//		int64 rowdataid;
//	};
//
//	struct ttf: public RowData
//	{
//		void *data;
//		void*	cellfmts;
//		CellFormat rowfmt;
//	};
//
//	struct fft: public RowData
//	{
//		void*	cellfmts;
//		int64 rowdataid;
//	};
//
//	struct tft: public RowData
//	{
//		void *data;
//		void *cellfmts;
//	};
//
//	struct ftt: public RowData
//	{
//		void* cellfmts;
//		CellFormat rowfmt;
//		int64 rowdataid;
//	};
//
//	struct ttt: public RowData
//	{
//		void *data;
//		void *cellfmts;
//		CellFormat rowfmt;
//	};
}


GridEz::Row::RowData::~RowData()
{
}



//size_t	GridEz::Row::RowData::ActualSize ( bool local_data, bool rowfmt, bool cellfmt )
//{
//	static size_t sz[] =
//	{
//		sizeof ( fff ),
//		sizeof ( tff ),
//		sizeof ( ftf ),
//		sizeof ( ttf ),
//		sizeof ( fft ),
//		sizeof ( tft ),
//		sizeof ( ftt ),
//		sizeof ( ttt )
//	};
//	return sz[ int ( local_data ) | ( int ( rowfmt ) <<1 ) | ( int ( rowfmt ) <<1 ) ];
//}

GridEz::Row::RowData*	GridEz::Row::RowData::NewFrom ( int64 dataid, int height )
{
	RowData* p = new RowData;
	p->data_type = dataid < 0 ? DT_NODATA : DT_EXTERNAL;
	p->datarowid = dataid;
	p->Height ( height );
	return p;
}

int64      GridEz::Row::RowData::DataRowId() const
{
	return this->data_type == DT_EXTERNAL ? datarowid : -1;
}


GridEz::Row::RowData&	GridEz::Row::RowData::DataRowId ( int64 id )
{
	ASSERT(data_type != DT_LOCAL);
	data_type = id < 0 ? DT_NODATA : DT_EXTERNAL;
	this->datarowid = id;
	return *this;
}

GridEz::Row::RowData&	GridEz::Row::RowData::Height ( int height )
{
	this->height = height;
	return *this;
}

CellFormat& GridEz::Row::RowData::RowFormat()
{
	return rowfmt;
}


END_NAMESPACE
