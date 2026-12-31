set(headless "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Fusion")

foreach(component validator model controller storage protocol network xml qml)
    add_executable(test_${component} test_${component}.cpp)
    target_link_libraries(test_${component} PRIVATE contacts_core Qt${QT_VERSION_MAJOR}::Test)
    add_test(NAME ${component} COMMAND test_${component} -o -,txt -o ${component}.txt,txt)
    set_tests_properties(${component} PROPERTIES TIMEOUT 120 ENVIRONMENT "${headless}")
endforeach()

add_test(NAME smoke COMMAND phone_contacts --smoke-test)
set_tests_properties(smoke PROPERTIES TIMEOUT 30 ENVIRONMENT "${headless}")

add_test(NAME startup COMMAND Python3::Interpreter -B ${CMAKE_CURRENT_SOURCE_DIR}/test_startup.py)
foreach(suite conflicts reconnect)
    add_test(NAME ${suite} COMMAND Python3::Interpreter -B
        ${CMAKE_CURRENT_SOURCE_DIR}/test_${suite}.py $<TARGET_FILE:phone_contacts>)
    set_tests_properties(${suite} PROPERTIES TIMEOUT 180 RESOURCE_LOCK tcp_ports
        ENVIRONMENT "${headless};PYTHONUTF8=1")
endforeach()
