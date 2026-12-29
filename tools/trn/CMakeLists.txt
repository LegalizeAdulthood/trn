# This software is copyrighted as detailed in the LICENSE file.
# Copyright (c) 2026, Richard Thomson

set(trn_text_files
    "${PROJECT_SOURCE_DIR}/HACKERSGUIDE.txt"
    "${PROJECT_SOURCE_DIR}/INIT.txt"
    "${PROJECT_SOURCE_DIR}/LICENSE.txt"
)
add_executable(trn main.cpp
    "${PROJECT_SOURCE_DIR}/docs/AsyncPlan.md"
    "${PROJECT_SOURCE_DIR}/INSTALL.md"
    "${PROJECT_SOURCE_DIR}/ReadMe.md"
    "${PROJECT_SOURCE_DIR}/docs/StructureFunctions.md"
    "${PROJECT_SOURCE_DIR}/vcpkg.json"
    ${trn_text_files}
    "${PROJECT_SOURCE_DIR}/cmake/FindBoostAsio.cmake"
)
source_group("CMake Scripts" REGULAR_EXPRESSION "^.*\\.cmake$")
source_group("VcPkg Files" FILES "${PROJECT_SOURCE_DIR}/vcpkg.json")
source_group("Text Files" FILES ${trn_text_files})
source_group("Markdown Files" FILES
    "${PROJECT_SOURCE_DIR}/docs/AsyncPlan.md"
    "${PROJECT_SOURCE_DIR}/INSTALL.md"
    "${PROJECT_SOURCE_DIR}/ReadMe.md"
    "${PROJECT_SOURCE_DIR}/docs/StructureFunctions.md"
)
target_link_libraries(trn PUBLIC libtrn)
trn_install_action(trn_back_up_installed "$<TARGET_FILE:trn>" "${CMAKE_INSTALL_BINDIR}")
install(TARGETS trn DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES
    "${PROJECT_SOURCE_DIR}/man/trn.1"
    "${PROJECT_SOURCE_DIR}/man/Pnews.1"
    "${PROJECT_SOURCE_DIR}/man/Rnmail.1"
    DESTINATION "${CMAKE_INSTALL_MANDIR}/man1")
install(FILES
    "${PROJECT_SOURCE_DIR}/ReadMe.md"
    "${PROJECT_SOURCE_DIR}/INSTALL.md"
    "${PROJECT_SOURCE_DIR}/LICENSE.txt"
    "${PROJECT_SOURCE_DIR}/HACKERSGUIDE.txt"
    DESTINATION ".")
