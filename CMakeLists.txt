cmake_minimum_required(VERSION 3.24)
project(FluentBridge LANGUAGES CXX)

# The console entry point lets the Python launcher collect transcript updates.
find_package(Qt6 6.6 CONFIG REQUIRED COMPONENTS Core Gui Widgets Network WebSockets)
add_executable(fluentbridge_ui
    native/main.cpp
    native/AudioFeed.cpp
    native/ChatTranscriptModel.cpp
    native/TranscriptWindow.cpp
)
target_compile_features(fluentbridge_ui PRIVATE cxx_std_23)
target_link_libraries(fluentbridge_ui PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network Qt6::WebSockets)
if(MSVC)
    target_compile_options(fluentbridge_ui PRIVATE /utf-8 /W4)
endif()

# Deploy only the runtime modules and platform plugins used by this sample.
# No developer shell or global Qt installation is needed at launch.
if(WIN32 AND DEFINED qt_PACKAGE_FOLDER_RELEASE)
    set(qt_root "${qt_PACKAGE_FOLDER_RELEASE}")
    set(output "$<TARGET_FILE_DIR:fluentbridge_ui>")
    add_custom_command(TARGET fluentbridge_ui POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${qt_root}/bin/Qt6Core.dll" "${qt_root}/bin/Qt6Gui.dll"
            "${qt_root}/bin/Qt6Widgets.dll" "${qt_root}/bin/Qt6Network.dll"
            "${qt_root}/bin/Qt6WebSockets.dll" "${output}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${output}/platforms"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${qt_root}/plugins/platforms/qwindows.dll"
            "${qt_root}/plugins/platforms/qoffscreen.dll" "${output}/platforms"
        VERBATIM)
endif()
