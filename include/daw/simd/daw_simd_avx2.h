// Copyright (c) Darrell Wright
//
// Distributed under the Boost Software License, Version 1.0. (See accompanying
// file LICENSE or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// Official repository: https://github.com/beached/daw_json_link
//

#pragma once

#include <daw/daw_cpp_feature_check.h>
#include <daw/daw_cxmath.h>

#define DAW_HAS_AVX2_SIMD 1

#include <immintrin.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace daw::simd_impl::avx2 {
	class mask {
		__m256i m_value;

	public:
		explicit mask( __m256i value ) noexcept
		  : m_value( value ) {}

		[[nodiscard]] std::uint64_t to_ullong( ) const noexcept {
			return static_cast<std::uint32_t>( _mm256_movemask_epi8( m_value ) );
		}

		[[nodiscard]] friend mask operator|( mask lhs, mask rhs ) noexcept {
			return mask( _mm256_or_si256( lhs.m_value, rhs.m_value ) );
		}

		[[nodiscard]] friend mask operator&( mask lhs, mask rhs ) noexcept {
			return mask( _mm256_and_si256( lhs.m_value, rhs.m_value ) );
		}

		[[nodiscard]] friend mask operator!( mask value ) noexcept {
			return mask( _mm256_xor_si256(
			  value.m_value, _mm256_set1_epi8( static_cast<char>( 0xFF ) ) ) );
		}
	};

	[[nodiscard]] inline std::uint64_t compress_mask( mask value ) noexcept {
		return value.to_ullong( );
	}

	/// The masks of the vectors of a 64 byte block as one integer, bit
	/// 32 * k + n is lane n of masks[k]
	[[nodiscard]] inline std::uint64_t
	pack_masks( std::array<mask, 2> const &masks ) noexcept {
		return masks[0].to_ullong( ) | ( masks[1].to_ullong( ) << 32U );
	}

	[[nodiscard]] inline mask decompress_mask( std::uint64_t bits ) noexcept {
		auto const bytes = _mm256_shuffle_epi8(
		  _mm256_set1_epi32( static_cast<std::int32_t>( bits ) ),
		  _mm256_setr_epi64x( 0x0000000000000000LL,
		                      0x0101010101010101LL,
		                      0x0202020202020202LL,
		                      0x0303030303030303LL ) );
		auto const bit_values =
		  _mm256_set1_epi64x( static_cast<long long>( 0x8040201008040201ULL ) );
		return mask(
		  _mm256_cmpeq_epi8( _mm256_and_si256( bytes, bit_values ), bit_values ) );
	}

	/// value must contain at least one set bit.
	[[nodiscard]] inline std::size_t
	count_trailing_zeros( std::uint64_t value ) noexcept {
		return static_cast<std::size_t>(
		  daw::cxmath::count_trailing_zeros( value ) );
	}

	/// value must contain at least one set lane.
	[[nodiscard]] inline std::size_t count_trailing_zeros( mask value ) noexcept {
		return count_trailing_zeros( compress_mask( value ) );
	}

	/// Writes the set lane numbers in ascending order and returns their count.
	[[nodiscard]] inline std::size_t
	flatten_mask( std::uint64_t bits, std::uint8_t *output ) noexcept {
		auto count = std::size_t{ 0 };
		bits &= 0xFFFFFFFFULL;
		while( bits != 0 ) {
			output[count++] =
			  static_cast<std::uint8_t>( count_trailing_zeros( bits ) );
			bits = daw::cxmath::blsr( bits );
		}
		return count;
	}

	template<typename T, std::size_t /*MaximumSize*/ = 32U>
	class vec {
		static_assert( sizeof( T ) == 1,
		               "The AVX2 SIMD implementation supports byte types" );
		static_assert( std::is_integral_v<T>,
		               "The AVX2 SIMD implementation requires an integral type" );

		__m256i m_value;

		template<typename U, std::size_t MaximumSize>
		friend class vec;

		template<typename Simd, typename Range, typename Flag>
		friend Simd unchecked_load( Range values, Flag );

		template<typename U, std::size_t N>
		friend void unchecked_store( void *dst, vec<U, N> const &value );

		template<typename Simd, typename Range, typename Flag>
		friend Simd partial_load( Range values, Flag );

		explicit vec( __m256i value ) noexcept
		  : m_value( value ) {}

	public:
		using value_type = T;
		using mask_type = mask;

		explicit vec( value_type value ) noexcept
		  : m_value( _mm256_set1_epi8( static_cast<char>( value ) ) ) {}

		[[nodiscard]] static constexpr std::size_t size( ) noexcept {
			return 32;
		}

		[[nodiscard]] friend mask operator==( vec lhs, vec rhs ) noexcept {
			return mask( _mm256_cmpeq_epi8( lhs.m_value, rhs.m_value ) );
		}

		// Unsigned, lhs >= rhs exactly when it is their maximum
		[[nodiscard]] friend mask operator>=( vec lhs, vec rhs ) noexcept {
			return mask( _mm256_cmpeq_epi8( _mm256_max_epu8( lhs.m_value, rhs.m_value ), lhs.m_value ) );
		}

		// Unsigned, lhs <= rhs exactly when it is their minimum
		[[nodiscard]] friend mask operator<=( vec lhs, vec rhs ) noexcept {
			return mask( _mm256_cmpeq_epi8( _mm256_min_epu8( lhs.m_value, rhs.m_value ), lhs.m_value ) );
		}

		[[nodiscard]] friend vec operator|( vec lhs, vec rhs ) noexcept {
			return vec( _mm256_or_si256( lhs.m_value, rhs.m_value ) );
		}

		[[nodiscard]] friend vec operator&( vec lhs, vec rhs ) noexcept {
			return vec( _mm256_and_si256( lhs.m_value, rhs.m_value ) );
		}

		[[nodiscard]] friend vec operator^( vec lhs, vec rhs ) noexcept {
			return vec( _mm256_xor_si256( lhs.m_value, rhs.m_value ) );
		}

		/// Each lane shifted right by N bits, zeros shifted in
		template<unsigned N>
		[[nodiscard]] vec shr( ) const noexcept {
			static_assert( N > 0 and N < 8 );
			return vec( _mm256_and_si256( _mm256_srli_epi16( m_value, N ),
			                         _mm256_set1_epi8( static_cast<char>( 0xFFU >> N ) ) ) );
		}

		/// Unsigned saturating subtraction, lanes below zero are zero
		[[nodiscard]] friend vec sub_sat( vec lhs, vec rhs ) noexcept {
			return vec( _mm256_subs_epu8( lhs.m_value, rhs.m_value ) );
		}

		/// Lane n is lane n - N of the concatenation previous:*this, the
		/// lanes before n = N come from the end of previous.  Used to look
		/// back across the start of a block
		template<unsigned N>
		[[nodiscard]] vec prev( vec previous ) const noexcept {
			static_assert( N > 0 and N < 16 );
			// The high half of previous and the low half of this, so each
			// 128-bit lane has the 16 bytes before it beside it
			auto const shifted =
			  _mm256_permute2x128_si256( previous.m_value, m_value, 0x21 );
			return vec( _mm256_alignr_epi8( m_value, shifted, 16 - N ) );
		}

		/// True when every lane is zero
		[[nodiscard]] bool is_zero( ) const noexcept {
			return _mm256_testz_si256( m_value, m_value ) != 0;
		}

		/// Lane n is table[lane n & 0x0F], see daw::simd_impl::lookup16
		[[nodiscard]] vec lookup16( value_type const *table ) const noexcept {
			auto const indices =
			  _mm256_and_si256( m_value, _mm256_set1_epi8( 0x0F ) );
			return vec(
			  _mm256_shuffle_epi8( _mm256_broadcastsi128_si256( _mm_loadu_si128(
			                         reinterpret_cast<__m128i const *>( table ) ) ),
			                       indices ) );
		}
	};

	struct flag_default_t {};
	struct flag_convert_t {};
	struct flag_aligned_t {};

	inline constexpr flag_default_t flag_default = { };
	inline constexpr flag_convert_t flag_convert = { };
	inline constexpr flag_aligned_t flag_aligned = { };

	template<typename Simd, typename Range, typename Flag = flag_default_t>
	[[nodiscard]] inline Simd unchecked_load( Range values,
	                                          Flag = flag_default ) {
		static_assert( Simd::size( ) == 32 );
		auto const *ptr = reinterpret_cast<__m256i const *>( values.data( ) );
		if constexpr( std::is_same_v<Flag, flag_aligned_t> ) {
			return Simd( _mm256_load_si256( ptr ) );
		} else {
			return Simd( _mm256_loadu_si256( ptr ) );
		}
	}

	/// Store all of the lanes of value to dst, which need not be aligned
	template<typename U, std::size_t N>
	inline void unchecked_store( void *dst, vec<U, N> const &value ) {
		_mm256_storeu_si256( reinterpret_cast<__m256i *>( dst ), value.m_value );
	}

	template<typename Simd, typename Range, typename Flag = flag_default_t>
	[[nodiscard]] inline Simd partial_load( Range values, Flag = flag_default ) {
		static_assert( Simd::size( ) == 32 );
		auto result = _mm256_setzero_si256( );
		std::memcpy( &result, values.data( ), values.size( ) );
		return Simd( result );
	}
} // namespace daw::simd_impl::avx2
