
#include "FieldValue.h"

class RecordSet
{
	public:
		class RecordSetNField; // for method chaining.
		class Iterator;
		class Record;
		using FieldValue = FieldDef::FieldValue;

		RecordSet()
				: recordCount ( 0 ), capacity ( 0 ), curRecord ( 0 )
		{
			name[0] = '\0';
		}

		RecordSet ( RecordDef && recordDef )
				: recordDef ( std::move ( recordDef ) ),
				recordCount ( 0 ), capacity ( 0 ), curRecord ( 0 )
		{
			name[0] = '\0';
		}

		RecordSet(RecordSet&& rs) noexcept
			: recordDef(std::move(rs.recordDef)), chunks(std::move(rs.chunks)),
			  recordCount(rs.recordCount), capacity(rs.capacity), curRecord(rs.curRecord)
		{
			SetName(rs.GetName());
			rs.chunks.Clear();
			rs.recordCount = rs.capacity = rs.curRecord = 0;
			rs.name[0] = 0;
		}

		RecordSet& operator=(RecordSet&& rs) noexcept
		{
			if(this != &rs) {
				DestroyRows(0, recordCount);
				FreeChunks();
				recordDef = std::move(rs.recordDef);
				chunks = std::move(rs.chunks);
				recordCount = rs.recordCount;
				capacity = rs.capacity;
				curRecord = rs.curRecord;
				SetName(rs.GetName());
				rs.chunks.Clear();
				rs.recordCount = rs.capacity = rs.curRecord = 0;
				rs.name[0] = '\0';
			}
			return *this;
		}

		RecordSet& SetName(const char *s)
		{
			if(s != name)
				snprintf(name, sizeof(name), "%.*s", int(max_name_len), s ? s : "");
			return *this;
		}

		const char * GetName() const
		{
			return name;
		}

		const char * GetRowBase ( size_t row ) const
		{
			const size_t ci = row >> rows_per_chunk_shift;
			if(ci >= size_t(chunks.GetCount()))
				return nullptr;
			return chunks[int(ci)] + (row & rows_per_chunk_mask) * size_t(RecordSize());
		}

		auto GetFieldIndex(const char * fldName)const
		{
			return recordDef.GetFieldIndex(fldName);
		}

		auto GetFieldCount() const
		{
			return recordDef.GetFieldCount();
		}

		String ToString() const
		{
			String s;

			if ( recordDef.GetFieldCount() == 0 )
				return s;
			
			s << GetName() <<"\n";

			for ( int i = 0; i < GetFieldCount(); ++i )
			{
				if ( i != 0 )
					s << '\t';

				s << recordDef.GetFieldDef ( i ).GetFieldName() << '('
				<< TypeName ( recordDef.GetFieldDef ( i ).GetFieldType() ) << ')';
			}

			s << "\n---------------------------------\n";

			for ( int i = 0; i < RecordCount(); ++i )
			{
				for ( int j = 0; j < recordDef.GetFieldCount(); ++j )
				{
					String t;

					if ( j != 0 )
						s << '\t';

					s << const_cast<RecordSet&> ( *this ) ( i, j ).Get ( t );
				}

				s << '\n';
			}

			return s;
		}

		Upp::Value ToJsonValue() const;
		String     ToJson(bool pretty = false) const;
		bool       FromJsonValue(const Upp::Value& v, String* err = nullptr);
		bool       FromJson(const String& json, String* err = nullptr);

		void Clear();

		~RecordSet();

		const RecordDef& GetRecordDef() const
		{
			return recordDef;
		}

		RecordSet& SetRecordDef ( const RecordDef& rdf );
		RecordSet& SetRecordDef ( RecordDef && rdf );
		RecordSet& AppendRecordDef ( const RecordDef& rdf );
		RecordSet& Reserve ( size_t count );


		template <class T>
		RecordSetNField AddField ( const char * fieldname );

		RecordSetNField AddField ( const char * fieldname, FieldTypeId id );

		RecordSet& PhysicalLayout()
		{
			if(recordCount)
				throw std::logic_error("Cannot change a populated record layout");
			ResetEmptyStorage();
			recordDef.PhysicalLayout();
			return *this;
		}

