set(PI_SYSROOT "" CACHE PATH "Path to the synced Raspberry Pi ARM64 sysroot")
if(PI_SYSROOT STREQUAL "")
    foreach(sysroot_env ARTEMIS_ARM64_SYSROOT ARM_SYSROOT PI_SYSROOT)
        if(NOT "$ENV{${sysroot_env}}" STREQUAL "")
            set(PI_SYSROOT "$ENV{${sysroot_env}}")
            break()
        endif()
    endforeach()
endif()
if(PI_SYSROOT STREQUAL "")
    set(PI_SYSROOT "/opt/pi-sysroot")
endif()
file(REAL_PATH "${PI_SYSROOT}" PI_SYSROOT)
if(NOT EXISTS "${PI_SYSROOT}/usr/include" OR NOT EXISTS "${PI_SYSROOT}/lib")
    message(FATAL_ERROR "PI_SYSROOT is not a synced Debian ARM64 sysroot: ${PI_SYSROOT}")
endif()

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(CMAKE_SYSROOT "${PI_SYSROOT}")

# Select the cross compiler matching the target's libstdc++ development files.
file(GLOB PI_CXX_VERSION_DIRS
    RELATIVE "${PI_SYSROOT}/usr/include/c++"
    "${PI_SYSROOT}/usr/include/c++/[0-9]*")
list(FILTER PI_CXX_VERSION_DIRS INCLUDE REGEX "^[0-9]+$")
list(SORT PI_CXX_VERSION_DIRS COMPARE NATURAL ORDER DESCENDING)
if(NOT PI_CXX_VERSION_DIRS)
    message(FATAL_ERROR
        "The ARM64 sysroot has no versioned libstdc++ development headers under usr/include/c++. "
        "Install build-essential on the target and sync the sysroot again.")
endif()
list(GET PI_CXX_VERSION_DIRS 0 PI_GCC_MAJOR)
find_program(PI_C_COMPILER
    NAMES "aarch64-linux-gnu-gcc-${PI_GCC_MAJOR}"
    NO_CACHE NO_CMAKE_FIND_ROOT_PATH)
find_program(PI_CXX_COMPILER
    NAMES "aarch64-linux-gnu-g++-${PI_GCC_MAJOR}"
    NO_CACHE NO_CMAKE_FIND_ROOT_PATH)
if(NOT PI_C_COMPILER OR NOT PI_CXX_COMPILER)
    message(FATAL_ERROR
        "The sysroot uses GCC ${PI_GCC_MAJOR}, but the matching ARM64 cross compiler is not installed. "
        "Run ./plugin.sh -i from the repository root.")
endif()
set(CMAKE_C_COMPILER "${PI_C_COMPILER}")
set(CMAKE_CXX_COMPILER "${PI_CXX_COMPILER}")

set(PI_MULTIARCH_LIBDIR "${PI_SYSROOT}/lib/aarch64-linux-gnu")
set(PI_MULTIARCH_USR_LIBDIR "${PI_SYSROOT}/usr/lib/aarch64-linux-gnu")
set(PI_MULTIARCH_INCLUDEDIR "${PI_SYSROOT}/usr/include/aarch64-linux-gnu")

set(CMAKE_FIND_ROOT_PATH "${PI_SYSROOT}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# Scope target pkg-config variables to the cross-build so JUCE's native
# juceaide helper continues to use the host headers and libraries.
set(PKG_CONFIG_EXECUTABLE
    "${CMAKE_CURRENT_LIST_DIR}/pkg-config-aarch64"
    CACHE FILEPATH "Target-aware pkg-config wrapper" FORCE)

# --sysroot supplies usr/include in the compiler's standard search order.
# Adding it with -isystem puts it before relocated libstdc++ headers and
# breaks their #include_next <stdlib.h> / <math.h> lookups.
string(APPEND CMAKE_C_FLAGS_INIT
    " -isystem ${PI_MULTIARCH_INCLUDEDIR}")
string(APPEND CMAKE_CXX_FLAGS_INIT
    " -isystem ${PI_MULTIARCH_INCLUDEDIR}")
include_directories(SYSTEM "${PI_MULTIARCH_INCLUDEDIR}")
link_directories(BEFORE "${PI_MULTIARCH_USR_LIBDIR}" "${PI_MULTIARCH_LIBDIR}")
add_link_options("-L${PI_MULTIARCH_USR_LIBDIR}" "-L${PI_MULTIARCH_LIBDIR}")
foreach(linker_flags CMAKE_EXE_LINKER_FLAGS_INIT CMAKE_SHARED_LINKER_FLAGS_INIT CMAKE_MODULE_LINKER_FLAGS_INIT)
    string(APPEND ${linker_flags}
        " -L${PI_MULTIARCH_LIBDIR} -L${PI_MULTIARCH_USR_LIBDIR}"
        " -Wl,-rpath-link,${PI_MULTIARCH_LIBDIR} -Wl,-rpath-link,${PI_MULTIARCH_USR_LIBDIR}")
endforeach()
