add_library(core STATIC
    fixed_window.cc
    sliding_window.cc
    token_bucket.cc
    factory.cc
)
target_include_directories(core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
