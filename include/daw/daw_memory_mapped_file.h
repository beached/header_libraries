// Copyright (c) Darrell Wright
//
// Distributed under the Boost Software License, Version 1.0. (See accompanying
// file LICENSE or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// Official repository: https://github.com/beached/header_libraries
//

#pragma once

#include "ciso646.h"
#include "daw_exchange.h"
#include "daw_string_view.h"
#include "daw_traits.h"
#include "daw_unique_resource.h"
#include "traits/daw_traits_conditional.h"

#include <cstddef>
#include <cstdio>
#include <string_view>
#include <utility>

#if not defined( _MSC_VER ) and not defined( __MINGW32__ )
#include <cerrno>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <type_traits>
#include <unistd.h>
#else
#include <algorithm>
#include <cstdio>
#include <tchar.h>
#include <windows.h>
#endif

namespace daw::filesystem {
	enum class open_mode : bool { read, read_write };

#if not defined( _MSC_VER ) and not defined( __MINGW32__ )
	/// @brief A RAII Memory Mapped File object
	template<typename T = char>
	struct memory_mapped_file_t {
		using value_type = T;
		using reference = T &;
		using const_reference = conditional_t<std::is_const_v<T>, T, T const> &;
		using pointer = T *;
		using const_pointer = conditional_t<std::is_const_v<T>, T, T const> *;
		using size_type = size_t;

	private:
		struct fdata_t {
			int file = -1;
			pointer ptr = nullptr;
			size_type size = 0;
		};

		struct cleanup_t {
			constexpr void operator( )( fdata_t &d ) noexcept {
				if( auto *p = daw::exchange( d.ptr, nullptr ); p ) {
					munmap( p, d.size );
				}
				d.size = 0;
				if( auto fid = daw::exchange( d.file, -1 ); fid >= 0 ) {
					close( fid );
				}
			}
		};
		// Always has a value, so that the accessors do not need to check.  When
		// nothing is open it is a default fdata_t
		daw::unique_resource<fdata_t, cleanup_t> m_fdata{ fdata_t{} };

		/// @brief Release everything and leave the reason in errno
		[[nodiscard]] bool open_failed( int err ) noexcept {
			m_fdata.reset( );
			errno = err;
			return false;
		}

		/// @brief Is a file with a reported size of zero really an empty file.
		/// Directories, devices, and generated files, such as those in /proc, can
		/// report a size of zero too
		/// @return 0 when it is, otherwise an errno value
		[[nodiscard]] static int check_empty( int fid ) noexcept {
			struct stat info{ };
			if( fstat( fid, &info ) != 0 ) {
				return errno;
			}
			if( S_ISDIR( info.st_mode ) ) {
				return EISDIR;
			}
			if( not S_ISREG( info.st_mode ) ) {
				return ENODEV;
			}
			char c{ };
			auto const count = pread( fid, &c, 1, 0 );
			if( count < 0 ) {
				return errno;
			}
			return count == 0 ? 0 : ENODEV;
		}

	public:
		explicit memory_mapped_file_t( ) = default;
		~memory_mapped_file_t( ) = default;
		memory_mapped_file_t( memory_mapped_file_t const & ) = delete;
		memory_mapped_file_t &operator=( memory_mapped_file_t const & ) = delete;

		/// @post other is not open
		memory_mapped_file_t( memory_mapped_file_t &&other ) noexcept
		  : m_fdata( std::move( other.m_fdata ) ) {
			other.m_fdata.emplace( );
		}

		/// @post rhs is not open, unless it is this object
		memory_mapped_file_t &operator=( memory_mapped_file_t &&rhs ) noexcept {
			if( this != &rhs ) {
				m_fdata = std::move( rhs.m_fdata );
				rhs.m_fdata.emplace( );
			}
			return *this;
		}

		/// @brief Open memory mapped file with file path supplied
		/// @pre *file_path.end( ) == '\0'
		explicit memory_mapped_file_t( daw::string_view file_path,
		                               open_mode mode = open_mode::read ) noexcept {

			(void)open( file_path, mode );
		}

		/// @brief Open memory mapped file with file path supplied
		/// @pre *file.end( ) == '\0'
		/// @return true when the file is open.  An empty file is, with a size( ) of
		/// 0 and a null data( ).  When false the reason is in errno
		[[nodiscard]] bool open( daw::string_view file,
		                         open_mode mode = open_mode::read ) noexcept {

			m_fdata.emplace( );
			m_fdata->file =
			  ::open( file.data( ), mode == open_mode::read ? O_RDONLY : O_RDWR );
			if( m_fdata->file < 0 ) {
				return false;
			}
			auto const fsz = lseek( m_fdata->file, 0, SEEK_END );
			if( fsz < 0 ) {
				return open_failed( errno );
			}
			lseek( m_fdata->file, 0, SEEK_SET );
			if( fsz == 0 ) {
				// mmap cannot map 0 bytes, an empty file has no data
				if( int const err = check_empty( m_fdata->file ); err != 0 ) {
					return open_failed( err );
				}
				return true;
			}
			auto *const ptr =
			  mmap( nullptr,
			        static_cast<size_type>( fsz ),
			        mode == open_mode::read ? PROT_READ : PROT_READ | PROT_WRITE,
			        MAP_SHARED,
			        m_fdata->file,
			        0 );
			if( ptr == MAP_FAILED ) {
				return open_failed( errno );
			}
			m_fdata->ptr = static_cast<pointer>( ptr );
			m_fdata->size = static_cast<size_type>( fsz );
			return true;
		}

