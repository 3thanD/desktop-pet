find_package(Qt6 REQUIRED COMPONENTS Test)

function(pet_terminal_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE pet_terminals Qt6::Test)
    set_target_properties(${name} PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON AUTOMOC ON)
    target_compile_definitions(${name} PRIVATE
        PET_TERM_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
        PET_TERM_TESTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME terminals_${name} COMMAND ${name})
endfunction()

pet_terminal_test(test_textgrid)
pet_terminal_test(test_wezterm_logic)
pet_terminal_test(test_uia_logic)
if(NOT WIN32)
    # Runs the real adapter against a fake `wezterm` shell script.
    pet_terminal_test(test_wezterm_adapter)
endif()
