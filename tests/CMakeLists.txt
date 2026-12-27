add_library(qmod_fake_libmodbus STATIC
    fakes/fake_libmodbus.cpp
    fakes/fake_libmodbus.h
)
target_include_directories(qmod_fake_libmodbus PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/fakes
    ${PROJECT_SOURCE_DIR}/3rdparty/libmodbus
)
target_compile_definitions(qmod_fake_libmodbus PRIVATE
    $<$<BOOL:${WIN32}>:DLLBUILD>
)

add_library(qmod_test_support STATIC
    support/adaptertestfixture.cpp
    support/adaptertestfixture.h
)
target_include_directories(qmod_test_support PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/support
    ${CMAKE_CURRENT_SOURCE_DIR}/fakes
)
target_link_libraries(qmod_test_support PUBLIC qmod_core qmod_fake_libmodbus)
QMOD_LINK_QT(qmod_test_support Core Gui Widgets)

function(qmod_add_test name label)
    add_executable(${name} ${ARGN})
    target_link_libraries(${name} PRIVATE qmod_test_support qmod_core qmod_fake_libmodbus)
    QMOD_LINK_QT(${name} Core Gui Widgets Test)
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES
        LABELS "${label}"
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )
endfunction()

qmod_add_test(tst_eutils common common/tst_eutils.cpp)
add_executable(tst_libmodbus_rtu_receive libmodbus/tst_libmodbus_rtu_receive.cpp)
target_link_libraries(tst_libmodbus_rtu_receive PRIVATE qmod_libmodbus)
target_include_directories(tst_libmodbus_rtu_receive PRIVATE
    ${PROJECT_SOURCE_DIR}/3rdparty/libmodbus
)
QMOD_LINK_QT(tst_libmodbus_rtu_receive Core Test)
add_test(NAME tst_libmodbus_rtu_receive COMMAND tst_libmodbus_rtu_receive)
set_tests_properties(tst_libmodbus_rtu_receive PROPERTIES
    LABELS "libmodbus"
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)
qmod_add_test(tst_modbusvalidator common common/tst_modbusvalidator.cpp)
qmod_add_test(tst_modbuscommsettings common common/tst_modbuscommsettings.cpp)
qmod_add_test(tst_rawdatamodel common common/tst_rawdatamodel.cpp)
qmod_add_test(tst_registersmodel common common/tst_registersmodel.cpp)
qmod_add_test(tst_registersdatadelegate common common/tst_registersdatadelegate.cpp)

qmod_add_test(tst_rtu_connection rtu rtu/tst_rtu_connection.cpp)
qmod_add_test(tst_rtu_read_functions rtu rtu/tst_rtu_read_functions.cpp)
qmod_add_test(tst_rtu_write_functions rtu rtu/tst_rtu_write_functions.cpp)
qmod_add_test(tst_rtu_monitor_polling rtu rtu/tst_rtu_monitor_polling.cpp)

qmod_add_test(tst_tcp_connection tcp tcp/tst_tcp_connection.cpp)
qmod_add_test(tst_tcp_read_functions tcp tcp/tst_tcp_read_functions.cpp)
qmod_add_test(tst_tcp_write_functions tcp tcp/tst_tcp_write_functions.cpp)
qmod_add_test(tst_tcp_monitor_polling tcp tcp/tst_tcp_monitor_polling.cpp)
