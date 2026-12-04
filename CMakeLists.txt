cmake_minimum_required(VERSION 3.20)
project(OpenLightshot VERSION 5.5.0.7 LANGUAGES C CXX)

if(NOT WIN32)
    message(FATAL_ERROR "OpenLightshot targets Win32 (x86) Windows only.")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/distribution")
set(VERSION_DIRECTORY "${OUTPUT_DIRECTORY}/5.5.0.7")

add_compile_definitions(
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _CRT_SECURE_NO_WARNINGS
    _CRT_RAND_S
    _WIN32_WINNT=0x0601
    WINVER=0x0601
    _ATL_STATIC_REGISTRY
)

if(MSVC)
    add_compile_options(/W3 /EHsc /utf-8 /Zc:wchar_t)
    set(CMAKE_EXE_LINKER_FLAGS    "${CMAKE_EXE_LINKER_FLAGS} /MANIFEST:NO /SAFESEH:NO /SUBSYSTEM:WINDOWS")
    set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} /MANIFEST:NO /SAFESEH:NO /SUBSYSTEM:WINDOWS")
endif()

add_library(atl_wtl INTERFACE)
target_include_directories(atl_wtl INTERFACE
    "${CMAKE_SOURCE_DIR}/third_party/atl/include"
    "${CMAKE_SOURCE_DIR}/third_party/wtl"
)
target_link_directories(atl_wtl INTERFACE
    "${CMAKE_SOURCE_DIR}/third_party/atl/lib/x86"
)

set(BUILD_CURL_EXE     OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING      OFF CACHE BOOL "" FORCE)
set(CURL_STATICLIB     ON  CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS  OFF CACHE BOOL "" FORCE)
set(CMAKE_USE_WINSSL   ON  CACHE BOOL "" FORCE)
set(CMAKE_USE_OPENSSL  OFF CACHE BOOL "" FORCE)
set(HTTP_ONLY          ON  CACHE BOOL "" FORCE)
set(CURL_DISABLE_LDAP  ON  CACHE BOOL "" FORCE)
set(CURL_DISABLE_LDAPS ON  CACHE BOOL "" FORCE)
set(CURL_ZLIB          OFF CACHE BOOL "" FORCE)
set(USE_LIBIDN2        OFF CACHE BOOL "" FORCE)
set(CURL_USE_LIBSSH2   OFF CACHE BOOL "" FORCE)
set(USE_NGHTTP2        OFF CACHE BOOL "" FORCE)
set(ENABLE_MANUAL      OFF CACHE BOOL "" FORCE)
set(CURL_STATIC_CRT    ON  CACHE BOOL "" FORCE)

add_subdirectory(third_party/curl-7.57.0)
if(TARGET libcurl)
    target_compile_options(libcurl PRIVATE /w)
endif()

add_library(Common STATIC
    source/common/CommonUtilities.cpp
    source/common/GoogleAnalytics.cpp
    source/common/Localizer.cpp
)
target_include_directories(Common PUBLIC "${CMAKE_SOURCE_DIR}/source/common")
target_link_libraries(Common PUBLIC
    atl_wtl advapi32 shlwapi version wininet ole32 oleaut32
)

add_library(DesktopDuplicationScreenshot SHARED
    source/capture/DesktopDuplicationScreenshot.cpp
    source/capture/DXGIODScreenshot.def
    resources/capture/DesktopDuplicationScreenshot.rc
)
target_include_directories(DesktopDuplicationScreenshot PRIVATE
    "${CMAKE_SOURCE_DIR}/source/capture"
    "${CMAKE_SOURCE_DIR}/resources/capture"
)
target_link_libraries(DesktopDuplicationScreenshot PRIVATE atl_wtl d3d11 dxgi)
set_target_properties(DesktopDuplicationScreenshot PROPERTIES
    OUTPUT_NAME "DXGIODScreenshot"
    RUNTIME_OUTPUT_DIRECTORY "${VERSION_DIRECTORY}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${VERSION_DIRECTORY}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${VERSION_DIRECTORY}"
)

add_library(Network SHARED
    source/network/NetworkLibrary.cpp
    source/network/net.def
    resources/network/Network.rc
)
target_include_directories(Network PRIVATE
    "${CMAKE_SOURCE_DIR}/source/network"
    "${CMAKE_SOURCE_DIR}/resources/network"
    "${CMAKE_SOURCE_DIR}/third_party/curl-7.57.0/include"
)
target_compile_definitions(Network PRIVATE CURL_STATICLIB)
target_link_libraries(Network PRIVATE
    Common libcurl wininet shlwapi ws2_32 crypt32 wldap32 advapi32
)
set_target_properties(Network PROPERTIES
    OUTPUT_NAME "net"
    RUNTIME_OUTPUT_DIRECTORY "${VERSION_DIRECTORY}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${VERSION_DIRECTORY}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${VERSION_DIRECTORY}"
)

