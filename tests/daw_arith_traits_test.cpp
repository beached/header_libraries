// Copyright (c) Darrell Wright
//
// Distributed under the Boost Software License, Version 1.0. (See accompanying
// file LICENSE or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// Official repository: https://github.com/beached/
//

#include <daw/daw_arith_traits.h>

#include <cstdint>
#include <type_traits>

static_assert( daw::has_make_signed_v<unsigned> );
static_assert( not daw::has_make_signed_v<float> );
static_assert( std::is_same_v<daw::try_make_signed_t<unsigned>, int> );
static_assert( std::is_same_v<daw::try_make_signed_t<float>, float> );

static_assert(
  std::is_same_v<daw::next_wider_fast_t<std::uint8_t>, std::uint16_t> );
static_assert(
  std::is_same_v<daw::next_wider_fast_t<std::uint64_t>, std::uint64_t> );
static_assert( std::is_same_v<
               daw::widest_type_t<std::uint8_t, std::uint64_t, std::uint32_t>,
               std::uint64_t> );

#if defined( __SIZEOF_FLOAT128__ ) and not defined( _MSC_VER )
// daw::numeric_limits<__float128> works whether or not the std library has
// it, e.g. libstdc++ before GCC 14 and libc++ do not
namespace float128_test {
	__extension__ typedef __float128 f128;
	using limits = daw::numeric_limits<f128>;
	using fallback = daw::numeric_limits_impl::gnu_float128_limits;

	static_assert( daw::is_floating_point_v<f128> );
	static_assert( daw::is_arithmetic_v<f128> );
	static_assert( daw::is_signed_v<f128> );
	static_assert( not daw::is_integral_v<f128> );
	static_assert( limits::is_specialized );
	static_assert( limits::digits == 113 and limits::radix == 2 );
	static_assert( limits::max_exponent == 16384 );

	// The fallback values, checked in ways that only exact values pass
	static_assert( f128( 1 ) + fallback::epsilon( ) != f128( 1 ) );
	static_assert( f128( 1 ) + fallback::epsilon( ) / 2 == f128( 1 ) );
	static_assert( fallback::denorm_min( ) / 2 == f128( 0 ) );
	static_assert( fallback::denorm_min( ) *
	                 ( f128( 1 ) / fallback::epsilon( ) ) ==
	               ( fallback::min )( ) );
	static_assert( ( fallback::max )( ) / f128( 2 ) <
	               ( fallback::max )( ) - fallback::epsilon( ) *
	                                        ( fallback::max )( ) );
	static_assert( fallback::infinity( ) > ( fallback::max )( ) );
	static_assert( fallback::lowest( ) == -( fallback::max )( ) );
} // namespace float128_test
#endif

// daw::numeric_limits<__int128> is specialized whenever the compiler has
// __int128, clang-cl x64 included
#if defined( DAW_HAS_INT128_NUMERIC_LIMITS )
namespace int128_test {
	__extension__ typedef __int128 i128;
	__extension__ typedef unsigned __int128 u128;

	static_assert( daw::is_integral_v<i128> and daw::is_signed_v<i128> );
	static_assert( daw::is_integral_v<u128> and daw::is_unsigned_v<u128> );
	static_assert( daw::numeric_limits<i128>::digits == 127 );
	static_assert( daw::numeric_limits<u128>::digits == 128 );
	static_assert( ( daw::numeric_limits<u128>::max )( ) == ~u128( 0 ) );
	static_assert( ( daw::numeric_limits<i128>::max )( ) ==
	               static_cast<i128>( ~u128( 0 ) >> 1U ) );
	static_assert( ( daw::numeric_limits_impl::int128_limits::max )( ) ==
	               ( daw::numeric_limits<i128>::max )( ) );
	static_assert( ( daw::numeric_limits_impl::int128_limits::min )( ) ==
	               ( daw::numeric_limits<i128>::min )( ) );
	static_assert( ( daw::numeric_limits_impl::uint128_limits::max )( ) ==
	               ( daw::numeric_limits<u128>::max )( ) );
} // namespace int128_test
#endif

int main( ) {}