		Iterator begin() const;
		Iterator Begin() const;
		Iterator end() const;
		Iterator End() const;

		void Sort ( const Vector<int>& fields );
		void Sort ( const char * sortby)
		{
			Sort(ParseSortBy(sortby));
		}
//		template <typename...Ts>
//		void Sort(Ts... args)
//		{
//			Vector<int> by;
//			if constexpr(sizeof...(args)>=1){
//				GetSortBy(by, std::forward<Ts>(args)...);
//			}
//			Sort(by);
//		}

		RecordSet& Erase ( int i );
		RecordSet& Erase ( int i, int j );
		RecordSet& Erase ( const Vector<int>& i );
		RecordSet& EraseAll();

		// will position cursor to the newly appended row so
		// that it can be modified conveniently
		//
		RecordSet& Append()
		{
			return AppendRecord();
		}

		RecordSet& AppendRecord();

		void First()
		{
			curRecord = 0;
		}

		void Last()
		{
			curRecord = recordCount ? recordCount - 1 : 0;
		}

		void Next()
		{
			if ( !Eof() )[[likely]]
				++curRecord;
		}

		void Prev()
		{
			if ( !Bof() )[[likely]]
				--curRecord;
		}

		void Goto ( int recNo )
		{
			if ( recNo > recordCount )[[unlikely]]
				recNo = recordCount;

			curRecord = recNo < -1 ? -1 : recNo;
		}

		bool Eof() const
		{
			return curRecord >= recordCount;
		}

		bool Bof() const
		{
			return curRecord == -1;
		}

		bool IsEmpty() const
		{
			return recordCount == 0;
		}

		int RecordCount() const
		{
			return recordCount;
		}

		int RecordNo() const noexcept
		{
			return curRecord;
		}

		int RecordSize() const noexcept
		{
			return GetRecordDef().GetRecordSize();
		}

		int GetCount() const noexcept
		{
			return recordCount;
		}

		Record operator[] ( int i );

		const Record operator[] ( int i ) const;

		FieldValue operator() ( int fieldIndex )
		{
			return (*this)(curRecord, fieldIndex);
		}

		FieldValue operator[] ( const char* fieldName )
		{
			if(int i = GetFieldIndex ( fieldName ); i!=-1)[[likely]]
			{
				return this->operator() ( i );
			}else{
				char msg[100];
				snprintf(msg, sizeof msg,"{%s} not present in the RecordDef", fieldName);
				throw std::runtime_error(msg);
			}
		}

		FieldValue operator() ( const char* fieldName )
		{
			return ( *this ) [fieldName];
		}

		FieldValue operator() ( size_t row, size_t col )
		{
			if(row >= size_t(recordCount) || col >= size_t(GetFieldCount()))
				throw std::out_of_range("Invalid record or field index");
			return FieldValue ( &GetRecordDef().GetFieldDef ( ( int ) col ),
								const_cast<char*> ( GetRowBase ( row ) )
							  );
		}

		FieldValue operator() ( size_t row, int col )
		{
			return ( *this ) ( row, ( size_t ) col );
		}

		FieldValue operator() ( int row, int col )
		{
			return ( *this ) ( ( size_t ) row, ( size_t ) col );
		}

		FieldValue operator() ( size_t row, const char *fldname )
		{
			int col = GetFieldIndex(fldname);
			if(col < 0)
				throw std::out_of_range("Unknown record set field");
			return (*this)(row, col);
		}


		static constexpr size_t max_name_len = 31;
		static constexpr size_t rows_per_chunk_shift = 8; // 256 rows per chunk
		static constexpr size_t rows_per_chunk = size_t(1) << rows_per_chunk_shift;
		static constexpr size_t rows_per_chunk_mask = rows_per_chunk - 1;

		static void DoSwapRecord ( Iterator i, Iterator j );
		static int CompareRecords ( const Record& lhs, const Record& rhs, const Vector<int>& by );
		Vector<int> ParseSortBy ( const char* sortby ) const;

