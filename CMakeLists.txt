cmake_minimum_required(VERSION 3.16)
project(styletest LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(styletest WIN32
    src/main.cpp
    src/pages.cpp
    src/dialogs.cpp
    res/app.rc)

target_include_directories(styletest PRIVATE src res)

target_compile_definitions(styletest PRIVATE
    UNICODE _UNICODE
    WINVER=0x0600 _WIN32_WINNT=0x0600 _WIN32_IE=0x0600)

target_link_libraries(styletest PRIVATE
    comctl32 uxtheme comdlg32 shell32 ole32 gdi32 user32 advapi32)

if(MINGW)
    # No STL, no exceptions, no RTTI: libc++ and libunwind drag in SRW locks,
    # condition variables and Fls*, none of which exist on Windows XP.
    target_compile_options(styletest PRIVATE -fno-exceptions -fno-rtti)

    # -municode selects wWinMainCRTStartup; -static and -nostdlib++ remove the
    # runtime DLL dependencies; the subsystem and OS version fields let the
    # Windows XP loader accept the image.
    target_link_options(styletest PRIVATE
        -municode
        -static
        -nostdlib++
        -Wl,--major-subsystem-version,5
        -Wl,--minor-subsystem-version,1
        -Wl,--major-os-version,5
        -Wl,--minor-os-version,1)
elseif(MSVC)
    target_link_options(styletest PRIVATE /SUBSYSTEM:WINDOWS,5.01 /ENTRY:wWinMainCRTStartup)
endif()
