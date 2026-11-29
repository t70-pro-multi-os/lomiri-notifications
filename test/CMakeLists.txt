function(add_notification_test NAME)
    add_executable(${NAME} "${NAME}.cpp")

    target_link_libraries(${NAME}
        notifybackend
        ${QTDBUSTEST_LDFLAGS}
        Qt::Core
        Qt::DBus
        Qt::Gui
        Qt::Qml
        Qt::Test
        Qt::Widgets
    )

    add_test(${NAME} ${NAME})

    set_tests_properties(${NAME} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=minimal"
    )
endfunction()

set (QTDBUSTEST_PCNAME "libqtdbustest-")
if (ENABLE_QT6)
    string (APPEND QTDBUSTEST_PCNAME "qt6")
else()
    string (APPEND QTDBUSTEST_PCNAME "1")
endif()

pkg_check_modules(QTDBUSTEST REQUIRED ${QTDBUSTEST_PCNAME} REQUIRED)
include_directories(${QTDBUSTEST_INCLUDE_DIRS})

set(DBUS_SERVER_BINARY "${CMAKE_BINARY_DIR}/tools/dbusserver")
add_definitions(-DDBUS_SERVER_BINARY="${DBUS_SERVER_BINARY}")

add_notification_test(notificationtest)
add_notification_test(notificationservertest)
add_notification_test(apppolicytest)

# Disabled until frontend and backend are fully
# merged to respective trunks.
#add_qml_test(NotificationInterface)
