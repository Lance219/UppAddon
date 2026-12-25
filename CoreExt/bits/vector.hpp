#include "relocatable.hpp"
#include "vcore.hpp"

template <relocatable T/*, class _Alloc  */>
class vector
{
public:
      typedef T					value_type;
      typedef T*				pointer;
      typedef const T*			const_pointer;
      typedef T&				reference;
      typedef const T&			const_reference;
      typedef T*				iterator;
      typedef const T*			const_iterator;
      typedef std::reverse_iterator<const_iterator>	const_reverse_iterator;
      typedef std::reverse_iterator<iterator>		reverse_iterator;
      typedef size_t					size_type;
      typedef ptrdiff_t					difference_type;
//      typedef _Alloc					allocator_type;


public:
	constexpr vector() noexcept = default;
	constexpr vector( size_type count,
	                  const T& value/*,
	                  const _Alloc& alloc = _Alloc()*/ );
	constexpr explicit vector( size_type count/*,
				const _Alloc& alloc = _Alloc()*/ );
	template< class InputIt >
	constexpr vector( InputIt first, InputIt last/*,
	                  const _Alloc& alloc = _Alloc()*/ );
	constexpr vector( const vector& other/*, const _Alloc& alloc*/ ) : vector()
	{
		reserve(other.size());
		for( ; core.used < other.size(); ++core.used){
			new( data()+core.used ) T( other[core.used] );
		}
	}
	constexpr vector(vector&& other) noexcept : core(other.core)
	{
		other.core = {};
	}

//	constexpr vector( vector&& other, const _Alloc& alloc );
	constexpr vector( std::initializer_list<T> init/*,
                  const _Alloc& alloc = _Alloc()*/ );
                  
	constexpr ~vector(){
	   for(uint32 i = 0; i < core.used; ++i)
	   {
	       (*this)[i].~T();
	   }
	   raw_free(core.data);
	}
	
	constexpr reference at( size_type pos ){
		if( pos >= core.used )
			throw std::out_of_range("vector::at(): index out of range");
		return data()[ pos ];
	}
	constexpr const_reference at( size_type pos ) const{
		if(pos >= core.used)
			throw std::out_of_range("vector::at(): index out of range");
		return data()[pos];
	}
	
	constexpr reference operator[]( size_type pos ){
		return data()[pos];
	}
	
	constexpr const_reference operator[]( size_type pos )const{
		return data()[pos];
	}
	
	constexpr reference front(){ return (*this)[0]; }
	constexpr const_reference front()const{ return (*this)[0]; }
	constexpr reference back(){ return (*this)[size()-1]; }
	constexpr const_reference back()const{ return (*this)[size()-1]; }
	
	constexpr T* data() noexcept{ return reinterpret_cast<T*>(core.data); }
	constexpr const T* data()const noexcept{ return reinterpret_cast<T const*>(core.data); }
	
	constexpr iterator begin() noexcept { return data(); }
	constexpr const_iterator begin() const noexcept{ return data(); }
	constexpr const_iterator cbegin() const noexcept{ return data(); }
	constexpr iterator end() noexcept { return core.used ? data() + core.used : data(); }
	constexpr const_iterator end() const noexcept{ return core.used ? data() + core.used : data(); }
	constexpr const_iterator cend() const noexcept{ return core.used ? data() + core.used : data(); }
 
	constexpr reverse_iterator rbegin() noexcept{ return std::reverse_iterator(end()); }
	constexpr const_reverse_iterator rbegin() const noexcept{ return std::reverse_iterator(end());}
	constexpr const_reverse_iterator crbegin() const noexcept{ return rbegin(); }
	constexpr reverse_iterator rend() noexcept{ return std::reverse_iterator(begin()); }
	constexpr const_reverse_iterator rend() const noexcept{ return std::reverse_iterator(begin());}
	constexpr const_reverse_iterator crend() const noexcept{ return rend(); }
  
	[[nodiscard]] constexpr bool empty() const noexcept{ return core.used == 0; }
	constexpr size_type size() const noexcept{ return core.used; }
	constexpr size_type max_size() const noexcept{ return core.max_size; }
	constexpr void reserve( size_type new_cap );
	constexpr size_type capacity() const noexcept{ return core.alloced; }
	constexpr void shrink_to_fit() {
		T* prev = data();
		const T* end = prev ? prev + core.used : nullptr;
		if(!core.used) {
			raw_free(prev);
			core = {};
		}
		else if(core.used < core.alloced && core.ReAlloc(core.used)) {
			do_relocate_adjust(data(), prev, core.used, prev, end);
			raw_free(prev);
		}
	}
	
	constexpr void clear() noexcept;
	constexpr iterator insert( const_iterator pos, const T& value )
	{
		return insert_one(data() ? pos - data() : 0, T(value));
	}
	constexpr iterator insert( const_iterator pos, T&& value )
	{
		return insert_one(data() ? pos - data() : 0, T(std::move(value)));
	}
	template< class InputIt >
	constexpr iterator insert( const_iterator pos, InputIt first, InputIt last );
	constexpr iterator insert( const_iterator pos,
	                       std::initializer_list<T> ilist );
	                       
