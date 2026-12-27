# Churrera '81
# Copyleft 2026 The Mojon Twins
#
# Only needs FLTK 1.4: an installed one (-DFLTK_DIR=...), its source
# (-DFLTK_SOURCE=...), or it is downloaded and built with this, and linked
# statically. See build.sh.

cmake_minimum_required (VERSION 3.15)
project (churrera81 CXX C)

set (CMAKE_CXX_STANDARD 17)
set (CMAKE_CXX_STANDARD_REQUIRED ON)
if (NOT CMAKE_BUILD_TYPE)
	set (CMAKE_BUILD_TYPE Release)
endif ()

find_package (FLTK 1.4 CONFIG QUIET)
if (NOT FLTK_FOUND)
	foreach (o BUILD_TEST BUILD_EXAMPLES BUILD_FLUID BUILD_FLTK_OPTIONS BUILD_GL BUILD_FORMS BACKEND_WAYLAND USE_PANGO GRAPHICS_CAIRO USE_SYSTEM_LIBPNG USE_SYSTEM_ZLIB USE_SYSTEM_LIBJPEG BUILD_SHARED_LIBS)
		set (FLTK_${o} OFF CACHE BOOL "" FORCE)
	endforeach ()
	if (FLTK_SOURCE)
		add_subdirectory (${FLTK_SOURCE} fltk EXCLUDE_FROM_ALL)
	else ()
		include (FetchContent)
		FetchContent_Declare (fltk GIT_REPOSITORY https://github.com/fltk/fltk.git GIT_TAG release-1.4.4 GIT_SHALLOW TRUE)
		FetchContent_MakeAvailable (fltk)
	endif ()
endif ()

# zlib comes with FLTK, or it is the one of the system
if (TARGET fltk::z)
	set (ZLIB fltk::z)
	# Its functions have other names, so it needs its own zlib.h
	get_target_property (Z_FOLDER fltk::z SOURCE_DIR)
	include_directories (BEFORE ${Z_FOLDER})
else ()
	set (ZLIB z)
endif ()

# The formats of the messages are translated: they are not literals
add_compile_options (-Wno-format-security)
add_executable (churrera81 WIN32 src/main.cpp src/files.cpp src/gfx.cpp src/gfxeditor.cpp
	src/project.cpp src/json.cpp src/base64.cpp src/process.cpp src/unzip.cpp src/pages.cpp src/screeneditor.cpp src/look.cpp src/i18n.cpp src/i18n_es.cpp
	src/codeeditor.cpp src/scripteditor.cpp src/tileview.cpp)
target_link_libraries (churrera81 PRIVATE fltk::images fltk::fltk ${ZLIB})
if (MINGW)
	# A program that needs no DLLs
	target_link_options (churrera81 PRIVATE -static -static-libgcc -static-libstdc++)
else ()
	target_link_options (churrera81 PRIVATE -static-libstdc++ -static-libgcc)
endif ()

add_executable (gfx_test EXCLUDE_FROM_ALL tests/gfx_test.cpp src/gfx.cpp src/files.cpp src/i18n.cpp src/i18n_es.cpp)
add_executable (project_test EXCLUDE_FROM_ALL tests/project_test.cpp src/project.cpp src/json.cpp src/base64.cpp src/unzip.cpp src/files.cpp src/i18n.cpp src/i18n_es.cpp)
target_link_libraries (project_test PRIVATE ${ZLIB})