		[[nodiscard]] reference operator[]( size_type pos ) noexcept {
			return m_fdata->ptr[pos];
		}

		[[nodiscard]] const_reference operator[]( size_t pos ) const noexcept {
			return m_fdata->ptr[pos];
		}

		[[nodiscard]] constexpr pointer data( ) noexcept {
			return m_fdata->ptr;
		}

		[[nodiscard]] constexpr const_pointer data( ) const noexcept {
			return m_fdata->ptr;
		}

		[[nodiscard]] constexpr pointer begin( ) noexcept {
			return m_fdata->ptr;
		}

		[[nodiscard]] constexpr const_pointer begin( ) const noexcept {
			return m_fdata->ptr;
		}

		[[nodiscard]] constexpr const_pointer cbegin( ) const noexcept {
			return m_fdata->ptr;
		}

		[[nodiscard]] constexpr pointer end( ) noexcept {
			return m_fdata->ptr + static_cast<ptrdiff_t>( m_fdata->size );
		}

		[[nodiscard]] constexpr const_pointer end( ) const noexcept {
			return m_fdata->ptr + static_cast<ptrdiff_t>( m_fdata->size );
		}

		[[nodiscard]] constexpr const_pointer cend( ) const noexcept {
			return m_fdata->ptr + static_cast<ptrdiff_t>( m_fdata->size );
		}

		[[nodiscard]] constexpr size_type size( ) const noexcept {
			return m_fdata->size;
		}

		[[nodiscard]] constexpr bool empty( ) const noexcept {
			return not( *this ) or m_fdata->size == 0;
		}

		constexpr explicit operator bool( ) const noexcept {
			return m_fdata->file >= 0;
		}

		template<typename Traits>
		operator std::basic_string_view<T, Traits>( ) const {
			return { data( ), size( ) };
		}
	};
#else
	namespace mapfile_impl {
		static constexpr long CreateFileMode( open_mode m ) {
			if( m == open_mode::read ) {
				return GENERIC_READ;
			}
			return GENERIC_READ | GENERIC_WRITE;
		}

		static constexpr DWORD ShareMode( open_mode m ) {
			// Other readers do not affect a read only mapping
			return m == open_mode::read ? FILE_SHARE_READ : 0;
		}

		static constexpr long PageMode( open_mode m ) {
			if( m == open_mode::read ) {
				return PAGE_READONLY;
			}
			return PAGE_READWRITE;
		}

		static constexpr long MapMode( open_mode m ) {
			if( m == open_mode::read ) {
				return FILE_MAP_READ;
			}
			return FILE_MAP_WRITE;
		}
	} // namespace mapfile_impl

	/// @brief A RAII Memory Mapped File object
	template<typename T = char>
	struct memory_mapped_file_t {
		using value_type = T;
		using reference = T &;
		using const_reference =
		  typename std::conditional<std::is_const_v<T>, T, T const>::type &;
		using pointer = T *;
		using const_pointer =
		  typename std::conditional<std::is_const_v<T>, T, T const>::type *;
		using size_type = size_t;

	private:
		struct fdata_t {
			HANDLE handle = nullptr;
			size_t size = 0;
			pointer ptr = nullptr;
			// An empty file is open but has neither a handle nor a ptr
			bool is_open = false;
		};

		struct cleanup_t {
			constexpr void operator( )( fdata_t &d ) noexcept {
				d.size = 0;
				d.is_open = false;
				if( auto tmp = daw::exchange( d.ptr, nullptr ); tmp ) {
					::UnmapViewOfFile( static_cast<LPVOID>( tmp ) );
				}
				if( auto tmp = daw::exchange( d.handle, nullptr ); tmp ) {
					::CloseHandle( tmp );
				}
			}
		};

		// Always has a value, so that the accessors do not need to check.  When
		// nothing is open it is a default fdata_t
		daw::unique_resource<fdata_t, cleanup_t> m_fdata{ fdata_t{} };

		/// @brief Release everything and leave the reason in GetLastError( )
		[[nodiscard]] bool open_failed( DWORD err ) noexcept {
			m_fdata.reset( );
			::SetLastError( err );
			return false;
		}

