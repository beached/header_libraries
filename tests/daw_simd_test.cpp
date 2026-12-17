// Copyright (c) Darrell Wright
//
// Distributed under the Boost Software License, Version 1.0. (See accompanying
// file LICENSE or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// Official repository: https://github.com/beached/daw_json_link
//
// Checks the operations daw::simd_impl adds to the SIMD backends against
// scalar references: compress_bits, prefix_xor and flatten_bits, whichever
// instruction implements them, mask compression/decompression, packing the
// masks of a 64 byte block, lookup16 on every byte value, the vec byte
// operations (^, shr, sub_sat, prev, is_zero), and the vec128 arithmetic.


#include "daw/simd/daw_simd.h"
#include "daw/daw_ensure_error.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <iterator>
#include <random>
#include <string>
#include <utility>

#if defined( DAW_HAS_SIMD )
namespace {
	constexpr std::uint64_t reference_prefix_xor( std::uint64_t bits ) {
		std::uint64_t result = 0;
		bool running = false;
		for( unsigned n = 0; n < 64U; ++n ) {
			running ^= ( ( bits >> n ) & 1U ) != 0;
			if( running ) {
				result |= std::uint64_t{ 1 } << n;
			}
		}
		return result;
	}

	static_assert( daw::simd_impl::compress_bits( 0b10010010U, 0b10010010U ) ==
	               0b111U );
	static_assert( daw::simd_impl::compress_bits( 0b10000010U, 0b10010010U ) ==
	               0b101U );

	static_assert( daw::simd_impl::prefix_xor( 0 ) == 0 );
	static_assert( daw::simd_impl::prefix_xor( 0b1001 ) == 0b0111 );
	static_assert( daw::simd_impl::prefix_xor( std::uint64_t{ 1 } << 63U ) ==
	               std::uint64_t{ 1 } << 63U );

	template<typename Rng>
	void check_prefix_xor( Rng &rng ) {
		for( int n = 0; n < 100'000; ++n ) {
			auto const bits = rng( );
			if( daw::simd_impl::prefix_xor( bits ) != reference_prefix_xor( bits ) ) {
				daw_ensure_error( true,
				                  "prefix_xor differs for " + std::to_string( bits ) );
			}
		}
	}

