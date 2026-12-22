# This module is included by the Bok root build.
set(sources
    interpret_chp/export_astg.cpp
    interpret_chp/export_chp.cpp
    interpret_chp/export_cli.cpp
    interpret_chp/export_cog.cpp
    interpret_chp/export_dot.cpp
    interpret_chp/import_astg.cpp
    interpret_chp/import_chp.cpp
    interpret_chp/import_cog.cpp
    interpret_chp/import_dot.cpp
    interpret_chp/import_expr.cpp
)
add_library(bok_interpret_chp STATIC ${sources})
target_include_directories(bok_interpret_chp PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(bok_interpret_chp PUBLIC bok_parse_dot bok_parse_astg bok_parse_chp bok_parse_cog bok_flow bok_chp bok_interpret_arithmetic bok_petri bok_parse_expression bok_parse_bok bok_arithmetic bok_parse bok_common)

if(BUILD_TESTING)
    set(test_sources
        tests/dot.cpp
        tests/export_cog_test.cpp
        tests/helpers.cpp
        tests/import_cog_test.cpp
    )
    if(test_sources)
        add_executable(bok_interpret_chp_test ${test_sources})
        target_include_directories(bok_interpret_chp_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests")
        target_link_libraries(bok_interpret_chp_test PRIVATE bok_interpret_chp bok_parse_dot bok_parse_astg bok_parse_chp bok_parse_cog bok_flow bok_chp bok_interpret_arithmetic bok_petri bok_parse_expression bok_parse_bok bok_arithmetic bok_parse bok_common GTest::gtest_main)
        add_test(NAME interpret_chp COMMAND bok_interpret_chp_test)
    endif()
endif()