		/// @brief Map the file and close file_handle, the mapping does not need it
		[[nodiscard]] bool map_file( HANDLE file_handle, open_mode mode ) noexcept {
			if( file_handle == INVALID_HANDLE_VALUE ) {
				return false;
			}
			LARGE_INTEGER fsz;
			if( not ::GetFileSizeEx( file_handle, &fsz ) ) {
				auto const err = ::GetLastError( );
				::CloseHandle( file_handle );
				return open_failed( err );
			}
			if( fsz.QuadPart == 0 ) {
				// CreateFileMapping cannot map 0 bytes, an empty file has no data
				::CloseHandle( file_handle );
				m_fdata->is_open = true;
				return true;
			}
			m_fdata->handle =
			  ::CreateFileMapping( file_handle,
			                       nullptr,
			                       mapfile_impl::PageMode( mode ),
			                       static_cast<DWORD>( fsz.u.HighPart ),
			                       fsz.u.LowPart,
			                       nullptr );
			auto const mapping_err = ::GetLastError( );
			::CloseHandle( file_handle );
			if( m_fdata->handle == nullptr ) {
				return open_failed( mapping_err );
			}
			auto *const ptr = ::MapViewOfFile(
			  m_fdata->handle, mapfile_impl::MapMode( mode ), 0, 0, 0 );
			if( ptr == nullptr ) {
				return open_failed( ::GetLastError( ) );
			}
			m_fdata->ptr = static_cast<pointer>( ptr );
			m_fdata->size = static_cast<size_t>( fsz.QuadPart );
			m_fdata->is_open = true;
			return true;
		}

	public:
		explicit memory_mapped_file_t( ) = default;
		~memory_mapped_file_t( ) = default;
		memory_mapped_file_t( memory_mapped_file_t const & ) = delete;
		memory_mapped_file_t &operator=( memory_mapped_file_t const & ) = delete;

		/// @post other is not open
		memory_mapped_file_t( memory_mapped_file_t &&other ) noexcept
		  : m_fdata( std::move( other.m_fdata ) ) {
			other.m_fdata.emplace( );
		}

		/// @post rhs is not open, unless it is this object
		memory_mapped_file_t &operator=( memory_mapped_file_t &&rhs ) noexcept {
			if( this != &rhs ) {
				m_fdata = std::move( rhs.m_fdata );
				rhs.m_fdata.emplace( );
			}
			return *this;
		}

		/// @brief Open memory mapped file with file path supplied
		/// @pre *file_path.end( ) == '\0'
		explicit memory_mapped_file_t( daw::string_view file_path,
		                               open_mode mode = open_mode::read ) noexcept {

			(void)open( file_path, mode );
		}

		/// @brief Open memory mapped file with file path supplied
		/// @pre *file_path.end( ) == '\0'
		explicit memory_mapped_file_t( daw::wstring_view file_path,
		                               open_mode mode = open_mode::read ) noexcept {

			(void)open( file_path, mode );
		}

		/// @brief Open memory mapped file with file path supplied
		/// @pre *file.end( ) == '\0'
		/// @return true when the file is open.  An empty file is, with a size( ) of
		/// 0 and a null data( ).  When false GetLastError( )
		/// has the reason
		[[nodiscard]] bool open( daw::string_view file,
		                         open_mode mode = open_mode::read ) noexcept {

			// Close what is open first, it could be the same file
			m_fdata.emplace( );
			return map_file( ::CreateFileA( file.data( ),
			                                mapfile_impl::CreateFileMode( mode ),
			                                mapfile_impl::ShareMode( mode ),
			                                nullptr,
			                                OPEN_EXISTING,
			                                FILE_ATTRIBUTE_NORMAL,
			                                nullptr ),
			                 mode );
		}

		/// @brief Open memory mapped file with file path supplied
		/// @pre *file.end( ) == '\0'
		/// @return true when the file is open.  An empty file is, with a size( ) of
		/// 0 and a null data( ).  When false GetLastError( )
		/// has the reason
		[[nodiscard]] bool open( daw::wstring_view file,
		                         open_mode mode = open_mode::read ) noexcept {

			// Close what is open first, it could be the same file
			m_fdata.emplace( );
			return map_file( ::CreateFileW( file.data( ),
			                                mapfile_impl::CreateFileMode( mode ),
			                                mapfile_impl::ShareMode( mode ),
			                                nullptr,
			                                OPEN_EXISTING,
			                                FILE_ATTRIBUTE_NORMAL,
			                                nullptr ),
			                 mode );
		}

		[[nodiscard]] reference operator[]( size_type pos ) noexcept {
			return m_fdata->ptr[pos];
		}

		[[nodiscard]] const_reference operator[]( size_t pos ) const noexcept {
			return m_fdata->ptr[pos];
		}

		[[nodiscard]] constexpr pointer data( ) noexcept {
			return m_fdata->ptr;
		}

		[[nodiscard]] constexpr const_pointer data( ) const noexcept {
			return m_fdata->ptr;
		}

		[[nodiscard]] constexpr size_type size( ) const noexcept {
			return m_fdata->size;
		}

		[[nodiscard]] constexpr bool empty( ) const noexcept {
			return not( *this ) or m_fdata->size == 0;
		}

		constexpr explicit operator bool( ) const noexcept {
			return m_fdata->is_open;
		}

		operator std::basic_string_view<T>( ) const {
			return { data( ), size( ) };
		}

		operator std::basic_string_view<T>( ) {
			return { data( ), size( ) };
		}
	};
#endif
} // namespace daw::filesystem
