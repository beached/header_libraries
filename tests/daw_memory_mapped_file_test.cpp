// Copyright (c) Darrell Wright
//
// Distributed under the Boost Software License, Version 1.0. (See accompanying
// file LICENSE or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// Official repository: https://github.com/beached/header_libraries
//

#include <daw/daw_ensure.h>
#include <daw/daw_memory_mapped_file.h>

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>

namespace {
#if defined( _MSC_VER ) or defined( __MINGW32__ )
#define DAW_TEST_WINDOWS
#endif

	using mapped_file = daw::filesystem::memory_mapped_file_t<char>;

	constexpr std::string_view test_data = "This is a test\n";

	void create_file( std::string const &file_name, std::string_view data ) {
		// Binary so that the size is the same on every platform
		auto fs = std::ofstream( file_name, std::ios::binary | std::ios::trunc );
		daw_ensure( fs );
		fs.write( data.data( ), static_cast<std::streamsize>( data.size( ) ) );
		fs.close( );
		daw_ensure( fs );
	}

	std::string_view contents( mapped_file const &file ) {
		return { file.data( ), file.size( ) };
	}

	void clear_last_error( ) {
#if defined( DAW_TEST_WINDOWS )
		::SetLastError( 0 );
#else
		errno = 0;
#endif
	}

	long last_error( ) {
#if defined( DAW_TEST_WINDOWS )
		return static_cast<long>( ::GetLastError( ) );
#else
		return errno;
#endif
	}

#if defined( DAW_TEST_WINDOWS )
	constexpr long error_not_found = ERROR_FILE_NOT_FOUND;
#else
	constexpr long error_not_found = ENOENT;
#endif

	/// Something that grows when files or mappings are leaked
	long open_handles( ) {
#if defined( DAW_TEST_WINDOWS )
		DWORD count = 0;
		daw_ensure( ::GetProcessHandleCount( ::GetCurrentProcess( ), &count ) );
		return static_cast<long>( count );
#else
		// The lowest unused descriptor
		int const fid = ::open( "/dev/null", O_RDONLY );
		daw_ensure( fid >= 0 );
		::close( fid );
		return fid;
#endif
	}

	void daw_memory_mapped_file_001( std::string const &file_name ) {
		create_file( file_name, test_data );
		auto test =
		  daw::filesystem::memory_mapped_file_t<std::uint8_t>{ file_name };
		auto test2 = std::move( test );
		test = std::move( test2 );
		daw_ensure( test );
		daw_ensure( test.size( ) == test_data.size( ) );
		daw_ensure( test[0] == static_cast<std::uint8_t>( 'T' ) );
	}

	void test_read( std::string const &file_name ) {
		create_file( file_name, test_data );
		auto const file = mapped_file{ file_name };
		daw_ensure( file );
		daw_ensure( not file.empty( ) );
		daw_ensure( contents( file ) == test_data );
	}

	void test_read_write( std::string const &file_name ) {
		create_file( file_name, test_data );
		{
			auto file =
			  mapped_file{ file_name, daw::filesystem::open_mode::read_write };
			daw_ensure( file );
			file[0] = 't';
		}
		auto const file = mapped_file{ file_name };
		daw_ensure( file );
		daw_ensure( file[0] == 't' );
		daw_ensure( contents( file ).substr( 1 ) == test_data.substr( 1 ) );
	}

	void test_empty_file( std::string const &file_name ) {
		create_file( file_name, "" );
		for( auto mode : { daw::filesystem::open_mode::read,
		                   daw::filesystem::open_mode::read_write } ) {
			auto file = mapped_file{ };
			daw_ensure( file.open( file_name, mode ) );
			daw_ensure( file );
			daw_ensure( file.empty( ) );
			daw_ensure( file.size( ) == 0 );
			daw_ensure( file.data( ) == nullptr );
		}
	}

	void ensure_not_open( mapped_file &file ) {
		auto const &cfile = file;
		daw_ensure( not cfile );
		daw_ensure( cfile.empty( ) );
		daw_ensure( cfile.size( ) == 0 );
		daw_ensure( cfile.data( ) == nullptr );
		daw_ensure( file.data( ) == nullptr );
		daw_ensure( static_cast<std::string_view>( cfile ).empty( ) );
#if not defined( DAW_TEST_WINDOWS )
		daw_ensure( file.begin( ) == file.end( ) );
		daw_ensure( cfile.begin( ) == cfile.end( ) );
		daw_ensure( cfile.cbegin( ) == cfile.cend( ) );
#endif
	}

