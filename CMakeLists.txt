cmake_minimum_required(VERSION 3.16)

project(blot VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Build type" FORCE)
endif()

include(GNUInstallDirs)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

add_library(blot MODULE
	src/blot-plugin.cpp
	src/blot-filter.cpp
)

set_target_properties(blot PROPERTIES
	PREFIX ""
	OUTPUT_NAME "blot"
)

target_include_directories(blot PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

if(WIN32)
	set(LIBOBS_ROOT "" CACHE PATH "Root of OBS SDK / OBS build directory")

	if(NOT LIBOBS_ROOT)
		message(FATAL_ERROR "Set -DLIBOBS_ROOT=<OBS SDK or build directory>")
	endif()

	set(BLOT_OBS_INCLUDE "${LIBOBS_ROOT}/include" CACHE PATH
		"Directory containing obs-module.h (or an obs/ subdirectory with it)")

	if(NOT EXISTS "${BLOT_OBS_INCLUDE}/obs-module.h" AND
	   NOT EXISTS "${BLOT_OBS_INCLUDE}/obs/obs-module.h")
		message(FATAL_ERROR "obs-module.h not found in ${BLOT_OBS_INCLUDE}")
	endif()

	target_include_directories(blot PRIVATE "${BLOT_OBS_INCLUDE}")

	get_filename_component(_blot_include_parent "${BLOT_OBS_INCLUDE}" DIRECTORY)
	target_include_directories(blot PRIVATE "${_blot_include_parent}")

	find_library(BLOT_OBS_LIBRARY NAMES libobs obs
		PATHS
			"${LIBOBS_ROOT}/lib"
			"${LIBOBS_ROOT}/lib64"
			"${LIBOBS_ROOT}/build/lib"
			"${LIBOBS_ROOT}/bin"
			"${LIBOBS_ROOT}/bin/64bit"
		NO_DEFAULT_PATH
	)

	if(NOT BLOT_OBS_LIBRARY)
		message(FATAL_ERROR "libobs library not found under ${LIBOBS_ROOT}")
	endif()

	target_link_libraries(blot PRIVATE "${BLOT_OBS_LIBRARY}")
else()
	find_package(libobs QUIET)
	find_package(LibObs QUIET)

	if(TARGET OBS::libobs)
		target_link_libraries(blot PRIVATE OBS::libobs)
	elseif(TARGET libobs)
		target_link_libraries(blot PRIVATE libobs)
	elseif(LIBOBS_LIBRARIES OR libobs_LIBRARIES)
		target_include_directories(blot PRIVATE ${LIBOBS_INCLUDE_DIRS} ${libobs_INCLUDE_DIRS})
		target_link_libraries(blot PRIVATE ${LIBOBS_LIBRARIES} ${libobs_LIBRARIES})
	else()
		message(FATAL_ERROR
			"libobs not found. Install libobs-dev / obs-studio-devel, "
			"or pass -DCMAKE_PREFIX_PATH=<OBS install prefix>")
	endif()
endif()

if(WIN32)
	install(TARGETS blot
		RUNTIME DESTINATION "obs-plugins/64bit"
		LIBRARY DESTINATION "obs-plugins/64bit"
	)
	install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/data/"
		DESTINATION "data/obs-plugins/blot"
	)
else()
	install(TARGETS blot LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}/obs-plugins")
	install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/data/"
		DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/obs/obs-plugins/blot"
	)
endif()
