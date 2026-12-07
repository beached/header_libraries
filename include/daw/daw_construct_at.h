// Copyright (c) Darrell Wright
//
// Distributed under the Boost Software License, Version 1.0. (See accompanying
// file LICENSE or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// Official repository: https://github.com/beached/header_libraries
//

#pragma once

#include "daw/daw_attributes.h"
#include "daw/daw_cpp_feature_check.h"
#include "daw/daw_move.h"

#include <memory>
#include <new>
#include <type_traits>

namespace daw {
	template<typename T, typename Storage, typename... Args>
	// DAW_ATTRIB_INLINE already has inline and DAW_CPP26_CONSTEXPR_PLNEW is
	// inline prior to C++26. Using both is a duplicate inline error
	DAW_ATTRIB_INLINE2 DAW_CPP26_CONSTEXPR_PLNEW T *
	construct_at( Storage *p, Args &&...args ) {
		static_assert( not std::is_const_v<Storage> and
		               not std::is_volatile_v<Storage> );
		if constexpr( std::is_aggregate_v<T> ) {
			return ::new( static_cast<void *>( p ) ) T{ DAW_FWD( args )... };
		} else {
			return ::new( static_cast<void *>( p ) ) T( DAW_FWD( args )... );
		}
	}
} // namespace daw
