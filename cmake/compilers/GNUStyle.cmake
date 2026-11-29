# Shared by GCC and Clang with a GNU-style command line.
add_compile_options(-Wall -Wextra -Werror
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
    $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>
    $<$<COMPILE_LANGUAGE:CXX>:-fno-threadsafe-statics>)

set(VISOR_VENDOR_WARNING_OPTIONS -w -Wno-error)
set(VISOR_STANDARD_CRT_DEFINITIONS "")

if(VISOR_SANITIZE)
    add_compile_options(-fsanitize=address,undefined)
    add_link_options(-fsanitize=address,undefined)
endif()

if(VISOR_TSAN)
    add_compile_options(-fsanitize=thread)
    add_link_options(-fsanitize=thread)
endif()
