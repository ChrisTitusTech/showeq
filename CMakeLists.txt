cmake_minimum_required(VERSION 3.22)
project(ShowEQ VERSION 6.4.25 LANGUAGES CXX)
include(GNUInstallDirs)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Widgets Xml)
find_package(Threads REQUIRED)
find_package(ZLIB REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(PCAP REQUIRED IMPORTED_TARGET libpcap)
execute_process(COMMAND git describe --always --dirty WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
  OUTPUT_VARIABLE SOURCE_VERSION OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
configure_file(cmake/config.h.in config.h @ONLY)
add_library(showeq_runtime STATIC
  src/bazaarlog.cpp
  src/category.cpp
  src/combatlog.cpp
  src/compass.cpp
  src/compassframe.cpp
  src/datalocationmgr.cpp
  src/datetimemgr.cpp
  src/diagnosticmessages.cpp
  src/editor.cpp
  src/eqstr.cpp
  src/experiencelog.cpp
  src/filter.cpp
  src/filteredspawnlog.cpp
  src/filterlistwindow.cpp
  src/filtermgr.cpp
  src/filternotifications.cpp
  src/group.cpp
  src/guild.cpp
  src/guildlist.cpp
  src/guildshell.cpp
  src/interface.cpp
  src/logger.cpp
  src/mapcore.cpp
  src/map.cpp
  src/mapicon.cpp
  src/mapicondialog.cpp
  src/message.cpp
  src/messagefilter.cpp
  src/messagefilterdialog.cpp
  src/messages.cpp
  src/messageshell.cpp
  src/messagewindow.cpp
  src/netdiag.cpp
  src/netstream.cpp
  src/packetcapture.cpp
  src/packetcaptureprovider.cpp
  src/packet.cpp
  src/packetformat.cpp
  src/packetfragment.cpp
  src/packetinfo.cpp
  src/packetlog.cpp
  src/packetstream.cpp
  src/player.cpp
  src/seqlistview.cpp
  src/seqwindow.cpp
  src/skilllist.cpp
  src/spawn.cpp
  src/spawnlist2.cpp
  src/spawnlistcommon.cpp
  src/spawnlist.cpp
  src/spawnlog.cpp
  src/spawnmonitor.cpp
  src/spawnpointlist.cpp
  src/spawnshell.cpp
  src/spelllist.cpp
  src/spells.cpp
  src/spellshell.cpp
  src/statlist.cpp
  src/terminal.cpp
  src/toolbaricons.cpp
  src/util.cpp
  src/vpacket.cpp
  src/xmlconv.cpp
  src/xmlpreferences.cpp
  src/zonemgr.cpp
)
target_include_directories(showeq_runtime PUBLIC ${CMAKE_CURRENT_BINARY_DIR} src)
target_compile_definitions(showeq_runtime PUBLIC PKGDATADIR="${CMAKE_INSTALL_FULL_DATADIR}/showeq/" DISPLAY_ICONS=1 ICON_DIR="/eq-icons/")
target_link_libraries(showeq_runtime PUBLIC Qt6::Widgets Qt6::Xml Threads::Threads ZLIB::ZLIB PkgConfig::PCAP)
add_executable(showeq src/main.cpp)
target_link_libraries(showeq PRIVATE showeq_runtime)
install(TARGETS showeq RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY conf/ DESTINATION ${CMAKE_INSTALL_DATADIR}/showeq FILES_MATCHING PATTERN "*.xml" PATTERN "*.dtd")
install(FILES showeq.1 DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)

install(FILES resources/showeq.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

include(CTest)
if(BUILD_TESTING)
  add_test(NAME version COMMAND showeq --version)
  add_test(NAME help COMMAND showeq --help)
  add_executable(protocol_tests tests/protocol_tests.cpp src/packetinfo.cpp src/diagnosticmessageslight.cpp)
  target_include_directories(protocol_tests PRIVATE src ${CMAKE_CURRENT_BINARY_DIR})
  target_link_libraries(protocol_tests PRIVATE Qt6::Widgets Qt6::Xml)
  add_test(NAME protocol COMMAND protocol_tests ${CMAKE_CURRENT_SOURCE_DIR}/conf)
  add_executable(ui_smoke tests/ui_smoke.cpp)
  target_link_libraries(ui_smoke PRIVATE showeq_runtime)
  target_compile_definitions(ui_smoke PRIVATE SHOWEQ_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
  add_test(NAME ui_smoke COMMAND ui_smoke)
  set_tests_properties(ui_smoke PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 30)
endif()
