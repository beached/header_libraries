// Copyright (c) Darrell Wright
//
// Distributed under the Boost Software License, Version 1.0. (See accompanying
// file LICENSE or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// Official repository: https://github.com/beached/header_libraries
//

#pragma once

#include <limits>
#include <type_traits>

namespace daw {
	template<typename T>
	struct numeric_limits : std::numeric_limits<T> {};

#if defined( __SIZEOF_FLOAT128__ ) and not defined( _MSC_VER )
	namespace numeric_limits_impl {
		__extension__ typedef __float128 gnu_float128_t;

		/// @brief numeric_limits for __float128, the GNU binary128 type, for when
		/// the std library does not provide them: libstdc++ before GCC 14, its
		/// strict modes on some targets, and libc++.  Values are built from exact
		/// products of IEEE doubles, so no Q literals or bit_cast are needed
		struct gnu_float128_limits {
		private:
			static constexpr gnu_float128_t pow4( gnu_float128_t v ) noexcept {
				return v * v * v * v;
			}

			// 0x1.0p-16352
			static constexpr gnu_float128_t p2_m16352( ) noexcept {
				// 0x1.0p-1022
				return pow4( pow4( gnu_float128_t( 2.2250738585072014e-308 ) ) );
			}

			// 0x1.0p+16256
			static constexpr gnu_float128_t p2_16256( ) noexcept {
				// 0x1.0p+1016
				return pow4( pow4( gnu_float128_t( 7.0222388080559215e+305 ) ) );
			}

		public:
			static constexpr bool is_specialized = true;

			static constexpr gnu_float128_t( min )( ) noexcept {
				// 0x1.0p-30 * 0x1.0p-16352
				return gnu_float128_t( 9.3132257461547852e-10 ) * p2_m16352( );
			}

			static constexpr gnu_float128_t( max )( ) noexcept {
				// (0x1.fffffffffffffp+127 + 0x0.fffffffffffffp+75 + 0x0.ffp+23)
				// * 0x1.0p+16256
				return ( gnu_float128_t( 3.4028236692093843e+38 ) +
				         gnu_float128_t( 3.7778931862957153e+22 ) +
				         gnu_float128_t( 8.35584e+6 ) ) *
				       p2_16256( );
			}

			static constexpr gnu_float128_t lowest( ) noexcept {
				return -( max )( );
			}

			static constexpr int digits = 113;
			static constexpr int digits10 = 33;
			static constexpr int max_digits10 = 36;
			static constexpr bool is_signed = true;
			static constexpr bool is_integer = false;
			static constexpr bool is_exact = false;
			static constexpr int radix = 2;

			static constexpr gnu_float128_t epsilon( ) noexcept {
				// 0x1.0p-112
				return gnu_float128_t( 1.9259299443872359e-34 );
			}

			static constexpr gnu_float128_t round_error( ) noexcept {
				return gnu_float128_t( 0.5 );
			}

			static constexpr int min_exponent = -16381;
			static constexpr int min_exponent10 = -4931;
			static constexpr int max_exponent = 16384;
			static constexpr int max_exponent10 = 4932;

			static constexpr bool has_infinity = true;
			static constexpr bool has_quiet_NaN = true;
#if defined( __has_builtin )
#if __has_builtin( __builtin_nansq )
#define DAW_NUMERIC_LIMITS_F128_NANS 1
#elif __has_builtin( __builtin_bit_cast ) and \
  __has_builtin( __builtin_nansf128 )
#define DAW_NUMERIC_LIMITS_F128_NANS 2
#endif
#endif
#if defined( DAW_NUMERIC_LIMITS_F128_NANS )
			static constexpr bool has_signaling_NaN = true;
#else
			static constexpr bool has_signaling_NaN = false;
#endif
			static constexpr std::float_denorm_style has_denorm =
			  std::denorm_present;
			static constexpr bool has_denorm_loss = false;

			static constexpr gnu_float128_t infinity( ) noexcept {
				return gnu_float128_t( __builtin_huge_val( ) );
			}

			static constexpr gnu_float128_t quiet_NaN( ) noexcept {
				return gnu_float128_t( __builtin_nan( "" ) );
			}

			static constexpr gnu_float128_t signaling_NaN( ) noexcept {
#if defined( DAW_NUMERIC_LIMITS_F128_NANS ) and \
  DAW_NUMERIC_LIMITS_F128_NANS == 1
				return __builtin_nansq( "" );
#elif defined( DAW_NUMERIC_LIMITS_F128_NANS ) and \
  DAW_NUMERIC_LIMITS_F128_NANS == 2
				return __builtin_bit_cast( gnu_float128_t, __builtin_nansf128( "" ) );
#else
				return quiet_NaN( );
#endif
			}
#undef DAW_NUMERIC_LIMITS_F128_NANS

			static constexpr gnu_float128_t denorm_min( ) noexcept {
				// 0x1.0p-142 * 0x1.0p-16352
				return gnu_float128_t( 1.7936620343357659e-43 ) * p2_m16352( );
			}

			static constexpr bool is_iec559 = has_signaling_NaN;
			static constexpr bool is_bounded = true;
			static constexpr bool is_modulo = false;
			static constexpr bool traps = false;
			static constexpr bool tinyness_before = false;
			static constexpr std::float_round_style round_style =
			  std::round_to_nearest;
		};
	} // namespace numeric_limits_impl

	/// @brief Use the std library's numeric_limits for __float128 when it has
	/// them, otherwise our own
	template<>
	struct numeric_limits<numeric_limits_impl::gnu_float128_t>
	  : std::conditional_t<
	      std::numeric_limits<numeric_limits_impl::gnu_float128_t>::is_specialized,
	      std::numeric_limits<numeric_limits_impl::gnu_float128_t>,
	      numeric_limits_impl::gnu_float128_limits> {};
#endif
} // namespace daw
