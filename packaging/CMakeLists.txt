# This software is copyrighted as detailed in the LICENSE file.
# Copyright (c) 2026, Richard Thomson

configure_file("${PROJECT_SOURCE_DIR}/INIT.txt" INIT COPYONLY)

get_directory_property(trn_private_lib_install_dir
    DIRECTORY "${PROJECT_SOURCE_DIR}/libs/config/data"
    DEFINITION trn_private_lib_install_dir)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/INIT"
    DESTINATION "${trn_private_lib_install_dir}")

if(BUILD_TESTING AND NOT IS_ABSOLUTE "${CMAKE_INSTALL_BINDIR}"
        AND NOT IS_ABSOLUTE "${CMAKE_INSTALL_DOCDIR}")
    add_test(NAME InstallTest.helpLocation
        COMMAND "${CMAKE_COMMAND}"
            "-DDATA_BUILD_DIR=$<TARGET_PROPERTY:data,BINARY_DIR>"
            "-DCONFIG=$<CONFIG>"
            "-DSTAGE=${CMAKE_CURRENT_BINARY_DIR}/helpLocation"
            "-DPRIVATE_LIB=${trn_private_lib_install_dir}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/test_install.cmake")
    set_tests_properties(InstallTest.helpLocation PROPERTIES LABELS trn TIMEOUT 60)
endif()
