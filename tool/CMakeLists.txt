add_library(tool
    util3.cpp include/tool/util3.h
)
target_include_directories(tool PUBLIC include)
target_include_directories(tool PRIVATE "$<TARGET_PROPERTY:libtrn,INTERFACE_INCLUDE_DIRECTORIES>")
target_link_libraries(tool PUBLIC nntp PRIVATE fmt::fmt)
target_folder(tool "Libraries")

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
