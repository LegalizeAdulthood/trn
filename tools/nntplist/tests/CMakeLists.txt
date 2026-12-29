add_test(NAME nntplist-usage-bad-option
    COMMAND ${CMAKE_COMMAND}
        "-DTEST_COMMAND=$<TARGET_FILE:nntplist>"
        "-DTEST_ARGS=-z"
        "-DTEST_REGEX=Usage: nntplist"
        -P "${CMAKE_SOURCE_DIR}/tests/cmake/ExpectFailure.cmake"
)
set_tests_properties(nntplist-usage-bad-option PROPERTIES LABELS trn)

add_test(NAME nntplist-unknown-local-list
    COMMAND ${CMAKE_COMMAND}
        "-DTEST_COMMAND=$<TARGET_FILE:nntplist>"
        "-DTEST_ARGS=not-a-list"
        "-DTEST_ENV_NAME=NNTPSERVER"
        "-DTEST_ENV_VALUE=local"
        "-DTEST_REGEX=Don't know how to list.*not-a-list.*local system"
        -P "${CMAKE_SOURCE_DIR}/tests/cmake/ExpectFailure.cmake"
)
set_tests_properties(nntplist-unknown-local-list PROPERTIES LABELS trn)

add_test(NAME nntplist-empty-server-port-uses-local-list
    COMMAND ${CMAKE_COMMAND}
        "-DTEST_COMMAND=$<TARGET_FILE:nntplist>"
        "-DTEST_ARGS=not-a-list"
        "-DTEST_ENV_NAME=NNTPSERVER"
        "-DTEST_ENV_VALUE=:119"
        "-DTEST_REGEX=Don't know how to list.*not-a-list.*local system"
        -P "${CMAKE_SOURCE_DIR}/tests/cmake/ExpectFailure.cmake"
)
set_tests_properties(nntplist-empty-server-port-uses-local-list
    PROPERTIES LABELS trn
)

add_test(NAME nntplist-invalid-arguments-preserve-output
    COMMAND "${CMAKE_COMMAND}"
        "-DTEST_COMMAND=$<TARGET_FILE:nntplist>"
        "-DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/invalid-arguments-output"
        "-DARGUMENT=-z"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/PreserveOutput.cmake"
)
set_tests_properties(nntplist-invalid-arguments-preserve-output PROPERTIES LABELS trn)

add_test(NAME nntplist-unknown-local-list-preserves-output
    COMMAND "${CMAKE_COMMAND}"
        "-DTEST_COMMAND=$<TARGET_FILE:nntplist>"
        "-DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/unknown-local-output"
        "-DARGUMENT=not-a-list"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/PreserveOutput.cmake"
)
set_tests_properties(nntplist-unknown-local-list-preserves-output PROPERTIES LABELS trn)
