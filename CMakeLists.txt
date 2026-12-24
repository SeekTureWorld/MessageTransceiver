cmake_minimum_required(VERSION 3.16)
project(MessageTransceiver)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

if(NOT CMAKE_PREFIX_PATH)
    set(CMAKE_PREFIX_PATH "C:/Qt/6.10.0/mingw_64")
endif()

find_package(Qt6 COMPONENTS
        Core
        Gui
        Widgets
        SerialPort  #串口使用必须添加SerialPort
        Network #UDP/TCP使用必须添加
        REQUIRED)
# 在这里添加资源文件声明，否则无法添加资源文件
qt6_add_resources(RESOURCES_RESOURCES resource/resources.qrc)

# MinGW 环境下编译 Windows 资源文件 (.rc)
if(MINGW)
    set(APP_ICON_RESOURCE "${CMAKE_CURRENT_SOURCE_DIR}/resource/app.rc")
    set(APP_ICON_OBJECT "${CMAKE_CURRENT_BINARY_DIR}/app_icon.o")
    add_custom_command(
        OUTPUT ${APP_ICON_OBJECT}
        COMMAND windres -i ${APP_ICON_RESOURCE} -o ${APP_ICON_OBJECT} --include-dir ${CMAKE_CURRENT_SOURCE_DIR}/resource
        DEPENDS ${APP_ICON_RESOURCE}
    )
    set(APP_ICON ${APP_ICON_OBJECT})
else()
    set(APP_ICON resource/app.rc)
endif()

add_executable(MessageTransceiver WIN32 main.cpp
        form/mainwindow/mainwindow.cpp
        form/mainwindow/mainwindow.h
        form/mainwindow/mainwindow.ui
        main.h
        form/uart_cfg/uart_cfg.cpp
        form/uart_cfg/uart_cfg.h
        form/uart_cfg/uart_cfg.ui
        ${RESOURCES_RESOURCES}# 添加此行，否则无法添加资源文件
        src/uart.cpp
        src/uart.h
        src/tcp.cpp
        src/tcp.h
        src/udp.cpp
        src/udp.h
        form/udp_cfg/udp_cfg.cpp
        form/udp_cfg/udp_cfg.h
        form/udp_cfg/udp_cfg.ui
        form/tcp_cfg/tcp_cfg.cpp
        form/tcp_cfg/tcp_cfg.h
        form/tcp_cfg/tcp_cfg.ui
        form/save_date_cfg/save_date_cfg.cpp
        form/save_date_cfg/save_date_cfg.h
        form/save_date_cfg/save_date_cfg.ui
        form/theme_settings/theme_settings.cpp
        form/theme_settings/theme_settings.h
        form/theme_settings/theme_settings.ui
        ${APP_ICON}
)
target_link_libraries(MessageTransceiver
        Qt::Core
        Qt::Gui
        Qt::Widgets
        Qt6::SerialPort #串口使用必须添加Qt6::SerialPort
        Qt6::Network #UDP/TCP使用必须添加
)

if (WIN32 AND NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    set(DEBUG_SUFFIX)
    if (MSVC AND CMAKE_BUILD_TYPE MATCHES "Debug")
        set(DEBUG_SUFFIX "d")
    endif ()
    set(QT_INSTALL_PATH "${CMAKE_PREFIX_PATH}")
    if (NOT EXISTS "${QT_INSTALL_PATH}/bin")
        set(QT_INSTALL_PATH "${QT_INSTALL_PATH}/..")
        if (NOT EXISTS "${QT_INSTALL_PATH}/bin")
            set(QT_INSTALL_PATH "${QT_INSTALL_PATH}/..")
        endif ()
    endif ()
    if (EXISTS "${QT_INSTALL_PATH}/plugins/platforms/qwindows${DEBUG_SUFFIX}.dll")
        add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E make_directory
                "$<TARGET_FILE_DIR:${PROJECT_NAME}>/plugins/platforms/")
        add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy
                "${QT_INSTALL_PATH}/plugins/platforms/qwindows${DEBUG_SUFFIX}.dll"
                "$<TARGET_FILE_DIR:${PROJECT_NAME}>/plugins/platforms/")
    endif ()
    foreach (QT_LIB Core Gui Widgets SerialPort Network)    #串口使用必须添加SerialPort，网络添加Network
        add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy
                "${QT_INSTALL_PATH}/bin/Qt6${QT_LIB}${DEBUG_SUFFIX}.dll"
                "$<TARGET_FILE_DIR:${PROJECT_NAME}>")
    endforeach (QT_LIB)
endif ()
