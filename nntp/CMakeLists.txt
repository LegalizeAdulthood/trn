find_package(BoostAsio REQUIRED)
find_package(OpenSSL 3.2 REQUIRED)

add_library(nntp
    NntpSession.cpp include/nntp/NntpSession.h
    NNTPLink.cpp include/nntp/NNTPLink.h
    NntpCapabilities.cpp include/nntp/NntpCapabilities.h
    INNTPConnection.cpp include/nntp/INNTPConnection.h
    nntpauth.cpp include/nntp/nntpauth.h
    nntpclient.cpp include/nntp/nntpclient.h
    nntpinit.cpp include/nntp/nntpinit.h
)
target_include_directories(nntp PUBLIC include)
target_include_directories(nntp PRIVATE "$<TARGET_PROPERTY:libtrn,INTERFACE_INCLUDE_DIRECTORIES>")
target_link_libraries(nntp PUBLIC boost::asio util PRIVATE fmt::fmt OpenSSL::SSL)
target_parallel_build(nntp)
target_folder(nntp "Libraries")