		// Exposed for RecordSet::Iterator and internal helpers.
		int GetCapacity() const noexcept { return capacity; }
		int GetChunkCount() const noexcept { return chunks.GetCount(); }

		// Resets an existing row slot to freshly constructed default/NULL state.
		void ResetRow(int row);

	protected:
		RecordDef recordDef;
		Vector<char*> chunks;
		char   name[max_name_len + 1];
		int recordCount;
		int capacity;
		int curRecord;

	private:
		RecordSet(const RecordSet&) = delete;
		RecordSet& operator=(const RecordSet& rhs) = delete;

		void ConstructRow(char* base);
		void DestroyRows(int first, int end);
		void FreeChunks();
		void ResetEmptyStorage();
		char* GetRowBaseMutable(size_t row) const { return const_cast<char*>(GetRowBase(row)); }


	public:

};

#include "RecordSetNField.hpp"
#include "RecordSetReferenceIterator.hpp"

template <class T>
inline RecordSet::RecordSetNField RecordSet::AddField ( const char * fieldname )
{
	if ( recordCount != 0 )
		throw std::runtime_error ( "RecordDef not expected to be resized after populated" );

	return RecordSetNField(*this, recordDef.Add<T> ( fieldname ) );
}

inline RecordSet::RecordSetNField RecordSet::AddField ( const char * fieldname, FieldTypeId id )
{
	if ( recordCount != 0 )
		throw std::runtime_error ( "RecordDef not expected to be changed after being populated" );

	return RecordSetNField{*this, recordDef.Add ( fieldname, id )};
}


inline RecordSet::Iterator RecordSet::begin() const
{
	return Begin();
}

inline RecordSet::Iterator RecordSet::Begin() const
{
	return Iterator ( this, 0 );
}

inline RecordSet::Iterator RecordSet::end() const
{
	return End();
}

inline RecordSet::Iterator RecordSet::End() const
{
	return Iterator ( this, recordCount );
}

inline RecordSet::Record RecordSet::operator[] ( int i )
{
	if(i < 0 || i >= recordCount)
		throw std::out_of_range("Invalid record index");
	return Record ( &recordDef, const_cast<char*> ( GetRowBase ( i ) ) );
}

inline const RecordSet::Record RecordSet::operator[] ( int i ) const
{
	return const_cast<RecordSet&> ( *this ) [i];
}


// not intended for bit fields
inline const char * FieldDef::FieldValue::location() const
{
	ASSERT(fldDef->tid != FT_BIT);
	return ( const char* ) base + fldDef->start;
}

inline bool FieldDef::FieldValue::IsNull() const
{
//	RLOG("In FieldValue::IsNull()");
	return  fldDef->FieldIsNull ( base );
}

inline void FieldDef::FieldValue::MarkAsSet()
{
	const_cast<FieldDef&> (
		*fldDef
	).MarkAsSet ( base );
}

inline void FieldDef::FieldValue::MarkAsNotSet()
{
	const_cast<FieldDef&> (
		*fldDef
	).MarkAsNotSet ( base );
}



namespace
{
	template <class T>
	struct BitRet {
		static inline const T& cast(const void* p)
		{
			return *static_cast<const T*>(p);
		}
	};

	template <>
	struct BitRet<bit> {
		static inline bool cast(const void* p)
		{
			return p != nullptr;
		}
	};
}

template <class T>
inline typename ConstReturn<T>::type FieldDef::FieldValue::Get() const
{
#ifdef _DEBUG
	auto id = Type2Id<lz::TrimIntegral<T>>::id;
	if(fldDef->tid != id) {
		String s;
		s << __FILE__ << ':' << __LINE__ << "[DataSet][" << fldDef->name
		  << "] using data type " << TypeName(fldDef->tid) << " as type "
		  << TypeName(id) << " is not safe. Please double check!";
		LOG(s);
	}
	ASSERT(fldDef->tid == id);
#endif
	return BitRet<T>::cast(DoGet());
}


Upp::String SqlFieldValue (FieldDef::FieldValue v );

//END_UPP_NAMESPACE

