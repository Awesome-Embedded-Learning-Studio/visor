# Select the command-line dialect, not the operating system: clang-cl speaks
# MSVC, while Clang in GNU mode and GCC (including MinGW) take GNU-style flags.
if(VISOR_SANITIZE AND VISOR_TSAN)
    message(FATAL_ERROR "visor: VISOR_SANITIZE 与 VISOR_TSAN 互斥，请分目录构建")
endif()

if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    include("${CMAKE_CURRENT_LIST_DIR}/compilers/MSVC.cmake")
elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$")
    include("${CMAKE_CURRENT_LIST_DIR}/compilers/GNUStyle.cmake")
else()
    message(FATAL_ERROR "visor: 不支持的 C++ 编译器 ${CMAKE_CXX_COMPILER_ID}")
endif()
