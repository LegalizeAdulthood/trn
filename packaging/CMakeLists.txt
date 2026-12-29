# This software is copyrighted as detailed in the LICENSE file.
# Copyright (c) 2026, Richard Thomson

configure_file("${PROJECT_SOURCE_DIR}/INIT.txt" INIT COPYONLY)

get_directory_property(trn_private_lib_install_dir
    DIRECTORY "${PROJECT_SOURCE_DIR}/libs/config/data"
    DEFINITION trn_private_lib_install_dir)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/INIT"
    DESTINATION "${trn_private_lib_install_dir}")
