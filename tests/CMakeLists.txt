add_executable(conformance_test conformance_test.cc)
target_link_libraries(conformance_test PRIVATE core gtest_main)

include(GoogleTest)
gtest_discover_tests(conformance_test)
