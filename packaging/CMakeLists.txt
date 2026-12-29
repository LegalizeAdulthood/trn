# This software is copyrighted as detailed in the LICENSE file.
# Copyright (c) 2026, Richard Thomson

configure_file("${PROJECT_SOURCE_DIR}/INIT.txt" INIT COPYONLY)

get_directory_property(trn_private_lib_install_dir
    DIRECTORY "${PROJECT_SOURCE_DIR}/libs/config/data"
    DEFINITION trn_private_lib_install_dir)
trn_install_action(trn_install_site_file "${CMAKE_CURRENT_BINARY_DIR}/INIT"
    "${trn_private_lib_install_dir}")

if(BUILD_TESTING AND NOT IS_ABSOLUTE "${CMAKE_INSTALL_BINDIR}"
        AND NOT IS_ABSOLUTE "${CMAKE_INSTALL_MANDIR}"
        AND NOT IS_ABSOLUTE "${CMAKE_INSTALL_DOCDIR}")
    foreach(case IN ITEMS helpLocation preservesSiteFiles backsUpPrograms)
        add_test(NAME InstallTest.${case}
            COMMAND "${CMAKE_COMMAND}"
                "-DDATA_BUILD_DIR=$<TARGET_PROPERTY:data,BINARY_DIR>"
                "-DPACKAGING_BUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}"
                "-DTRN_BUILD_DIR=$<TARGET_PROPERTY:trn,BINARY_DIR>"
                "-DCONFIG=$<CONFIG>"
                "-DSTAGE=${CMAKE_CURRENT_BINARY_DIR}/${case}"
                "-DPRIVATE_LIB=${trn_private_lib_install_dir}"
                "-DBIN_DIR=${CMAKE_INSTALL_BINDIR}"
                "-DTRN_FILE=$<TARGET_FILE_NAME:trn>"
                "-DPNEWS_FILE=$<IF:$<BOOL:${WIN32}>,Pnews.cmd,Pnews>"
                "-DCASE=${case}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/test_install.cmake")
        set_tests_properties(InstallTest.${case} PROPERTIES LABELS trn TIMEOUT 60)
    endforeach()
endif()
