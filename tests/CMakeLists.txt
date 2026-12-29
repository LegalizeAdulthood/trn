include(GoogleTest)

find_package(GTest CONFIG REQUIRED)
find_package(OpenSSL REQUIRED)

list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)
include(ConfigureTrnTestData)

get_target_property(TRN_TEST_WINDOWS_NORM_SAVER data TRN_GENERATED_NORM_SAVER_FILE)
get_target_property(TRN_TEST_WINDOWS_MBOX_SAVER data TRN_GENERATED_MBOX_SAVER_FILE)
configure_trn_test_data()

add_subdirectory(support)
target_include_directories(test-support PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/include")

add_executable(trn-test
    test_ActiveRecordEditor.cpp
    test_addng.cpp
    test_Article.cpp
    test_ArticleInput.cpp
    test_ArticleOrder.cpp
    test_ArticleScanSession.cpp
    test_BulkCommandStatus.cpp
    test_CharSubstitution.cpp
    test_ColorOutputContext.cpp
    test_CompiledRegex.cpp
    test_DataSource.cpp
    test_GroupArticleCache.cpp
    test_KillFileProcessor.cpp
    test_LastRunState.cpp
    test_MimeCapRegistry.cpp
    test_MimeContext.cpp
    test_MimeSection.cpp
    test_NewsgroupData.cpp
    test_NewsgroupSearchContext.cpp
    test_NewsrcCheckpoint.cpp
    test_NntpCapabilities.cpp
    test_NntpList.cpp
    test_NntpSession.cpp
    test_OptionEditSession.cpp
    test_ReadingNavigation.cpp
    test_ScoringSession.cpp
    test_SelectorSession.cpp
    test_SourceFile.cpp
    test_art.cpp
    test_autosub.cpp
    test_artsrch.cpp
    test_artio.cpp
    test_bits.cpp
    test_cache.cpp
    test_current_time.cpp
    test_DataSourceConfig.cpp
    test_datasrc.cpp
    test_decode.cpp
    test_edit_dist.cpp
    test_enum_order.cpp
    test_final.cpp
    test_flags.cpp
    test_getwd.cpp
    test_HashLookupCursor.cpp
    test_HashTable.cpp
    test_head.cpp
    test_IniDocument.cpp
    test_IniSchema.cpp
    test_IniSection.cpp
    test_IniSetting.cpp
    test_IniSectionValues.cpp
    test_init.cpp
    test_interp.cpp
    test_kfile.cpp
    test_makedir.cpp
    test_moderators.cpp
    test_MockNntpServer.cpp
    test_nntp.cpp
    test_ng.cpp
    test_ngstuff.cpp
    test_opt.cpp
    test_OptionApplier.cpp
    test_OptionCatalog.cpp
    test_OptionDraft.cpp
    test_RcGroupConfig.cpp
    test_rcln.cpp
    test_rcstuff.cpp
    test_respond.cpp
    test_rt-page.cpp
    test_rt-page-deferred-newsgroups.cpp
    test_rt-page-newsgroups.cpp
    test_rt-page-options.cpp
    test_rt-page-sources.cpp
    test_rt-page-universal.cpp
    test_rt-ov.cpp
    test_rt-process.cpp
    test_rt-select.cpp
    test_rt-util.cpp
    test_rt-wumpus.cpp
    test_scorefile.cpp
    test_scoresave.cpp
    test_scmd.cpp
    test_SourceCheckpoint.cpp
    test_string-algos.cpp
    test_sw.cpp
    test_terminal.cpp
    test_trn.cpp
    test_uudecode.cpp
    test_url.cpp
    test_util.cpp
    test_univ.cpp
    test_utf.cpp
    test_wildmat.cpp
    test_yenc.cpp
    ${CMAKE_CURRENT_BINARY_DIR}/include/tests/test_config.h
    ${CMAKE_CURRENT_BINARY_DIR}/test_data.cpp
    ${CMAKE_CURRENT_BINARY_DIR}/include/tests/test_mime.h
    cmake/ConfigureTrnTestData.cmake
    cmake/test_access_file.in
    cmake/test_active_file.in
    cmake/test_article.in
    cmake/test_article_bare_message_id.in
    cmake/test_article_no_fallbacks.in
    cmake/test_article_notes_file_subject.in
    cmake/test_config.h.in
    cmake/test_data.cpp.in
    cmake/test_local_newsrc.in
    cmake/test_makedir.h.in
    cmake/test_mime.h.in
    cmake/test_mimecap_file.in
    cmake/test_nntp_auth_file.in
    cmake/test_nntp_newsrc.in
    cmake/test_organization_file.in
    cmake/test_univ_child.in
    cmake/test_univ_colon_path.in
    cmake/test_univ_colon_path_label.in
)
source_group("CMake Scripts" REGULAR_EXPRESSION "^.*\\.cmake$")
source_group("CMake Templates" REGULAR_EXPRESSION "^.*\\.in$")
if(MSVC)
    set_source_files_properties(test_interp.cpp test_ng.cpp test_rt-select.cpp test_trn.cpp
        PROPERTIES COMPILE_OPTIONS /bigobj)
endif()
get_target_property(TRN_TEST_RNMAIL data TRN_GENERATED_RNMAIL_FILE)
get_target_property(TRN_TEST_PNEWS data TRN_GENERATED_PNEWS_FILE)
if(NOT WIN32)
    set(pnews_test_artcheck "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>/pnews-test-artcheck")
    file(GENERATE OUTPUT "${pnews_test_artcheck}"
        CONTENT "#!/bin/sh\nexec \"$<TARGET_FILE:pnews-test-tool>\" artcheck \"$@\"\n"
        FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)
    file(READ "${TRN_TEST_PNEWS}" pnews_test_script)
    string(REGEX REPLACE "artcheck=[^\n]*" "artcheck=\"${pnews_test_artcheck}\""
        pnews_test_script "${pnews_test_script}")
    string(REGEX REPLACE "inews=[^\n]*" "inews=\"$<TARGET_FILE:pnews-test-tool> poster\""
        pnews_test_script "${pnews_test_script}")
    set(TRN_TEST_PNEWS "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>/Pnews")
    file(GENERATE OUTPUT "${TRN_TEST_PNEWS}" CONTENT "${pnews_test_script}")
endif()
configure_file(cmake/test_process_config.h.in test_process_config.h.in @ONLY)
file(GENERATE
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>/test_process_config.h"
    INPUT "${CMAKE_CURRENT_BINARY_DIR}/test_process_config.h.in")
target_include_directories(trn-test PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>"
    "${CMAKE_CURRENT_BINARY_DIR}"
    "${CMAKE_CURRENT_BINARY_DIR}/include")
target_link_libraries(trn-test PRIVATE test-support GTest::gmock_main)
target_link_libraries(trn-test PRIVATE OpenSSL::SSL)
add_dependencies(trn-test pnews-test-tool nntplist)
target_parallel_build(trn-test)
target_folder(trn-test "Tests")
gtest_discover_tests(trn-test PROPERTIES LABELS trn)

add_subdirectory(headers)