	template< class... Args >
	constexpr iterator emplace( const_iterator pos, Args&&... args );
	
	constexpr iterator erase( const_iterator pos );
	constexpr iterator erase( const_iterator first, const_iterator last );
	
	constexpr void push_back( const T& value )
	{
		do_emplace_back( value );
	}
	constexpr void push_back( T&& value )
	{
		do_emplace_back( std::move(value) );
	}
	
	template< class... Args >
	constexpr reference emplace_back( Args&&... args )
	{
		do_emplace_back( std::forward<Args>(args)... );
		return back();
	}
	
	constexpr void pop_back(){
		ASSERT( size()>0 );
		--core.used;
		data()[core.used].~T();
	}
	
	constexpr void resize( size_type count );
	constexpr void resize( size_type count, const value_type& value );
	
	constexpr void swap( vector& other ) noexcept
	{
		std::swap(core, other.core);
	}
	
protected:
	vcore<sizeof(T)> core;
	
	using trait = relocate_traits<T>;
	
	void do_relocate_adjust(T* obj, const T* old,
		unsigned n, const T* prev_data_start, const T* prev_data_end);
		
	void prepare_insert_one(const_iterator pos);
	
	template <class... Args>
	constexpr iterator insert_one(size_type offset, Args&&... args);
	
	template< class... Args >
	constexpr void do_emplace_back( Args&&... args );

};

template <relocatable T>
constexpr vector<T>::vector( typename vector<T>::size_type count/*,
	                  const _Alloc& alloc = _Alloc()*/ ) : vector()
{
	reserve(count);
	for(; core.used < count; ++core.used)
		new( data() + core.used ) T();
}

template <relocatable T>
constexpr vector<T>::vector( typename vector<T>::size_type count, const T& value/*,
	                  const _Alloc& alloc = _Alloc()*/ ) : vector()
{
	reserve(count);
	for(decltype(count) i=0; i<count; ++i)
	{
		new( (char*)core.data + i * core.element_size() ) T(value);
		if constexpr (!std::is_nothrow_constructible_v<T, const T&>){
			++ core.used; // exception saftey concern
		}
	}
	if constexpr (std::is_nothrow_constructible_v<T, const T&>){
		core.used = count;
	}
	
}

template <relocatable T>
constexpr void vector<T>::reserve( typename vector<T>::size_type new_cap )
{
	if( new_cap <= core.alloced)
		return;
	const T* prev = data();
	const T* end = prev ? prev + core.used : nullptr;
	core.reserve(new_cap);
	do_relocate_adjust(data(), prev, core.used, prev, end);
}

template <relocatable T>
constexpr void vector<T>::clear() noexcept
{
	for(size_type i = 0; i<core.used; ++i){
		(*this)[i].~T();
	}
	core.used = 0;
}

template< relocatable T>
template <class... Args>
constexpr typename vector<T>::iterator
vector<T>::insert_one(typename vector<T>::size_type rbefore, Args&&... args)
{
	if(rbefore > size())
		throw std::out_of_range("Invalid insertion position");
	T* prev = data();
	const size_type tail = size() - rbefore;
	if(size() == capacity()) {
		if(size() == max_size())
			throw std::length_error("vector: too many elements");
		const auto capacity = core.NewSize();
		T* next = static_cast<T*>(raw_alloc(sizeof(T) * capacity));
		try {
			new(next + rbefore) T(std::forward<Args>(args)...);
		}
		catch(...) {
			raw_free(next);
			throw;
		}
		if(rbefore)
			memcpy_record<sizeof(T)>(next, prev, rbefore);
		if(tail)
			memcpy_record<sizeof(T)>(next + rbefore + 1, prev + rbefore, tail);
		if(rbefore)
			do_relocate_adjust(next, prev, rbefore, prev, prev + core.used);
		if(tail)
			do_relocate_adjust(next + rbefore + 1, prev + rbefore, tail, prev, prev + core.used);
		core.data = next;
		core.alloced = capacity;
		raw_free(prev);
	}
	else {
		T* at = prev + rbefore;
		if(tail)
			memmove(static_cast<void*>(at + 1), at, tail * sizeof(T));
		try {
			new(at) T(std::forward<Args>(args)...);
		}
		catch(...) {
			if(tail)
				memmove(static_cast<void*>(at), at + 1, tail * sizeof(T));
			throw;
		}
		if(tail)
			do_relocate_adjust(at + 1, at, tail, prev, prev + core.used);
	}
	++core.used;
	return begin() + rbefore;
}

template<relocatable T>
template< class... Args > constexpr void
vector<T>::do_emplace_back( Args&&... args )
{
	// Arguments can refer to an element of this vector. Construct the new
	// value before releasing the old buffer when growing.
	if(size() == capacity()) {
		insert_one(size(), std::forward<Args>(args)...);
		return;
	}
	new(data() + core.used) T(std::forward<Args>(args)...);
	++core.used;
}


