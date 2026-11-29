# VISOR_SANITIZE means ASan + UBSan together, not just the MSVC ASan subset.
if(VISOR_SANITIZE OR VISOR_TSAN)
    message(FATAL_ERROR "visor: MSVC 风格工具链不支持当前的 ASan+UBSan 或 TSan 构建档")
endif()

# CMake defaults to /EHsc. Remove it in this directory to avoid contradictory
# switches without rewriting the caller's cache or parent project settings.
string(REGEX REPLACE "(^|[ \t])/EHsc([ \t]|$)" " " CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
add_compile_options(/W4 /WX /utf-8
    $<$<COMPILE_LANGUAGE:CXX>:/EHs-c->
    $<$<COMPILE_LANGUAGE:CXX>:/GR->
    $<$<COMPILE_LANGUAGE:CXX>:/Zc:threadSafeInit->
    $<$<COMPILE_LANGUAGE:CXX>:/Zc:__cplusplus>)
add_compile_definitions($<$<COMPILE_LANGUAGE:CXX>:_HAS_EXCEPTIONS=0>)

set(VISOR_VENDOR_WARNING_OPTIONS /w /WX-)
# Only apply where portable C stdio is used. Keep /WX and other warnings on.
set(VISOR_STANDARD_CRT_DEFINITIONS _CRT_SECURE_NO_WARNINGS)
