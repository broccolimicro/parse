# This module is included by the Bok root build.
set(sources
    parse/default/block_comment.cpp
    parse/default/instance.cpp
    parse/default/line_comment.cpp
    parse/default/new_line.cpp
    parse/default/number.cpp
    parse/default/symbol.cpp
    parse/default/text.cpp
    parse/default/white_space.cpp
    parse/factory.cpp
    parse/schema.cpp
    parse/segment.cpp
    parse/token.cpp
    parse/tokenizer.cpp
)
add_library(bok_parse STATIC ${sources})
target_include_directories(bok_parse PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(bok_parse PUBLIC bok_common)

if(BUILD_TESTING)
    set(test_sources)
    if(test_sources)
        add_executable(bok_parse_test ${test_sources})
        target_include_directories(bok_parse_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests")
        target_link_libraries(bok_parse_test PRIVATE bok_parse bok_common GTest::gtest_main)
        add_test(NAME parse COMMAND bok_parse_test)
    endif()
endif()
