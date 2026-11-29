
find_path(LIBOBS_INCLUDE_DIR
	NAMES obs-module.h obs/obs-module.h
	HINTS "${LIBOBS_ROOT}"
	PATH_SUFFIXES include include/obs
)

find_library(LIBOBS_LIBRARY
	NAMES libobs obs
	HINTS "${LIBOBS_ROOT}"
	PATH_SUFFIXES lib lib64 build/lib bin bin/64bit
)

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(LibObs
	REQUIRED_VARS LIBOBS_INCLUDE_DIR LIBOBS_LIBRARY
)

if(LibObs_FOUND)
	set(LIBOBS_INCLUDE_DIRS "${LIBOBS_INCLUDE_DIR}")
	set(LIBOBS_LIBRARIES "${LIBOBS_LIBRARY}")
	if(NOT TARGET libobs)
		add_library(libobs UNKNOWN IMPORTED)
		set_target_properties(libobs PROPERTIES
			IMPORTED_LOCATION "${LIBOBS_LIBRARY}"
			INTERFACE_INCLUDE_DIRECTORIES "${LIBOBS_INCLUDE_DIR}"
		)
	endif()
endif()
