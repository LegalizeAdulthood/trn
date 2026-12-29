add_library(libtrn
    ActiveRecordEditor.cpp include/trn/ActiveRecordEditor.h
    addng.cpp include/trn/addng.h include/trn/addng-internal.h
    art.cpp include/trn/art.h
    Article.cpp include/trn/Article.h
    ArticleInput.cpp include/trn/ArticleInput.h
    ArticleLocation.cpp include/trn/ArticleLocation.h
    artio.cpp include/trn/artio.h
    artsrch.cpp include/trn/artsrch.h
    include/trn/artstate.h
    autosub.cpp include/trn/autosub.h
    BackPageCache.cpp include/trn/BackPageCache.h
    backpage.cpp include/trn/backpage.h
    bits.cpp include/trn/bits.h private/internal/bits-internal.h
    cache.cpp include/trn/cache.h
    include/trn/change_dir.h
    charsubst.cpp include/trn/charsubst.h
    color.cpp include/trn/color.h
    CompiledRegex.cpp include/trn/CompiledRegex.h private/internal/regex-bytecode.h
    DataSourceConfig.cpp include/trn/DataSourceConfig.h
    datasrc.cpp include/trn/datasrc.h
    decode.cpp include/trn/decode.h
    edit_dist.cpp include/trn/edit_dist.h
    include/trn/enum-flags.h
    include/trn/file-contents.h
    final.cpp include/trn/final.h
    GroupArticleCache.cpp include/trn/GroupArticleCache.h
    hash.cpp include/trn/hash.h
    HashLookupCursor.cpp include/trn/HashLookupCursor.h
    HashTable.cpp include/trn/HashTable.h private/internal/hash-internal.h
    head.cpp include/trn/head.h
    help.cpp include/trn/help.h
    IniDocument.cpp include/trn/IniDocument.h
    IniField.cpp include/trn/IniField.h
    IniSchema.cpp include/trn/IniSchema.h
    IniSection.cpp include/trn/IniSection.h
    IniSetting.cpp include/trn/IniSetting.h
    IniSectionValues.cpp include/trn/IniSectionValues.h
    init.cpp include/trn/init.h
    intrp.cpp include/trn/intrp.h
    kfile.cpp include/trn/kfile.h
    last.cpp include/trn/last.h
    mime.cpp include/trn/mime.h
    moderators.cpp include/trn/moderators.h
    ng.cpp include/trn/ng.h include/trn/ng-internal.h
    ngdata.cpp include/trn/ngdata.h
    ngsrch.cpp include/trn/ngsrch.h
    ngstuff.cpp include/trn/ngstuff.h include/trn/ngstuff-internal.h
    NewsrcCheckpoint.cpp include/trn/NewsrcCheckpoint.h
    nntp.cpp include/trn/nntp.h
    only.cpp include/trn/only.h
    opt.cpp include/trn/opt.h
    OptionApplier.cpp include/trn/OptionApplier.h
    OptionCatalog.cpp include/trn/OptionCatalog.h
    OptionDraft.cpp include/trn/OptionDraft.h
    PresentationBuffer.cpp include/trn/PresentationBuffer.h private/internal/artio-buffer.h
    PreserveArticleBuffer.cpp include/trn/PreserveArticleBuffer.h
    include/trn/patchlevel.h.in
    "${CMAKE_CURRENT_BINARY_DIR}/include/trn/patchlevel.h"
    rcln.cpp include/trn/rcln.h private/internal/rcln-internal.h
    RcGroupConfig.cpp include/trn/RcGroupConfig.h
    rcstuff.cpp include/trn/rcstuff.h private/internal/rcstuff-internal.h
    ReadingNavigation.cpp include/trn/ReadingNavigation.h
    RegexExecution.cpp include/trn/RegexExecution.h
    RegexTranslation.cpp include/trn/RegexTranslation.h
    respond.cpp include/trn/respond.h include/trn/respond-internal.h
    rt-ov.cpp include/trn/rt-ov.h
    rt-page.cpp include/trn/rt-page.h
    rt-process.cpp include/trn/rt-process.h
    rt-select.cpp include/trn/rt-select.h include/trn/rt-select-internal.h
    rt-util.cpp include/trn/rt-util.h
    rt-wumpus.cpp include/trn/rt-wumpus.h private/internal/thread-letters.h
    rthread.cpp include/trn/rthread.h private/internal/rthread-internal.h
    sacmd.cpp include/trn/sacmd.h
    sadesc.cpp include/trn/sadesc.h
    sadisp.cpp include/trn/sadisp.h include/trn/sadisp-internal.h
    samain.cpp include/trn/samain.h
    samisc.cpp include/trn/samisc.h
    sathread.cpp include/trn/sathread.h
    scan.cpp include/trn/scan.h
    scanart.cpp include/trn/scanart.h
    scmd.cpp include/trn/scmd.h include/trn/scmd-internal.h
    score-easy.cpp include/trn/score-easy.h
    score.cpp include/trn/score.h
    scorefile.cpp include/trn/scorefile.h include/trn/scorefile-internal.h
    scoresave.cpp include/trn/scoresave.h
    sdisp.cpp include/trn/sdisp.h
    search.cpp include/trn/search.h
    SearchPattern.cpp include/trn/SearchPattern.h
    include/trn/size_cast.h
    smisc.cpp include/trn/smisc.h
    sorder.cpp include/trn/sorder.h
    include/trn/string-algos.h
    SourceCheckpoint.cpp include/trn/SourceCheckpoint.h
    SubjectIndex.cpp include/trn/SubjectIndex.h private/internal/cache-internal.h
    ArticleOrder.cpp include/trn/ArticleOrder.h
    HeaderPrefetch.cpp include/trn/HeaderPrefetch.h
    HeaderRules.cpp include/trn/HeaderRules.h include/trn/HeaderTypes.h
    ParsedHeaderContext.cpp include/trn/ParsedHeaderContext.h private/internal/head-internal.h
    ArticleSearchContext.cpp include/trn/ArticleSearchContext.h
    ArticlePager.cpp include/trn/ArticlePager.h
    SourceFile.cpp include/trn/SourceFile.h
    DataSource.cpp include/trn/DataSource.h
    AddGroup.cpp include/trn/AddGroup.h
    AddGroupTable.cpp include/trn/AddGroupTable.h
    Newsrc.cpp include/trn/Newsrc.h
    NewsgroupData.cpp include/trn/NewsgroupData.h
    NewsgroupOrder.cpp include/trn/NewsgroupOrder.h
    NewsgroupSearchContext.cpp include/trn/NewsgroupSearchContext.h
    NewsgroupRestrictions.cpp include/trn/NewsgroupRestrictions.h
    Multirc.cpp include/trn/Multirc.h
    LastRunState.cpp include/trn/LastRunState.h
    OptionEditSession.cpp include/trn/OptionEditSession.h
    SelectorPolicy.cpp include/trn/SelectorPolicy.h
    SelectorPage.cpp include/trn/SelectorPage.h private/internal/rt-page-internal.h
    SelectorSession.cpp include/trn/SelectorSession.h private/internal/rt-select-private.h
    UnicodeSubstitutionProfile.cpp include/trn/UnicodeSubstitutionProfile.h
    CharSubstitution.cpp include/trn/CharSubstitution.h
    SubstitutionSettings.cpp include/trn/SubstitutionSettings.h
    CharsetDecoder.cpp include/trn/CharsetDecoder.h private/internal/utf-internal.h
    HtmlRenderer.cpp include/trn/HtmlRenderer.h private/internal/mime-private.h
    MimeSection.cpp include/trn/MimeSection.h
    MimeContext.cpp include/trn/MimeContext.h
    MimeCapRegistry.cpp include/trn/MimeCapRegistry.h
    ColorOutputContext.cpp include/trn/ColorOutputContext.h
    MouseInteraction.cpp include/trn/MouseInteraction.h
    InputPushback.cpp include/trn/InputPushback.h
    TermCapColors.cpp include/trn/TermCapColors.h
    ThreadTreeView.cpp include/trn/ThreadTreeView.h private/internal/rt-wumpus-private.h
    ProgressDisplay.cpp include/trn/ProgressDisplay.h
    BulkCommandStatus.cpp include/trn/BulkCommandStatus.h
    KillFileProcessor.cpp include/trn/KillFileProcessor.h private/internal/kfile-private.h
    KillFilePersistence.cpp include/trn/KillFilePersistence.h
    ScoreRules.cpp include/trn/ScoreRules.h private/internal/scorefile-private.h
    ScoreFileCache.cpp include/trn/ScoreFileCache.h
    ScoreRuleCompiler.cpp include/trn/ScoreRuleCompiler.h
    SavedScoreStore.cpp include/trn/SavedScoreStore.h
    ScoringSession.cpp include/trn/ScoringSession.h
    ArticleScanThreads.cpp include/trn/ArticleScanThreads.h
    ArticleScanSession.cpp include/trn/ArticleScanSession.h
    NntpArticleCache.cpp include/trn/NntpArticleCache.h
    InterpolationContext.cpp include/trn/InterpolationContext.h private/internal/intrp-private.h
    UniversalItem.cpp include/trn/UniversalItem.h
    UniversalItemIterator.cpp include/trn/UniversalItemIterator.h
    UniversalItems.cpp include/trn/UniversalItems.h
    UniversalMenuContext.cpp include/trn/UniversalMenuContext.h
    UniversalMenuLoader.cpp include/trn/UniversalMenuLoader.h univ-private.h
    VirtualGroupBuilder.cpp include/trn/VirtualGroupBuilder.h
    UniversalConfiguration.cpp include/trn/UniversalConfiguration.h
    Subject.cpp include/trn/Subject.h
    sw.cpp include/trn/sw.h
    terminal.cpp include/trn/terminal.h
    trn.cpp include/trn/trn.h
    utf.cpp include/trn/utf.h
    univ.cpp include/trn/univ.h
    url.cpp include/trn/url.h
    util.cpp include/trn/util.h
    uudecode.cpp include/trn/uudecode.h
    yenc.cpp include/trn/yenc.h
)
configure_file(include/trn/patchlevel.h.in include/trn/patchlevel.h @ONLY)
# We require <filesystem>
target_compile_features(libtrn PUBLIC cxx_std_17)
source_group("Header Files" REGULAR_EXPRESSION "^.*\\.h$")
source_group("CMake Templates" REGULAR_EXPRESSION "^.*\\.in$")
target_include_directories(libtrn PUBLIC "${CMAKE_CURRENT_BINARY_DIR}/include" include)
target_include_directories(libtrn PRIVATE private)
target_link_libraries(libtrn PUBLIC parsedate nntp PRIVATE fmt::fmt)
target_parallel_build(libtrn)
target_folder(libtrn "Libraries")