add_library(Uploader SHARED
    source/uploader/UploaderLibrary.cpp
    source/uploader/PrintscreenUploader.cpp
    source/uploader/ProgressDialog.cpp
    source/uploader/uploader.def
    resources/uploader/Uploader.rc
)
target_include_directories(Uploader
    PUBLIC  "${CMAKE_SOURCE_DIR}/source/uploader"
    PRIVATE "${CMAKE_SOURCE_DIR}/resources/uploader"
)
target_link_libraries(Uploader PRIVATE
    Common comctl32 shell32 shlwapi gdi32 user32
)
set_target_properties(Uploader PROPERTIES
    OUTPUT_NAME "uploader"
    RUNTIME_OUTPUT_DIRECTORY "${VERSION_DIRECTORY}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${VERSION_DIRECTORY}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${VERSION_DIRECTORY}"
)

add_library(Lightshot SHARED
    source/editor/LightshotLibrary.cpp
    source/editor/MainDialog.cpp
    source/editor/ScreenCapture.cpp
    source/editor/GdiPlusHelpers.cpp
    source/editor/drawing/DrawingObjects.cpp
    source/editor/interface/Controls.cpp
    source/editor/interface/Toolbars.cpp
    source/editor/Lightshot.def
    resources/editor/Lightshot.rc
)
target_include_directories(Lightshot PRIVATE
    "${CMAKE_SOURCE_DIR}/source/editor"
    "${CMAKE_SOURCE_DIR}/source/uploader"
    "${CMAKE_SOURCE_DIR}/resources/editor"
)
target_link_libraries(Lightshot PRIVATE
    Common gdiplus comdlg32 comctl32 shell32 shlwapi msimg32 winspool ole32 gdi32 user32
)
set_target_properties(Lightshot PROPERTIES
    OUTPUT_NAME "Lightshot"
    RUNTIME_OUTPUT_DIRECTORY "${VERSION_DIRECTORY}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${VERSION_DIRECTORY}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${VERSION_DIRECTORY}"
)

add_executable(StandAloneApplication WIN32
    source/application/StandAloneApplication.cpp
    source/application/TrayIcon.cpp
    source/application/ApplicationHelpers.cpp
    source/application/api/ApiRequests.cpp
    source/application/dialogs/AboutDialog.cpp
    source/application/dialogs/SigninProgressDialog.cpp
    source/application/dialogs/OptionsDialog.cpp
    resources/application/StandAloneApplication.rc
)
target_include_directories(StandAloneApplication PRIVATE
    "${CMAKE_SOURCE_DIR}/source/application"
    "${CMAKE_SOURCE_DIR}/resources/application"
)
target_link_libraries(StandAloneApplication PRIVATE
    Common comctl32 shell32 shlwapi ole32 oleaut32 gdi32 user32
)
set_target_properties(StandAloneApplication PROPERTIES
    OUTPUT_NAME "Lightshot"
    RUNTIME_OUTPUT_DIRECTORY "${VERSION_DIRECTORY}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${VERSION_DIRECTORY}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${VERSION_DIRECTORY}"
)

add_executable(Starter WIN32
    source/launcher/Starter.cpp
    resources/launcher/Starter.rc
)
target_include_directories(Starter PRIVATE
    "${CMAKE_SOURCE_DIR}/source/launcher"
    "${CMAKE_SOURCE_DIR}/resources/launcher"
)
target_link_libraries(Starter PRIVATE atl_wtl shlwapi shell32 user32)
set_target_properties(Starter PROPERTIES
    OUTPUT_NAME "Lightshot"
    RUNTIME_OUTPUT_DIRECTORY "${OUTPUT_DIRECTORY}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${OUTPUT_DIRECTORY}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${OUTPUT_DIRECTORY}"
)

add_custom_target(stage_assets ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory "${VERSION_DIRECTORY}/locales"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/resources/locales" "${VERSION_DIRECTORY}/locales"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/resources/learnmore.url" "${VERSION_DIRECTORY}/learnmore.url"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/resources/learnmore_ru.url" "${VERSION_DIRECTORY}/learnmore_ru.url"
)
