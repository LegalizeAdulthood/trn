# This software is copyrighted as detailed in the LICENSE file.
# Copyright (c) 2026, Richard Thomson

include_guard(GLOBAL)

function(trn_install_action action source destination)
    install(CODE "
        include(\"${CMAKE_CURRENT_FUNCTION_LIST_FILE}\")
        ${action}(\"${source}\" \"${destination}\")
    ")
endfunction()

function(trn_install_paths source destination)
    cmake_path(APPEND CMAKE_INSTALL_PREFIX "${destination}" OUTPUT_VARIABLE dir)
    get_filename_component(name "${source}" NAME)
    set(install_dir "${dir}" PARENT_SCOPE)
    set(install_name "${name}" PARENT_SCOPE)
    set(installed "$ENV{DESTDIR}${dir}/${name}" PARENT_SCOPE)
endfunction()

function(trn_install_site_file source destination)
    trn_install_paths("${source}" "${destination}")
    if(EXISTS "${installed}")
        file(SHA256 "${source}" new_hash)
        file(SHA256 "${installed}" old_hash)
        if(new_hash STREQUAL old_hash)
            return()
        endif()
        string(APPEND install_name ".new")
    endif()

    file(INSTALL DESTINATION "${install_dir}" TYPE FILE FILES "${source}"
        RENAME "${install_name}")
    set(CMAKE_INSTALL_MANIFEST_FILES "${CMAKE_INSTALL_MANIFEST_FILES}" PARENT_SCOPE)
endfunction()

function(trn_back_up_installed source destination)
    trn_install_paths("${source}" "${destination}")
    if(NOT EXISTS "${installed}" OR NOT EXISTS "${source}")
        return()
    endif()
    if(IS_DIRECTORY "${source}")
        file(REMOVE_RECURSE "${installed}.old")
    else()
        file(SHA256 "${source}" new_hash)
        file(SHA256 "${installed}" old_hash)
        if(new_hash STREQUAL old_hash)
            return()
        endif()
    endif()
    file(RENAME "${installed}" "${installed}.old")
endfunction()
