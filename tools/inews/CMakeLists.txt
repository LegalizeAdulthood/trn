add_library(inews-common
    post_response.cpp include/inews/post_response.h
)
target_include_directories(inews-common PUBLIC include)
target_folder(inews-common "Libraries")

add_executable(inews inews.cpp)
target_include_directories(inews PRIVATE "$<TARGET_PROPERTY:libtrn,INTERFACE_INCLUDE_DIRECTORIES>")
target_link_libraries(inews PUBLIC nntp tool PRIVATE inews-common fmt::fmt)
target_folder(inews "Tools")
trn_install_action(trn_back_up_installed "$<TARGET_FILE:inews>" "${CMAKE_INSTALL_BINDIR}")
install(TARGETS inews DESTINATION ${CMAKE_INSTALL_BINDIR})

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