	void test_not_open( std::string const &file_name ) {
		create_file( file_name, test_data );
		auto file = mapped_file{ };
		ensure_not_open( file );

		// Moved from, by construction and by assignment
		daw_ensure( file.open( file_name ) );
		auto file2 = std::move( file );
		ensure_not_open( file );
		daw_ensure( contents( file2 ) == test_data );
		file = std::move( file2 );
		ensure_not_open( file2 );
		daw_ensure( contents( file ) == test_data );

		// Assigning to itself changes nothing
		auto &same = file;
		file = std::move( same );
		daw_ensure( contents( file ) == test_data );

		// Assigning one that is not open closes the file
		file = mapped_file{ };
		ensure_not_open( file );
		file = std::move( file2 );
		ensure_not_open( file );

		// It can be used again
		daw_ensure( file.open( file_name ) );
		daw_ensure( contents( file ) == test_data );
	}

	void test_missing_file( ) {
		auto file = mapped_file{ };
		clear_last_error( );
		daw_ensure( not file.open( "./daw_mmf_does_not_exist.txt" ) );
		daw_ensure( last_error( ) == error_not_found );
		daw_ensure( not file );
		daw_ensure( file.empty( ) );
		daw_ensure( file.size( ) == 0 );
	}

	void test_directory( ) {
		auto file = mapped_file{ };
		clear_last_error( );
		daw_ensure( not file.open( "." ) );
		daw_ensure( last_error( ) != 0 );
		daw_ensure( not file );
	}

	void test_reopen( std::string const &file_name ) {
		create_file( file_name, test_data );
		auto file = mapped_file{ };
		daw_ensure( file.open( file_name ) );
		// The same file again
		daw_ensure( file.open( file_name ) );
		daw_ensure( contents( file ) == test_data );
		// A failure leaves nothing open and still has the reason
		clear_last_error( );
		daw_ensure( not file.open( "./daw_mmf_does_not_exist.txt" ) );
		daw_ensure( last_error( ) == error_not_found );
		daw_ensure( not file );
		daw_ensure( file.open( file_name ) );
		daw_ensure( contents( file ) == test_data );
	}

	void test_other_readers( std::string const &file_name ) {
		create_file( file_name, test_data );
		auto reader = std::ifstream( file_name, std::ios::binary );
		daw_ensure( reader );
		auto const file0 = mapped_file{ file_name };
		auto const file1 = mapped_file{ file_name };
		daw_ensure( contents( file0 ) == test_data );
		daw_ensure( contents( file1 ) == test_data );
	}

	void test_no_leaks( std::string const &file_name,
	                    std::string const &empty_name ) {
		create_file( file_name, test_data );
		create_file( empty_name, "" );
		auto const open_all = [&] {
			auto file = mapped_file{ };
			daw_ensure( file.open( file_name ) );
			daw_ensure( file.open( empty_name ) );
			daw_ensure( not file.open( "." ) );
			daw_ensure( not file.open( "./daw_mmf_does_not_exist.txt" ) );
			daw_ensure( file.open( file_name ) );
		};
		// The first use can open things that the system keeps
		open_all( );
		auto const before = open_handles( );
		constexpr int count = 100;
		for( int n = 0; n < count; ++n ) {
			open_all( );
		}
		// Other threads of the system can open a few handles on Windows
		daw_ensure( open_handles( ) - before < count / 2 );
	}

#if defined( DAW_TEST_WINDOWS )
	void test_wide_path( std::string const &file_name ) {
		create_file( file_name, test_data );
		auto const wide_name = std::wstring( file_name.begin( ), file_name.end( ) );
		auto file = mapped_file{ };
		daw_ensure( file.open( daw::wstring_view( wide_name ) ) );
		daw_ensure( contents( file ) == test_data );
		auto const file2 = mapped_file{ daw::wstring_view( wide_name ) };
		daw_ensure( contents( file2 ) == test_data );
	}
#else
	void test_posix_not_files( ) {
		auto file = mapped_file{ };
		clear_last_error( );
		daw_ensure( not file.open( "/dev/null" ) );
		daw_ensure( last_error( ) == ENODEV );
		daw_ensure( not file );
#if defined( __linux__ )
		// It has contents but no size, so it must not look like an empty file
		if( std::ifstream( "/proc/self/status" ) ) {
			clear_last_error( );
			daw_ensure( not file.open( "/proc/self/status" ) );
			daw_ensure( last_error( ) != 0 );
			daw_ensure( not file );
		}
#endif
	}
#endif
} // namespace

int main( ) {
	auto const file_name = std::string( "./daw_mmf_test.txt" );
	auto const empty_name = std::string( "./daw_mmf_test_empty.txt" );
	daw_memory_mapped_file_001( file_name );
	test_read( file_name );
	test_read_write( file_name );
	test_empty_file( empty_name );
	test_not_open( file_name );
	test_missing_file( );
	test_directory( );
	test_reopen( file_name );
	test_other_readers( file_name );
	test_no_leaks( file_name, empty_name );
#if defined( DAW_TEST_WINDOWS )
	test_wide_path( file_name );
#else
	test_posix_not_files( );
#endif
	(void)std::remove( file_name.c_str( ) );
	(void)std::remove( empty_name.c_str( ) );
}
