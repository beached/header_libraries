// Copyright (c) Darrell Wright
//
// Distributed under the Boost Software License, Version 1.0. (See accompanying
// file LICENSE or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// Official repository: https://github.com/beached/header_libraries
//

#pragma once

#include "daw/ciso646.h"

#if __has_include( <version> )
#include <version>
#else
// Ensure we can get the _LIBCPP_VERSION/__GLIBCXX__ defines
#include <cstddef>
#endif

#if defined( __clang__ )
// Check if clang has a version >= to that specified
#define DAW_HAS_CLANG_VER_GTE( ver_maj, ver_min ) \
	( ( __clang_major__ > ( ver_maj ) ) or          \
	  ( ( __clang_major__ == ( ver_maj ) ) and      \
	    ( __clang_minor__ >= ( ver_min ) ) ) )

// Check if clang has a version < to that specified
#define DAW_HAS_CLANG_VER_LT( ver_maj, ver_min ) \
	( ( __clang_major__ < ( ver_maj ) ) or         \
	  ( ( __clang_major__ == ( ver_maj ) ) and     \
	    ( __clang_minor__ < ( ver_min ) ) ) )

#define DAW_HAS_CLANG 1
#define DAW_HAS_GCC_LIKE 1
#else
#define DAW_HAS_CLANG_VER_GTE( ver_maj, ver_min ) ( false )
#define DAW_HAS_CLANG_VER_LT( ver_maj, ver_min ) ( false )
#endif

#if defined( __GNUC__ ) and not defined( __clang__ )
// Check if gcc has a version >= to that specified
#define DAW_HAS_GCC_VER_GTE( ver_maj, ver_min ) \
	( ( ( __GNUC__ > ( ver_maj ) ) ) or           \
	  ( ( __GNUC__ == ( ver_maj ) ) and ( __GNUC_MINOR__ >= ( ver_min ) ) ) )

// Check if gcc has a version < to that specified
#define DAW_HAS_GCC_VER_LT( ver_maj, ver_min ) \
	( ( __GNUC__ < ( ver_maj ) ) or              \
	  ( ( __GNUC__ == ( ver_maj ) ) and ( __GNUC_MINOR__ < ( ver_min ) ) ) )

#define DAW_HAS_GCC 1
#define DAW_HAS_GCC_LIKE 1
#else
#define DAW_HAS_GCC_VER_GTE( ver_maj, ver_min ) ( false )
#define DAW_HAS_GCC_VER_LT( ver_maj, ver_min ) ( false )
#endif

#if defined( _MSC_VER ) and not defined( __clang__ )
// Check if MSVC has a version >= to that specified
#define DAW_HAS_MSVC_VER_GTE( ver ) ( _MSC_VER >= ( ver ) )

// Check if MSVC has a version < to that specified
#define DAW_HAS_MSVC_VER_LT( ver ) ( _MSC_VER < ( ver ) )
#define DAW_HAS_MSVC 1
#define DAW_HAS_MSVC_LIKE 1
#else
#define DAW_HAS_MSVC_VER_GTE( ver ) ( false )
#define DAW_HAS_MSVC_VER_LT( ver ) ( false )
#endif

#if defined( _MSC_VER ) and defined( __clang__ )
// Check if clangcl has a version >= to that specified
#define DAW_HAS_CLANGCL_VER_GTE( ver_maj, ver_min ) \
	( ( __clang_major__ > ( ver_maj ) ) or            \
	  ( ( __clang_major__ == ( ver_maj ) ) and        \
	    ( __clang_minor__ >= ( ver_min ) ) ) )

// Check if clangcl has a version < to that specified
#define DAW_HAS_CLANGCL_VER_LT( ver_maj, ver_min ) \
	( ( __clang_major__ < ( ver_maj ) ) or           \
	  ( ( __clang_major__ == ( ver_maj ) ) and       \
	    ( __clang_minor__ < ( ver_min ) ) ) )

#define DAW_HAS_CLANGCL 1
#define DAW_HAS_CLANG 1
#define DAW_HAS_MSVC_LIKE 1
#else
#define DAW_HAS_CLANGCL_VER_GTE( ver_maj, ver_min ) ( false )
#define DAW_HAS_CLANGCL_VER_LT( ver_maj, ver_min ) ( false )
#endif

#if defined( __has_builtin )
#define DAW_HAS_BUILTIN( name ) __has_builtin( name )
#else
#define DAW_HAS_BUILTIN( name ) ( false )
#endif

// Do not use when -Wundef is at play as -Werror will make it not build
#define DAW_HAS_FEATURE( feature ) ( ( feature ) > 0 )

// Do not use when -Wundef is at play as -Werror will make it not build
#define DAW_HAS_FEATURE_VERSION( feature, version ) \
	( ( feature ) > ( version ) )

#if defined( DAW_HAS_MSVC )
#define DAW_CPP_VERSION _MSVC_LANG
#else
#define DAW_CPP_VERSION __cplusplus
#endif

#if defined( _LIBCPP_VERSION )
#define DAW_HAS_STD_LIBCPP
#elif defined( __GLIBCXX__ )
#define DAW_HAS_STD_LIBSTDCPP 1
#endif

#if defined( __cpp_static_call_operator )
#if __cpp_static_call_operator >= 202207L
#define DAW_HAS_CPP23_STATIC_CALL_OP 1
#endif
#endif

#if defined( DAW_HAS_CPP23_STATIC_CALL_OP )
#define DAW_CPP23_STATIC_CALL_OP static
#define DAW_CPP23_STATIC_CALL_OP_CONST
#else
#define DAW_CPP23_STATIC_CALL_OP
#define DAW_CPP23_STATIC_CALL_OP_CONST const
#endif

