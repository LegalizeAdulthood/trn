# Copyright (c) 2026, Richard Thomson

if(WIN32)
    set(test_descriptors_source test_descriptors.windows.cpp)
else()
    set(test_descriptors_source test_descriptors.posix.cpp)
endif()

add_library(test-support STATIC
    HashTableOwner.cpp include/support/HashTableOwner.h
    MockEnvironment.cpp include/support/MockEnvironment.h
    MockNntpServer.cpp include/support/MockNntpServer.h
    NewsgroupPageDisplayState.cpp include/support/NewsgroupPageDisplayState.h
    NewsgroupPageState.cpp include/support/NewsgroupPageState.h
    NewsgroupPageStateTest.cpp include/support/NewsgroupPageStateTest.h
    SourceFileTest.cpp include/support/SourceFileTest.h
    ${test_descriptors_source} include/support/test_descriptors.h
    include/support/MockNNTPConnection.h
    include/support/NntpTestCertificate.h
    include/support/UnderlineFixture.h
    include/support/YencFixture.h
    include/support/mock_env.h
)
target_include_directories(test-support PUBLIC include)
target_link_libraries(test-support
    PUBLIC libtrn GTest::gmock GTest::gtest
    PRIVATE OpenSSL::SSL)
target_parallel_build(test-support)
target_folder(test-support "Tests")
