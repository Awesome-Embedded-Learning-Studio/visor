# Visor's build configuration, merged by tools/build-config/config_ladder.py.
#
# The ladder is three TOML files, lowest priority first: config/base.toml,
# config/profiles/<VISOR_PROFILE>.toml, and the gitignored visor.local.toml.
# The Python side does all reading, validation and merging with the standard
# library alone (tomllib since 3.11), and writes a fragment of set() calls.
# This file includes that fragment and touches no text: CMake reads variables,
# it does not parse configuration.
#
# VISOR_PROFILE and VISOR_LOCAL_CONFIG stay on the command line because they
# select which files to read, which no file can decide for itself. Feature
# switches do not: a -DVISOR_ENABLE_* is refused with a warning, because cache
# entries are sticky and "file says off, cache says on" is the confusion the
# ladder exists to remove.

set(VISOR_PROFILE "" CACHE STRING
    "配置档名，对应 config/profiles/<名字>.toml；留空只用 config/base.toml")
option(VISOR_LOCAL_CONFIG "读取个人覆盖文件 visor.local.toml" ON)
set(VISOR_LOCAL_FILE "${PROJECT_SOURCE_DIR}/visor.local.toml" CACHE FILEPATH
    "个人覆盖文件的位置，验收与 CI 把它关掉")

find_package(Python3 3.11 COMPONENTS Interpreter REQUIRED)

set(_ladder_out "${CMAKE_BINARY_DIR}/generated/visor/config_ladder.cmake")
set(_ladder_args
    "${PROJECT_SOURCE_DIR}/tools/build-config/config_ladder.py"
    --repo "${PROJECT_SOURCE_DIR}"
    --out "${_ladder_out}")
# An empty string does not survive a CMake list: it vanishes, and the flag
# that carried it arrives at Python with no argument. So each flag is only
# passed when there is a value to pass.
if(VISOR_PROFILE)
    list(APPEND _ladder_args --profile "${VISOR_PROFILE}")
endif()
if(VISOR_LOCAL_CONFIG)
    list(APPEND _ladder_args --local "${VISOR_LOCAL_FILE}")
endif()

execute_process(
    COMMAND "${Python3_EXECUTABLE}" ${_ladder_args}
    RESULT_VARIABLE _ladder_status
    ERROR_VARIABLE _ladder_stderr
    OUTPUT_VARIABLE _ladder_stdout)
if(NOT _ladder_status EQUAL 0)
    string(STRIP "${_ladder_stderr}" _ladder_stderr)
    message(FATAL_ERROR "visor: 构建配置没能合并。\n${_ladder_stderr}")
endif()

include("${_ladder_out}")

# Echo the merge at configure time, read from the fragment rather than from
# the script's stderr: an execute_process capture is a CMake list, and the
# semicolons in a hosts line would split it into pieces.
message(STATUS "visor config: layers = ${VISOR_CONFIG_SUMMARY_LAYERS}")
message(STATUS "visor config: hosts = ${VISOR_CONFIG_SUMMARY_HOSTS}")
message(STATUS "visor config: ${VISOR_CONFIG_SUMMARY_SWITCHES}")
message(STATUS "visor config: fingerprint = ${VISOR_CONFIG_SUMMARY_FINGERPRINT}")

# The generated header carries the fingerprint into the compile, so a binary
# can say which feature set it was built under.
if(VISOR_ENABLE_IMAGE_PNG)
    set(VISOR_CONFIG_IMAGE_PNG_CXX "true")
else()
    set(VISOR_CONFIG_IMAGE_PNG_CXX "false")
endif()
configure_file("${PROJECT_SOURCE_DIR}/cmake/build_config.hpp.in"
               "${CMAKE_BINARY_DIR}/generated/visor/build_config.hpp" @ONLY)

# A feature flag on the command line is not part of the ladder. Warn once and
# clear the cache entry, so the warning does not repeat on every configure.
get_directory_property(_cache_vars CACHE_VARIABLES)
foreach(_var IN LISTS _cache_vars)
    if(_var MATCHES "^VISOR_ENABLE_")
        message(WARNING
            "visor: 忽略命令行 -D${_var}。功能开关只从 config/ 与 visor.local.toml 读，"
            "要改就改配置档，别在命令行上覆盖。")
        unset(${_var} CACHE)
    endif()
endforeach()
