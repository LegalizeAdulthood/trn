add_library(util
    env.cpp include/util/env.h include/util/env-internal.h
    util2.cpp include/util/util2.h
)
source_group("CMake Scripts" REGULAR_EXPRESSION "^.*\\.cmake$")
source_group("Template Files" REGULAR_EXPRESSION "^.*\\.in$")
if(WIN32)
    target_compile_definitions(util PUBLIC _CRT_DECLARE_NONSTDC_NAMES=1 _CRT_INTERNAL_NONSTDC_NAMES=1)
endif()
target_include_directories(util PUBLIC include)
target_include_directories(util PRIVATE
    "$<TARGET_PROPERTY:libtrn,INTERFACE_INCLUDE_DIRECTORIES>"
    "$<TARGET_PROPERTY:tool,INTERFACE_INCLUDE_DIRECTORIES>")
target_link_libraries(util PUBLIC config wildmat PRIVATE fmt::fmt)
target_parallel_build(util)
target_folder(util "Libraries")
