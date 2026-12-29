add_executable(nntplist nntplist.cpp)
target_include_directories(nntplist PRIVATE "$<TARGET_PROPERTY:libtrn,INTERFACE_INCLUDE_DIRECTORIES>")
target_link_libraries(nntplist PUBLIC nntp tool PRIVATE fmt::fmt)
target_folder(nntplist "Tools")
install(TARGETS nntplist DESTINATION ${CMAKE_INSTALL_BINDIR})

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
