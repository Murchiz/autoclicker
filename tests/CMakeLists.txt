find_package(Qt6 REQUIRED COMPONENTS Test)

function(add_backend_test name source dir)
    add_executable(${name} ${source}
        ${dir}/autoclickercontroller.cpp ${dir}/keybinder.cpp
        ${dir}/clicker.cpp ${dir}/models/clickprofile.cpp)
    target_include_directories(${name} PRIVATE ${dir} ${dir}/models)
    target_link_libraries(${name} PRIVATE Qt6::Qml Qt6::Test user32)
    # Intercept desktop input in both revisions without modifying baseline sources.
    if(MSVC)
        target_compile_options(${name} PRIVATE "/FI${CMAKE_CURRENT_SOURCE_DIR}/fakeinput.h")
    else()
        target_compile_options(${name} PRIVATE -include "${CMAKE_CURRENT_SOURCE_DIR}/fakeinput.h")
    endif()
endfunction()

add_backend_test(controller_tests controller_tests.cpp "${PROJECT_SOURCE_DIR}/src")
target_sources(controller_tests PRIVATE ../src/translationmanager.cpp)
target_link_libraries(controller_tests PRIVATE Qt6::Quick)
add_test(NAME controller COMMAND controller_tests)
set_tests_properties(controller PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

find_program(NODE_EXECUTABLE node)
if(NODE_EXECUTABLE)
    add_executable(update_tests update_tests.cpp ../src/updatemanager.cpp ../src/updatemanifest.cpp)
    target_include_directories(update_tests PRIVATE ../src)
    target_link_libraries(update_tests PRIVATE Qt6::Test Qt6::Network bcrypt advapi32)
    add_test(NAME updates COMMAND ${NODE_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/update_tests.mjs
                                  $<TARGET_FILE:update_tests>)
endif()
add_backend_test(performance performance.cpp "${PROJECT_SOURCE_DIR}/src")
set(BASELINE_SRC "" CACHE PATH "Optional original src directory for performance comparison")
if(BASELINE_SRC)
    add_backend_test(performance_before performance.cpp "${BASELINE_SRC}")
    target_compile_definitions(performance_before PRIVATE BASELINE)
endif()