#if defined( __cpp_lib_constexpr_cmath )
#if __cpp_lib_constexpr_cmath >= 202202L
#define DAW_CPP23_CX_CMATH
#endif
#if __cpp_lib_constexpr_cmath >= 202306L
#define DAW_CPP26_CX_CMATH
#endif
#elif defined( DAW_HAS_GCC ) and not defined( DAW_CPP23_CX_MATH )
#define DAW_CPP23_CX_CMATH
#endif
#if defined( DAW_CPP23_CX_CMATH )
inline constexpr bool daw_has_cx_cmath = true;
#else
inline constexpr bool daw_has_cx_cmath = false;
#endif

#if defined( __cpp_concepts )
#if __cpp_concepts >= 202002L
#define DAW_HAS_CPP_CONCEPTS 1
#endif
#endif

#if defined( __cpp_consteval )
#if __cpp_consteval >= 201811L
#define DAW_HAS_CPP_CONSTEVAL 1
#endif
#endif

#if defined( __cpp_constinit )
#if __cpp_constinit >= 201907L
#define DAW_HAS_CPP_CONSTINIT 1
#define DAW_CONSTINIT constinit
#endif
#endif

#if not defined( DAW_CONSTINIT )
#define DAW_CONSTINIT
#endif

#if defined( __cpp_lib_unreachable )
#if __cpp_lib_unreachable >= 202202L
#define DAW_HAS_CPP23_UNREACHABLE 1
#endif
#endif

#if defined( __cpp_lib_three_way_comparison )
#if __cpp_lib_three_way_comparison >= 201907L
#define DAW_HAS_CPP20_3WAY 1
#endif
#define DAW_HAS_CPP20_3WAY 1
#endif

#if defined( __cpp_pack_indexing )
#if __cpp_pack_indexing >= 202311L
#define DAW_CPP26_PACK_INDEXING 1
#define DAW_HAS_CPP26_PACK_INDEXING 1
#endif
#endif

#if defined( __cpp_explicit_this_parameter )
#if __cpp_explicit_this_parameter >= 202110L
#define DAW_CPP23_DEDUCING_THIS 1
#define DAW_HAS_CPP23_DEDUCING_THIS 1
#endif
#endif

#if defined( _MSC_VER )
#if _MSC_VER < 1930 and not defined( DAW_NO_CONCEPTS )
#define DAW_NO_CONCEPTS
#endif
#endif

#if defined( __cpp_concepts ) and not defined( DAW_NO_CONCEPTS )
#if __cpp_concepts >= 201907L
#define DAW_HAS_CONCEPTS 1
#define DAW_HAS_CPP20_CONCEPTS 1
#endif
#endif

#if defined( __cpp_deleted_function )
#if __cpp_deleted_function >= 202403L
#define DAW_HAS_CPP26_DELETED_REASON 1
#endif
#endif

#if defined( __cpp_constexpr )
#if __cpp_constexpr >= 202211L
#define DAW_HAS_CPP23_CONSTEXPR_STATIC_LOCALS 1
#endif
#endif
#if defined( DAW_HAS_CPP23_CONSTEXPR_STATIC_LOCALS )
#define DAW_CPP23_STATIC_LOCAL static
#else
#define DAW_CPP23_STATIC_LOCAL
#endif

#if defined( __cpp_lib_move_only_function )
#if __cpp_lib_move_only_function >= 202110L
#define DAW_HAS_CPP23_MOVE_ONLY_FUNCTION 1
#endif
#endif

#if defined( __cpp_lib_constexpr_bitset )
#if __cpp_lib_constexpr_bitset >= 202202L
#define DAW_HAS_CPP23_CONSTEXPR_BITSET 1
#endif
#endif

#if defined( DAW_HAS_CPP23_CONSTEXPR_BITSET )
#define DAW_CPP23_CX_BITSET_FN constexpr
#define DAW_CPP23_CX_BITSET constexpr
#else
#define DAW_CPP23_CX_BITSET_FN inline
#define DAW_CPP23_CX_BITSET
#endif

#if __cpp_lib_optional >= 202506L
#define DAW_HAS_CPP26_OPTIONAL_REFS 1
#endif

#if defined( __cpp_lib_constexpr_atomic )
#if __cpp_lib_constexpr_atomic >= 202401L
#define DAW_HAS_CPP26_CONSTEXPR_ATOMIC 1
#endif
#endif

#if defined( DAW_HAS_CPP26_CONSTEXPR_ATOMIC )
#define DAW_CPP26_CX_ATOMIC constexpr
#else
#define DAW_CPP26_CX_ATOMIC inline
#endif

#if defined( __cpp_lib_containers_ranges )
#if __cpp_lib_containers_ranges >= 202202L
#define DAW_HAS_CPP23_FROM_RANGE 1
#endif
#endif

#if defined( __cpp_lib_string_resize_and_overwrite )
#if __cpp_lib_string_resize_and_overwrite >= 202110L
#define DAW_HAS_CPP23_STR_RESIZE_OVERWRITE 1
#endif
#endif

#if defined( __cpp_constexpr )
#if __cpp_constexpr >= 202406L
#define DAW_HAS_CPP26_CONSTEXPR_PLNEW 1
#endif
#endif

#if defined( DAW_HAS_CPP26_CONSTEXPR_PLNEW )
#	define DAW_CPP26_CONSTEXPR_PLNEW constexpr
#else
#	define DAW_CPP26_CONSTEXPR_PLNEW inline 
#endif
