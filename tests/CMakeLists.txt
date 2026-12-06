add_executable(test_lexer test_lexer.cpp)
target_link_libraries(test_lexer PRIVATE lang_core)
add_test(NAME lexer COMMAND test_lexer)

add_executable(test_parser test_parser.cpp)
target_link_libraries(test_parser PRIVATE lang_core)
add_test(NAME parser COMMAND test_parser)

add_executable(test_sema test_sema.cpp)
target_link_libraries(test_sema PRIVATE lang_core)
add_test(NAME sema COMMAND test_sema)