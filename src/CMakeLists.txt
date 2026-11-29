set(LOMIRI_API_PKGCONFIG_SUFFIX)
if(ENABLE_QT6)
    string(APPEND LOMIRI_API_PKGCONFIG_SUFFIX "-qt6")
endif()

set(NOTIFICATIONS_API_INCLUDE_DIRS ${CMAKE_SOURCE_DIR}/include)

# The per-app notification settings (AppNotificationPolicy).
pkg_check_modules(GIO REQUIRED gio-2.0)
include_directories(SYSTEM ${GIO_INCLUDE_DIRS})

set(CORE_SRCS
ActionModel.cpp
../include/ActionModel.h
DBusTypes.cpp
../include/DBusTypes.h
Notification.cpp
../include/Notification.h
NotificationModel.cpp
../include/NotificationModel.h
NotificationServer.cpp
../include/NotificationServer.h
AppNotificationPolicy.cpp
../include/AppNotificationPolicy.h
NotificationClient.cpp
../include/NotificationClient.h
${CMAKE_SOURCE_DIR}/include/lomiri/shell/notifications/ModelInterface.h
)

set_source_files_properties(
    "org.freedesktop.Notifications.xml"
    PROPERTIES
    NO_NAMESPACE YES
    INCLUDE "DBusTypes.h"
)

qt_add_dbus_adaptor(
    CORE_SRCS
    "org.freedesktop.Notifications.xml"
    NotificationServer.h
    NotificationServer
    NotificationsAdaptor
)

qt_add_dbus_interface(
    CORE_SRCS
    "org.freedesktop.Notifications.xml"
    NotificationsInterface
)

add_library(notifybackend STATIC
${CORE_SRCS}
)
# Static library that's only used during the build, and linked into shared libraries with PIC enabled. Therefore needs to be PIC as well.
set_target_properties(notifybackend PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

add_library(notifyplugin MODULE
NotificationPlugin.cpp
../include/NotificationPlugin.h
)

set_target_properties(notifyplugin PROPERTIES
  SOVERSION ${SONAME}
  VERSION ${SOVERSION}
)

target_include_directories(notifybackend
  PUBLIC
  ${NOTIFICATIONS_API_INCLUDE_DIRS}
)

target_link_libraries(
  notifyplugin
  notifybackend
)

add_library(notifyclientplugin MODULE
NotificationClientPlugin.cpp
../include/NotificationClientPlugin.h
NotificationClient.cpp
../include/NotificationClient.h
)

set_target_properties(notifyclientplugin PROPERTIES
  SOVERSION ${SONAME}
  VERSION ${SOVERSION}
)

target_link_libraries(
  notifyclientplugin
  notifybackend
)

target_link_libraries(notifybackend Qt::Widgets Qt::DBus Qt::Qml ${GIO_LDFLAGS})

# The Notifications interface header (lomiri/shell/notifications/ModelInterface.h),
# vendored under include/ above, moved here from lomiri-api since this is its sole
# implementer. Publish it under the same lomiri-shell-notifications pkg-config
# module other packages (e.g. lomiri's test mock) previously got from there.
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/lomiri-shell-notifications.pc.in
    ${CMAKE_CURRENT_BINARY_DIR}/lomiri-shell-notifications${LOMIRI_API_PKGCONFIG_SUFFIX}.pc
    @ONLY
)

install(
  DIRECTORY ${CMAKE_SOURCE_DIR}/include/lomiri
  DESTINATION ${CMAKE_INSTALL_FULL_INCLUDEDIR}/lomiri-shell-api
)

install(
  FILES ${CMAKE_CURRENT_BINARY_DIR}/lomiri-shell-notifications${LOMIRI_API_PKGCONFIG_SUFFIX}.pc
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig
)

# Convention for where lomiri's own QML plugins install to and get loaded
# from; other packages implementing a shell interface install their QML
# plugins here too.
set(SHELL_PLUGINDIR_SUFFIX lomiri/qml)
if(ENABLE_QT6)
    string(APPEND SHELL_PLUGINDIR_SUFFIX "6")
endif()
set(SHELL_PLUGINDIR ${CMAKE_INSTALL_FULL_LIBDIR}/${SHELL_PLUGINDIR_SUFFIX})
set(SHELL_INSTALL_QML ${SHELL_PLUGINDIR})

install(
  TARGETS notifyplugin notifyclientplugin
  ARCHIVE DESTINATION ${SHELL_PLUGINDIR}/Lomiri/Notifications
  LIBRARY DESTINATION ${SHELL_PLUGINDIR}/Lomiri/Notifications
)

install(FILES qmldir
  DESTINATION ${SHELL_INSTALL_QML}/Lomiri/Notifications
)