	void check_flatten_bits( std::uint64_t bits, std::uint32_t base ) {
		// Entries past count are unspecified, past the capacity are untouched
		constexpr auto guard = std::uint32_t{ 0xDEAD'BEEFU };
		std::array<std::uint32_t, daw::simd_impl::flatten_bits_capacity + 16U>
		  output{ };
		output.fill( guard );
		auto const count =
		  daw::simd_impl::flatten_bits( bits, base, output.data( ) );
		daw_ensure( count ==
		            static_cast<std::size_t>( daw::cxmath::popcount( bits ) ) );
		auto remaining = bits;
		for( std::size_t n = 0; n < count; ++n ) {
			auto const expected =
			  base + static_cast<std::uint32_t>(
			           daw::cxmath::count_trailing_zeros( remaining ) );
			if( output[n] != expected ) {
				daw_ensure_error( true,
				                  "flatten_bits differs for " + std::to_string( bits ) +
				                    " at entry " + std::to_string( n ) );
			}
			remaining = daw::cxmath::blsr( remaining );
		}
		for( auto n = daw::simd_impl::flatten_bits_capacity; n < output.size( );
		     ++n ) {
			if( output[n] != guard ) {
				daw_ensure_error( true,
				                  "flatten_bits wrote past its capacity for " +
				                    std::to_string( bits ) );
			}
		}
	}

	template<typename Rng>
	void check_flatten_bits( Rng &rng ) {
		check_flatten_bits( 0, 5U );
		check_flatten_bits( ~std::uint64_t{ 0 }, 0U );
		check_flatten_bits( ~std::uint64_t{ 0 }, 0xFFFF'FFC0U );
		check_flatten_bits( std::uint64_t{ 1 } << 63U, 64U );
		for( unsigned n = 0; n <= 64U; ++n ) {
			// Every count, which selects how many of the stores are made
			check_flatten_bits( n == 64U ? ~std::uint64_t{ 0 }
			                             : ( std::uint64_t{ 1 } << n ) - 1U,
			                    n * 64U );
		}
		auto base = std::uniform_int_distribution<std::uint32_t>( );
		for( int n = 0; n < 100'000; ++n ) {
			// Sparse, dense and uniform masks
			auto const bits = rng( );
			check_flatten_bits( bits, base( rng ) );
			check_flatten_bits( bits & rng( ) & rng( ), base( rng ) );
			check_flatten_bits( bits | rng( ), base( rng ) );
		}
	}

	template<typename Rng>
	void check_mask_conversion( Rng &rng ) {
		using simd_type = daw::simd::vec<char>;
		constexpr auto lanes = static_cast<std::size_t>( simd_type::size( ) );
		constexpr auto valid_bits = ~std::uint64_t{ 0 } >> ( 64U - lanes );

		for( int n = 0; n < 100'000; ++n ) {
			auto const expected = rng( ) & valid_bits;
			auto const decompressed = daw::simd::decompress_mask( expected );
			if( decompressed.to_ullong( ) != expected or
			    daw::simd::compress_mask( decompressed ) != expected ) {
				daw_ensure_error(
				  true, "mask conversion differs for " + std::to_string( expected ) );
			}

			std::array<std::uint8_t, 64> lanes_out{ };
			auto const count = daw::simd::flatten_mask( expected, lanes_out.data( ) );
			daw_ensure( count == static_cast<std::size_t>(
			                       daw::cxmath::popcount( expected ) ) );
			auto remaining = expected;
			for( std::size_t lane_index = 0; lane_index < count; ++lane_index ) {
				auto const lane = static_cast<std::size_t>(
				  daw::cxmath::count_trailing_zeros( remaining ) );
				daw_ensure( lanes_out[lane_index] == lane );
				remaining = daw::cxmath::blsr( remaining );
			}
			daw_ensure( remaining == 0 );

			if( expected != 0 ) {
				auto const first = static_cast<std::size_t>(
				  daw::cxmath::count_trailing_zeros( expected ) );
				daw_ensure( daw::simd::count_trailing_zeros( expected ) == first );
				daw_ensure( daw::simd::count_trailing_zeros( decompressed ) == first );
			}
		}

		if constexpr( lanes < 64U ) {
			auto const decompressed = daw::simd::decompress_mask( ~valid_bits );
			daw_ensure( daw::simd::compress_mask( decompressed ) == 0 );
		}
	}

	template<std::size_t... Is>
	auto split_masks( std::uint64_t bits, std::index_sequence<Is...> ) {
		using simd_type = daw::simd::vec<char>;
		constexpr auto lanes = static_cast<std::size_t>( simd_type::size( ) );
		constexpr auto valid_bits = ~std::uint64_t{ 0 } >> ( 64U - lanes );
		return std::array<typename simd_type::mask_type, sizeof...( Is )>{
		  daw::simd::decompress_mask( ( bits >> ( Is * lanes ) ) &
		                              valid_bits )... };
	}

	void check_pack_masks( std::uint64_t bits ) {
		using simd_type = daw::simd::vec<char>;
		constexpr auto lanes = static_cast<std::size_t>( simd_type::size( ) );
		auto const masks =
		  split_masks( bits, std::make_index_sequence<64U / lanes>{ } );
		if( daw::simd::pack_masks( masks ) != bits ) {
			daw_ensure_error( true,
			                  "pack_masks differs for " + std::to_string( bits ) );
		}
	}

	template<typename Rng>
	void check_pack_masks( Rng &rng ) {
		check_pack_masks( 0 );
		check_pack_masks( ~std::uint64_t{ 0 } );
		for( unsigned n = 0; n < 64U; ++n ) {
			// Each lane of each mask on its own
			check_pack_masks( std::uint64_t{ 1 } << n );
			check_pack_masks( ~( std::uint64_t{ 1 } << n ) );
		}
		for( int n = 0; n < 100'000; ++n ) {
			check_pack_masks( rng( ) );
			check_pack_masks( rng( ) & rng( ) & rng( ) );
		}
	}


	template<typename T, std::size_t... Is>
	std::array<T, sizeof...( Is )> lanes_of( daw::simd::vec128<T> v,
	                                        std::index_sequence<Is...> ) {
		return { v.template get<Is>( )... };
	}

	template<typename T>
	std::array<T, 16 / sizeof( T )> lanes_of( daw::simd::vec128<T> v ) {
		return lanes_of( v, std::make_index_sequence<16 / sizeof( T )>{ } );
	}

	template<typename T>
	std::array<T, 16 / sizeof( T )> lanes_in( std::array<unsigned char, 16> const &bytes ) {
		std::array<T, 16 / sizeof( T )> result{ };
		std::memcpy( result.data( ), bytes.data( ), 16 );
		return result;
	}

	template<typename T, typename Rng>
	void check_vec128_add_sub( Rng &rng ) {
		using vec_t = daw::simd::vec128<T>;
		for( int n = 0; n < 10'000; ++n ) {
			std::array<unsigned char, 16> a{ }, b{ };
			for( auto &c : a ) {
				c = static_cast<unsigned char>( rng( ) );
			}
			for( auto &c : b ) {
				c = static_cast<unsigned char>( rng( ) );
			}
			auto const la = lanes_in<T>( a );
			auto const lb = lanes_in<T>( b );
			auto const sum = lanes_of( vec_t::load( a.data( ) ) + vec_t::load( b.data( ) ) );
			auto const diff = lanes_of( vec_t::load( a.data( ) ) - vec_t::load( b.data( ) ) );
			auto const bor = lanes_of( vec_t::load( a.data( ) ) | vec_t::load( b.data( ) ) );
			for( std::size_t i = 0; i < la.size( ); ++i ) {
				if( not( sum[i] == static_cast<T>( la[i] + lb[i] ) ) ) {
				daw_ensure_error( true, "vec128 operator+ differs" );
			}
				if( not( diff[i] == static_cast<T>( la[i] - lb[i] ) ) ) {
				daw_ensure_error( true, "vec128 operator- differs" );
			}
				if( not( bor[i] == static_cast<T>( la[i] | lb[i] ) ) ) {
					daw_ensure_error( true, "vec128 operator| differs" );
				}
			}
		}
	}

	template<typename Rng>
	void check_vec128( Rng &rng ) {
		using v8 = daw::simd::vec128<std::uint8_t>;
		using v16 = daw::simd::vec128<std::uint16_t>;
		using v32 = daw::simd::vec128<std::uint32_t>;
		check_vec128_add_sub<std::uint8_t>( rng );
		check_vec128_add_sub<std::uint16_t>( rng );
		check_vec128_add_sub<std::uint32_t>( rng );

		// Broadcast, pattern and load_low
		for( auto l : lanes_of( v16( 0xBEEF ) ) ) {
			if( not( l == 0xBEEF ) ) {
				daw_ensure_error( true, "vec128 broadcast differs" );
			}
		}
		auto const pat = lanes_of( v32::pattern( 7U, 0xFFFF'FFFFU ) );
		for( std::size_t i = 0; i < pat.size( ); ++i ) {
			if( not( pat[i] == ( i % 2 == 0 ? 7U : 0xFFFF'FFFFU ) ) ) {
				daw_ensure_error( true, "vec128 pattern differs" );
			}
		}
		std::array<unsigned char, 16> bytes{ };
		for( std::size_t i = 0; i < bytes.size( ); ++i ) {
			bytes[i] = static_cast<unsigned char>( 0xA0U + i );
		}
		auto const low = lanes_of( v8::load_low( bytes.data( ) ) );
		for( std::size_t i = 0; i < low.size( ); ++i ) {
			if( not( low[i] == ( i < 8 ? bytes[i] : 0 ) ) ) {
				daw_ensure_error( true, "vec128 load_low differs" );
			}
		}
		if( not( v8::load_low( bytes.data( ) ).low64( ) == 0xA7A6'A5A4'A3A2'A1A0ULL ) ) {
			daw_ensure_error( true, "vec128 low64 differs" );
		}

		// is_zero: true only when all 16 bytes are 0, including the high half
		{
			std::array<unsigned char, 16> z{ };
			if( not v8::load( z.data( ) ).is_zero( ) ) {
				daw_ensure_error( true, "vec128 is_zero false for zero" );
			}
			for( std::size_t i = 0; i < z.size( ); ++i ) {
				for( unsigned const b : { 0x01U, 0x80U, 0xFFU } ) {
					z.fill( 0 );
					z[i] = static_cast<unsigned char>( b );
					if( v8::load( z.data( ) ).is_zero( ) or
					    v16::load( z.data( ) ).is_zero( ) or
					    v32::load( z.data( ) ).is_zero( ) ) {
						daw_ensure_error( true, "vec128 is_zero true for non zero" );
					}
				}
			}
		}

		for( int n = 0; n < 10'000; ++n ) {
			std::array<unsigned char, 16> a{ }, b{ };
			for( auto &c : a ) {
				c = static_cast<unsigned char>( rng( ) );
			}
			for( auto &c : b ) {
				c = static_cast<unsigned char>( rng( ) );
			}
			auto const r8 = lanes_of( sub_sat( v8::load( a.data( ) ), v8::load( b.data( ) ) ) );
			for( std::size_t i = 0; i < r8.size( ); ++i ) {
				if( not( r8[i] == ( a[i] > b[i] ? a[i] - b[i] : 0 ) ) ) {
					daw_ensure_error( true, "vec128 8 bit sub_sat differs" );
				}
			}
			auto const la = lanes_in<std::uint16_t>( a );
			auto const lb = lanes_in<std::uint16_t>( b );
			auto const r16 = lanes_of( sub_sat( v16::load( a.data( ) ), v16::load( b.data( ) ) ) );
			for( std::size_t i = 0; i < r16.size( ); ++i ) {
				if( not( r16[i] == ( la[i] > lb[i] ? la[i] - lb[i] : 0 ) ) ) {
					daw_ensure_error( true, "vec128 16 bit sub_sat differs" );
				}
			}
		}

		for( int n = 0; n < 100'000; ++n ) {
			// 8 bit lanes: weights < 128, pair sums <= 32767
			std::array<unsigned char, 16> v{ }, w{ };
			for( std::size_t i = 0; i < 16; ++i ) {
				v[i] = static_cast<unsigned char>( rng( ) );
				w[i] = static_cast<unsigned char>( rng( ) % 64U );
			}
			if( n == 0 ) {
				v.fill( 0xFF );
				w.fill( 63 );
			}
			auto const r8 = lanes_of( mul_add_pairs( v8::load( v.data( ) ), v8::load( w.data( ) ) ) );
			for( std::size_t i = 0; i < r8.size( ); ++i ) {
				auto const expected = static_cast<std::uint16_t>(
				  v[2 * i] * w[2 * i] + v[2 * i + 1] * w[2 * i + 1] );
				if( not( r8[i] == expected ) ) {
				daw_ensure_error( true, "vec128 8 bit mul_add_pairs differs" );
			}
			}

			// 16 bit lanes: every lane < 32768
			std::array<std::uint16_t, 8> v16s{ }, w16s{ };
			for( std::size_t i = 0; i < 8; ++i ) {
				v16s[i] = static_cast<std::uint16_t>( rng( ) & 0x7FFFU );
				w16s[i] = static_cast<std::uint16_t>( rng( ) & 0x7FFFU );
			}
			if( n == 0 ) {
				v16s.fill( 0x7FFF );
				w16s.fill( 0x7FFF );
			}
			auto const r16 = lanes_of( mul_add_pairs( v16::load( v16s.data( ) ), v16::load( w16s.data( ) ) ) );
			for( std::size_t i = 0; i < r16.size( ); ++i ) {
				auto const expected = static_cast<std::uint32_t>(
				  std::uint32_t{ v16s[2 * i] } * w16s[2 * i] +
				  std::uint32_t{ v16s[2 * i + 1] } * w16s[2 * i + 1] );
				if( not( r16[i] == expected ) ) {
				daw_ensure_error( true, "vec128 16 bit mul_add_pairs differs" );
			}
			}

			// pack: every lane < 2^31
			std::array<std::uint32_t, 4> p32{ };
			for( std::size_t i = 0; i < 4; ++i ) {
				auto const r = static_cast<std::uint32_t>( rng( ) );
				p32[i] = ( n % 2 == 0 ? r & 0x7FFF'FFFFU : r & 0x1FFFFU );
			}
			auto const packed = lanes_of( pack( v32::load( p32.data( ) ) ) );
			for( std::size_t i = 0; i < packed.size( ); ++i ) {
				auto const source = p32[i % 4];
				auto const expected = static_cast<std::uint16_t>( source > 0xFFFFU ? 0xFFFFU : source );
				if( not( packed[i] == expected ) ) {
				daw_ensure_error( true, "vec128 pack differs" );
			}
			}
		}
	}

	template<typename Rng>
	void check_lookup16( Rng &rng ) {
		using simd_type = daw::simd::vec<char>;
		constexpr std::size_t lanes =
		  static_cast<std::size_t>( simd_type::size( ) );
		auto byte = std::uniform_int_distribution<int>( 0, 255 );
		for( int n = 0; n < 20'000; ++n ) {
			auto table = std::array<char, 16>{ };
			for( auto &entry : table ) {
				entry = static_cast<char>( byte( rng ) );
			}
			char input[lanes];
			for( auto &value : input ) {
				value = static_cast<char>( byte( rng ) );
			}
			auto const values = daw::simd::unchecked_load<simd_type>(
			  daw::span<char const>( input, lanes ) );
			auto const result = daw::simd_impl::lookup16( table, values );
			// Compare a lane at a time through the masks every backend has
			for( std::size_t lane = 0; lane < lanes; ++lane ) {
				auto const expected =
				  table[static_cast<unsigned char>( input[lane] ) & 0x0FU];
				auto const matches = ( result == simd_type( expected ) ).to_ullong( );
				if( ( ( matches >> lane ) & 1U ) == 0 ) {
					daw_ensure_error(
					  true, "lookup16 differs in lane " + std::to_string( lane ) );
				}
			}
		}
	}

	/// Every lane of result equals expected[lane]
	template<typename Simd>
	void check_lanes( Simd result, unsigned char const *expected,
	                  char const *what ) {
		for( std::size_t lane = 0; lane < Simd::size( ); ++lane ) {
			auto const matches =
			  ( result == Simd( static_cast<typename Simd::value_type>(
			                expected[lane] ) ) )
			    .to_ullong( );
			if( ( ( matches >> lane ) & 1U ) == 0 ) {
				daw_ensure_error( true, std::string( what ) + " differs in lane " +
				                          std::to_string( lane ) );
			}
		}
	}

	template<unsigned N, typename Simd>
	void check_shr_prev( Simd current, Simd previous, unsigned char const *cur,
	                     unsigned char const *prv ) {
		constexpr std::size_t lanes = Simd::size( );
		unsigned char expected[lanes];
		if constexpr( N < 8 ) {
			for( std::size_t n = 0; n < lanes; ++n ) {
				expected[n] = static_cast<unsigned char>( cur[n] >> N );
			}
			check_lanes( current.template shr<N>( ), expected, "shr" );
		}
		for( std::size_t n = 0; n < lanes; ++n ) {
			expected[n] = n >= N ? cur[n - N] : prv[lanes - N + n];
		}
		check_lanes( current.template prev<N>( previous ), expected, "prev" );
		if constexpr( N + 1 < 16 ) {
			check_shr_prev<N + 1>( current, previous, cur, prv );
		}
	}

	template<typename Rng>
	void check_vec_ops( Rng &rng ) {
		using simd_type = daw::simd::vec<unsigned char>;
		constexpr std::size_t lanes = simd_type::size( );
		auto byte = std::uniform_int_distribution<int>( 0, 255 );
		auto small = std::uniform_int_distribution<int>( 0, 3 );
		for( int iter = 0; iter < 20'000; ++iter ) {
			unsigned char a[lanes];
			unsigned char b[lanes];
			for( std::size_t n = 0; n < lanes; ++n ) {
				// Mix in values near each other so sub_sat hits zero and not
				a[n] = static_cast<unsigned char>( byte( rng ) );
				b[n] = small( rng ) == 0 ? static_cast<unsigned char>( a[n] - small( rng ) )
				                         : static_cast<unsigned char>( byte( rng ) );
			}
			auto const va =
			  daw::simd::unchecked_load<simd_type>( daw::span<unsigned char const>( a, lanes ) );
			auto const vb =
			  daw::simd::unchecked_load<simd_type>( daw::span<unsigned char const>( b, lanes ) );
			unsigned char expected[lanes];
			for( std::size_t n = 0; n < lanes; ++n ) {
				expected[n] = static_cast<unsigned char>( a[n] ^ b[n] );
			}
			check_lanes( va ^ vb, expected, "operator^" );
			for( std::size_t n = 0; n < lanes; ++n ) {
				expected[n] = static_cast<unsigned char>( a[n] > b[n] ? a[n] - b[n] : 0 );
			}
			check_lanes( sub_sat( va, vb ), expected, "sub_sat" );
			check_shr_prev<1>( va, vb, a, b );

			// unchecked_store writes every lane, at any alignment, and nothing
			// around them
			{
				constexpr unsigned char guard = 0xA5U;
				unsigned char out[lanes * 3];
				std::fill( std::begin( out ), std::end( out ), guard );
				auto const offset = static_cast<std::size_t>( iter ) % lanes + 1U;
				daw::simd::unchecked_store( out + offset, va );
				for( std::size_t n = 0; n < sizeof( out ); ++n ) {
					auto const in_store = n >= offset and n < offset + lanes;
					auto const expected_byte = in_store ? a[n - offset] : guard;
					if( out[n] != expected_byte ) {
						daw_ensure_error( true, "unchecked_store differs at byte " +
						                          std::to_string( n ) );
					}
				}
			}

			// is_zero with one lane set
			auto const lane = static_cast<std::size_t>( byte( rng ) ) % lanes;
			unsigned char z[lanes] = { };
			if( not daw::simd::unchecked_load<simd_type>(
			          daw::span<unsigned char const>( z, lanes ) )
			          .is_zero( ) ) {
				daw_ensure_error( true, "is_zero false for zero" );
			}
			z[lane] = static_cast<unsigned char>( 1U << ( iter % 8 ) );
			if( daw::simd::unchecked_load<simd_type>(
			      daw::span<unsigned char const>( z, lanes ) )
			      .is_zero( ) ) {
				daw_ensure_error( true, "is_zero true for non zero" );
			}
		}
	}
} // namespace

int main( ) {
	auto rng = std::mt19937_64( 0x5eed );
	check_prefix_xor( rng );
	check_flatten_bits( rng );
	check_mask_conversion( rng );
	check_pack_masks( rng );
	check_lookup16( rng );
	check_vec_ops( rng );
	check_vec128( rng );
}
#else
int main( ) {
	std::cout << "SIMD not enabled\n";
}
#endif