//template< relocatable T>
//constexpr typename vector<T>::iterator
//vector<T>::insert( typename vector<T>::const_iterator pos, const T& value )
//{
//	auto rbefore = pos - begin(); // # of record before insertion point
//
//	ASSERT( rbefore >= 0 && rbefore <= size() );
//	
//	T * prev = data();
//
//	if( size() == capacity() )[[unlikely]] // insertion will result in `prev` different from `data()`
//	{
//		T * newdata = (T*) raw_alloc ( sizeof(T) * core.NewSize() );
//		try{
//			new( newdata + rbefore ) T (value);
//		}catch(...){
//			raw_free ( newdata );
//			throw;
//		}
//		memcpy_record<sizeof(T)>(newdata, data(), rbefore);
//		memcpy_record<sizeof(T)>(newdata + rbefore +1, &*pos, core.used-rbefore);
//		do_relocate_adjust(newdata, data(), rbefore, prev, prev + core.used);
//		do_relocate_adjust(newdata + rbefore +1, &*pos, core.used - rbefore, prev, prev + core.used);
//		core.data = newdata;
//		core.alloced = core.NewSize();
//		raw_free (prev);
//	}else{
//		memmove(const_cast<T*>(&*pos+1), &*pos, (core.used - rbefore)*sizeof(T) ); // make room
//		try{
//			new ( const_cast<T*>(&*pos) + rbefore ) T (value);
//		}catch(...){ // restoration
//			memmove( const_cast<T*>(&*pos), &*pos+1, (core.used - rbefore)*sizeof(T) );
//			throw;
//		}
//		do_relocate_adjust(const_cast<T*>(&*pos)+1, &*pos, core.used - rbefore, prev, prev + core.used);
//	}
//	++core.used;
//	return begin() + rbefore;
//}
//
//template< relocatable T>
//constexpr typename vector<T>::iterator
//vector<T>::insert( typename vector<T>::const_iterator pos, T&& value )
//{
//	auto rbefore = pos - begin(); // # of record before insertion point
//
//	ASSERT( rbefore >= 0 && rbefore <= size() );
//	
//	T * prev = data();
//
//	if( size() == capacity() )[[unlikely]] // insertion will result in `prev` different from `data()`
//	{
//		T * newdata = (T*) raw_alloc ( sizeof(T) * core.NewSize() );
//		try{
//			new( newdata + rbefore ) T (std::move(value) );
//		}catch(...){
//			raw_free ( newdata );
//			throw;
//		}
//		memcpy_record<sizeof(T)>(newdata, data(), rbefore);
//		memcpy_record<sizeof(T)>(newdata + rbefore +1, &*pos, core.used-rbefore);
//		do_relocate_adjust(newdata, data(), rbefore, prev, prev + core.used);
//		do_relocate_adjust(newdata + rbefore +1, &*pos, core.used - rbefore, prev, prev + core.used);
//		//++core.used;
//		core.data = newdata;
//		core.alloced = core.NewSize();
//		raw_free (prev);
//	}else{
//		memmove(const_cast<T*>(&*pos+1), &*pos, (core.used - rbefore)*sizeof(T) ); // make room
//		try{
//			new ( const_cast<T*>(&*pos) + rbefore ) T (std::move(value) );
//		}catch(...){ // restoration
//			memmove( const_cast<T*>(&*pos), &*pos+1, (core.used - rbefore)*sizeof(T) );
//			throw;
//		}
//		do_relocate_adjust(const_cast<T*>(&*pos)+1, &*pos, core.used - rbefore, prev, prev + core.used);
//		//++core.used
//	}
//	++core.used;
//	return begin() + rbefore;
//	
//}

template< relocatable T>
	template<class InputIt >
constexpr typename vector<T>::iterator 
vector<T>::insert( typename vector<T>::const_iterator pos, InputIt first, InputIt last )
{
	const size_type offset = data() ? pos - data() : 0;
	vector<T> values;
	for(; first != last; ++first)
		values.emplace_back(*first);
	size_type i = offset;
	for(auto& value : values) {
		insert(data() ? data() + i : data(), std::move(value));
		++i;
	}
	return data() ? data() + offset : data();
}

// `n` consecutive T objects have been moved from memory block pointed by `old`
// to memory block pointed by `obj`, now, please do adjustment to make all of them
// consistent.
//
// `prev_start` is this->data() before relocation,
// `prev_end` is (this->data() + core.used) befoe relocation
template< relocatable T>
inline void vector<T>::
do_relocate_adjust(T* obj, const T* old, unsigned n, const T* prev_start, const T* prev_end)
{
//	ASSERT(obj != old);
	if constexpr (trait::value == 0)
		return;
	else{
		if( old != obj && old ) [[likely]] // actually relocated
		{
			for(unsigned i=0; i < n; ++i)
				if constexpr (trait::value == 1)
					trait::Do(obj+i);
				else if constexpr (trait::value == 2 )
					trait::Do(obj+i, old+i);
				else if constexpr (trait::value == 4 )
					trait::Do(obj+i, old+i, prev_start, prev_end);
		}
	}
}
