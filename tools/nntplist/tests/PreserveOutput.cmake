# This software is copyrighted as detailed in the LICENSE file.
# Copyright (c) 2026, Richard Thomson

set(original "previous list\n")
file(WRITE "${OUTPUT}" "${original}")
execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env "NNTPSERVER=local" "${TEST_COMMAND}" -o "${OUTPUT}" "${ARGUMENT}"
    RESULT_VARIABLE result
    OUTPUT_QUIET
    ERROR_QUIET
)
file(READ "${OUTPUT}" contents)
file(REMOVE "${OUTPUT}")
if(NOT result EQUAL 1 OR NOT contents STREQUAL original)
    message(FATAL_ERROR "Invalid arguments must fail without replacing the output file")
endif()
