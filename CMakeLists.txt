cmake_minimum_required(VERSION 3.21)
project(img-dzk VERSION 0.2.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS
  Core Gui OpenGL Network Qml Quick QuickControls2 Svg DBus Concurrent Test)

find_package(PkgConfig REQUIRED)
pkg_check_modules(MPV REQUIRED IMPORTED_TARGET mpv)
pkg_check_modules(EXIV2 REQUIRED IMPORTED_TARGET exiv2)
pkg_check_modules(HEIF REQUIRED IMPORTED_TARGET libheif)
pkg_check_modules(AVIF REQUIRED IMPORTED_TARGET libavif)
pkg_check_modules(JXL REQUIRED IMPORTED_TARGET libjxl libjxl_threads)
pkg_check_modules(WEBP REQUIRED IMPORTED_TARGET libwebp libwebpdemux)
pkg_check_modules(RAW REQUIRED IMPORTED_TARGET libraw_r)
pkg_check_modules(LCMS2 REQUIRED IMPORTED_TARGET lcms2)
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET libavformat libavcodec libavutil libswscale)

file(GLOB img_dzk_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM img_dzk_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)

add_library(img_dzk_core STATIC ${img_dzk_sources})
target_include_directories(img_dzk_core PUBLIC src)
target_link_libraries(img_dzk_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::OpenGL Qt6::Network Qt6::Qml Qt6::Quick
  Qt6::QuickControls2 Qt6::Svg Qt6::DBus Qt6::Concurrent
  PkgConfig::MPV
  PkgConfig::EXIV2
  PkgConfig::HEIF
  PkgConfig::AVIF
  PkgConfig::JXL
  PkgConfig::WEBP
  PkgConfig::RAW
  PkgConfig::LCMS2
  PkgConfig::FFMPEG)
target_compile_options(img_dzk_core PUBLIC -Wall -Wextra)

add_executable(img-dzk src/main.cpp src/resources.qrc)
target_link_libraries(img-dzk PRIVATE img_dzk_core)

enable_testing()
add_executable(img_dzk_tests tests/img_dzk_tests.cpp src/resources.qrc)
target_link_libraries(img_dzk_tests PRIVATE img_dzk_core Qt6::Test)
add_test(NAME img_dzk_tests COMMAND img_dzk_tests)
set_tests_properties(img_dzk_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

include(GNUInstallDirs)
install(TARGETS img-dzk RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/img-dzk.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/img-dzk.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/img-dzk)
