// Copyright (c) Darrell Wright
//
// Distributed under the Boost Software License, Version 1.0. (See accompanying
// file LICENSE or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// Official repository: https://github.com/beached/header_libraries
//

#include "daw/daw_construct_at.h"

#include "daw/daw_ensure.h"

#include <cstddef>
#include <initializer_list>
#include <memory>
#include <type_traits>
#include <utility>

namespace {
	struct Aggregate {
		int a;
		int b;
	};
	static_assert( std::is_aggregate_v<Aggregate> );

	struct AggregateWithDefault {
		int a;
		int b = 7;
	};
	static_assert( std::is_aggregate_v<AggregateWithDefault> );

	struct NonAggregate {
		int value;
		explicit constexpr NonAggregate( int x, int y ) : value( x + y ) {}
	};
	static_assert( not std::is_aggregate_v<NonAggregate> );

	enum class InitKind { Default, Copy, Move };

	struct Tracked {
		InitKind kind = InitKind::Default;

		Tracked( ) = default;
		Tracked( Tracked const & ) : kind( InitKind::Copy ) {}
		Tracked( Tracked && ) noexcept : kind( InitKind::Move ) {}
		Tracked &operator=( Tracked const & ) = delete;
		Tracked &operator=( Tracked && ) = delete;
		~Tracked( ) = default;
	};

	// Global placement new must be used, not the class's
	struct MemberPlacementNew {
		int value;
		explicit MemberPlacementNew( int v ) : value( v ) {}
		static void *operator new( std::size_t, void * ) noexcept = delete;
	};

	// Parenthesized init must be used for non-aggregates
	struct ListInit {
		bool used_init_list;
		explicit ListInit( int, int ) : used_init_list( false ) {}
		[[maybe_unused]] explicit ListInit( std::initializer_list<int> )
		  : used_init_list( true ) {}
	};

	void test_return_type( ) {
		static_assert(
		  std::is_same_v<int *, decltype( daw::construct_at<int>(
		                          std::declval<unsigned char *>( ), 1 ) )> );
		static_assert(
		  std::is_same_v<int const *, decltype( daw::construct_at<int const>(
		                                std::declval<int *>( ), 1 ) )> );
	}

	void test_scalar( ) {
		int storage = 5;
		int *p = daw::construct_at<int>( &storage, 42 );
		daw_ensure( p == &storage );
		daw_ensure( *p == 42 );
	}

	void test_value_init( ) {
		// No arguments must value initialize, not leave the old value
		int storage = 5;
		daw_ensure( *daw::construct_at<int>( &storage ) == 0 );

		Aggregate agg{ 1, 2 };
		Aggregate *p = daw::construct_at<Aggregate>( &agg );
		daw_ensure( p->a == 0 );
		daw_ensure( p->b == 0 );
	}

	void test_raw_storage( ) {
		alignas( NonAggregate ) unsigned char storage[sizeof( NonAggregate )];
		NonAggregate *p = daw::construct_at<NonAggregate>( storage, 1, 2 );
		daw_ensure( static_cast<void *>( p ) == static_cast<void *>( storage ) );
		daw_ensure( p->value == 3 );
	}

	void test_void_storage( ) {
		alignas( NonAggregate ) unsigned char storage[sizeof( NonAggregate )];
		void *vp = storage;
		NonAggregate *p = daw::construct_at<NonAggregate>( vp, 3, 4 );
		daw_ensure( static_cast<void *>( p ) == vp );
		daw_ensure( p->value == 7 );
	}

	void test_aggregate( ) {
		alignas( Aggregate ) unsigned char storage[sizeof( Aggregate )];
		Aggregate *p = daw::construct_at<Aggregate>( storage, 1, 2 );
		daw_ensure( p->a == 1 );
		daw_ensure( p->b == 2 );

		Aggregate const other{ 5, 6 };
		p = daw::construct_at<Aggregate>( storage, other );
		daw_ensure( p->a == 5 );
		daw_ensure( p->b == 6 );
	}

	void test_aggregate_default_member_init( ) {
		alignas( AggregateWithDefault ) unsigned char
		  storage[sizeof( AggregateWithDefault )];
		auto *p = daw::construct_at<AggregateWithDefault>( storage, 3 );
		daw_ensure( p->a == 3 );
		daw_ensure( p->b == 7 );
	}

	void test_non_aggregate_uses_parens( ) {
		alignas( ListInit ) unsigned char storage[sizeof( ListInit )];
		ListInit *p = daw::construct_at<ListInit>( storage, 1, 2 );
		daw_ensure( not p->used_init_list );
	}

	void test_forwarding( ) {
		alignas( Tracked ) unsigned char storage[sizeof( Tracked )];
		Tracked src{ };

		Tracked *p = daw::construct_at<Tracked>( storage, src );
		daw_ensure( p->kind == InitKind::Copy );
		std::destroy_at( p );

		p = daw::construct_at<Tracked>( storage, std::move( src ) );
		daw_ensure( p->kind == InitKind::Move );
		std::destroy_at( p );
	}

	void test_move_only( ) {
		using ptr_t = std::unique_ptr<int>;
		alignas( ptr_t ) unsigned char storage[sizeof( ptr_t )];
		auto src = std::make_unique<int>( 42 );
		ptr_t *p = daw::construct_at<ptr_t>( storage, std::move( src ) );
		daw_ensure( not src );
		daw_ensure( *p );
		daw_ensure( **p == 42 );
		std::destroy_at( p );
	}

	void test_global_placement_new( ) {
		alignas( MemberPlacementNew ) unsigned char
		  storage[sizeof( MemberPlacementNew )];
		auto *p = daw::construct_at<MemberPlacementNew>( storage, 9 );
		daw_ensure( p->value == 9 );
	}

#if defined( DAW_HAS_CPP26_CONSTEXPR_PLNEW ) and \
  defined( __cpp_lib_constexpr_new )
	template<typename T, typename... Args>
	constexpr T constexpr_construct( Args... args ) {
		auto alloc = std::allocator<T>{ };
		T *storage = alloc.allocate( 1 );
		T *p = daw::construct_at<T>( storage, args... );
		T result = *p;
		std::destroy_at( p );
		alloc.deallocate( storage, 1 );
		return result;
	}

	static_assert( constexpr_construct<int>( ) == 0 );
	static_assert( constexpr_construct<int>( 42 ) == 42 );
	static_assert( constexpr_construct<Aggregate>( 1, 2 ).b == 2 );
	static_assert( constexpr_construct<NonAggregate>( 1, 2 ).value == 3 );
#endif
} // namespace

int main( ) {
	test_return_type( );
	test_scalar( );
	test_value_init( );
	test_raw_storage( );
	test_void_storage( );
	test_aggregate( );
	test_aggregate_default_member_init( );
	test_non_aggregate_uses_parens( );
	test_forwarding( );
	test_move_only( );
	test_global_placement_new( );
}
