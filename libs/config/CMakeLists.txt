find_package(Boost CONFIG REQUIRED COMPONENTS process)
find_package(strong_type CONFIG REQUIRED)
if(NOT WIN32)
    find_package(Curses REQUIRED)
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/cmake")
include(configure_trn)
configure_trn()

add_library(config
    common.cpp include/config/common.h
    include/config/config2.h
    include/config/file_access.h
    include/config/filename.h
    include/config/get_domain_name.h
    include/config/get_local_hostname.h
    include/config/get_user_info.h
    include/config/msdos.h
    include/config/path_list.h
    include/config/process.h
    include/config/shell.h
    include/config/signal.h
    include/config/SigIntHolder.h
    include/config/term_caps.h
    include/config/terminal_input.h
    include/config/terminal_mode.h
    include/config/typedef.h
    cmake/config.h.in
    cmake/configure_trn.cmake
    cmake/env.putenv_s.h.in
    cmake/env.setenv.h.in
    cmake/fdio.fcntl.h.in
    cmake/fdio.io.h.in
    cmake/file_access.io.cpp.in
    cmake/file_access.unistd.cpp.in
    cmake/filename.posix.cpp.in
    cmake/filename.windows.cpp.in
    cmake/get_domain_name.unistd.cpp.in
    cmake/get_domain_name.windows.cpp.in
    cmake/get_local_hostname.unistd.cpp.in
    cmake/get_local_hostname.winsock2.cpp.in
    cmake/get_user_info.lm.cpp.in
    cmake/get_user_info.pwd.cpp.in
    cmake/process.posix.cpp.in
    cmake/process.windows.cpp.in
    cmake/resolve_startup_account.cpp.in
    cmake/shell.posix.cpp.in
    cmake/shell.windows.cpp.in
    cmake/SigIntHolder.posix.cpp.in
    cmake/SigIntHolder.windows.cpp.in
    cmake/pipe_io.standard.h.in
    cmake/pipe_io.underscore.h.in
    cmake/string_case_compare.strings.h.in
    cmake/string_case_compare.manual.h.in
    cmake/term_caps.posix.cpp.in
    cmake/term_caps.windows.cpp.in
    cmake/terminal_input.posix.cpp.in
    cmake/terminal_input.windows.cpp.in
    cmake/terminal_mode.posix.cpp.in
    cmake/terminal_mode.windows.cpp.in
    "${CMAKE_CURRENT_BINARY_DIR}/include/config/config.h"
    "${CMAKE_CURRENT_BINARY_DIR}/include/config/env.h"
    "${CMAKE_CURRENT_BINARY_DIR}/include/config/fdio.h"
    "${CMAKE_CURRENT_BINARY_DIR}/file_access.cpp"
    "${CMAKE_CURRENT_BINARY_DIR}/filename.cpp"
    "${CMAKE_CURRENT_BINARY_DIR}/get_domain_name.cpp"
    "${CMAKE_CURRENT_BINARY_DIR}/get_local_hostname.cpp"
    "${CMAKE_CURRENT_BINARY_DIR}/get_user_info.cpp"
    "${CMAKE_CURRENT_BINARY_DIR}/process.cpp"
    "${CMAKE_CURRENT_BINARY_DIR}/resolve_startup_account.cpp"
    "${CMAKE_CURRENT_BINARY_DIR}/shell.cpp"
    "${CMAKE_CURRENT_BINARY_DIR}/SigIntHolder.cpp"
    "${CMAKE_CURRENT_BINARY_DIR}/term_caps.cpp"
    "${CMAKE_CURRENT_BINARY_DIR}/terminal_input.cpp"
    "${CMAKE_CURRENT_BINARY_DIR}/terminal_mode.cpp"
    "${CMAKE_CURRENT_BINARY_DIR}/path_list.cpp"
    "${CMAKE_CURRENT_BINARY_DIR}/include/config/pipe_io.h"
    "${CMAKE_CURRENT_BINARY_DIR}/include/config/string_case_compare.h" ${STRING_CASE_COMPARE_SOURCES}
)
if(DEBUG)
    target_sources(config PRIVATE debug.cpp)
endif()
target_include_directories(config PUBLIC "${CMAKE_CURRENT_BINARY_DIR}/include" include)
target_compile_definitions(config PUBLIC STRONG_HAS_FMT_FORMAT=0)
target_link_libraries(config PUBLIC strong_type::strong_type PRIVATE Boost::process fmt::fmt ${LOCAL_HOSTNAME_LIBRARY})
if(GET_USER_INFO_LIBRARIES)
    target_link_libraries(config PRIVATE ${GET_USER_INFO_LIBRARIES})
endif()
if(NOT WIN32)
    if(CURSES_INCLUDE_DIRS)
        target_include_directories(config PRIVATE ${CURSES_INCLUDE_DIRS})
    endif()
    if(CURSES_CFLAGS)
        target_compile_options(config PRIVATE ${CURSES_CFLAGS})
    endif()
    target_link_libraries(config PRIVATE ${CURSES_LIBRARIES})
endif()
target_parallel_build(config)
target_folder(config "Libraries")
source_group("CMake Templates" REGULAR_EXPRESSION "^.*\\.in$")
source_group("CMake Scripts" REGULAR_EXPRESSION "^.*\\.cmake$")

add_subdirectory(data)
add_subdirectory(legacy)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
