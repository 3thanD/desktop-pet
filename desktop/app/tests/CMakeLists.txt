find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND AND NOT WIN32)
  add_test(NAME app_end_to_end
           COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_app.py
                   $<TARGET_FILE:DesktopPet> ${CMAKE_CURRENT_SOURCE_DIR}/stub-pet-helper.py)
  set_tests_properties(app_end_to_end PROPERTIES TIMEOUT 120)
endif()
