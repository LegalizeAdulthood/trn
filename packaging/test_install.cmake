# This software is copyrighted as detailed in the LICENSE file.
# Copyright (c) 2026, Richard Thomson

cmake_minimum_required(VERSION 3.22)

set(topic "${STAGE}/${PRIVATE_LIB}/HelpFiles/config/environment")
file(REMOVE "${topic}")

unset(ENV{DESTDIR})
set(CMAKE_INSTALL_PREFIX "${STAGE}")
set(CMAKE_INSTALL_CONFIG_NAME "${CONFIG}")
include("${DATA_BUILD_DIR}/cmake_install.cmake")

if(NOT EXISTS "${topic}")
    message(FATAL_ERROR "The Environment Variables help topic is missing")
endif()
