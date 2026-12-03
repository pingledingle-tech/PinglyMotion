# The update check (docs/SECURITY_PRIVACY.md, section 1): what the request sends, the 1 MB limit,
# a failed check tried again at the next start, What's new before the check, the settings that
# are on by default. Through a small web server on 127.0.0.1, never the internet.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test Widgets Network)

ADD_EXECUTABLE (pinglymotion_updatecheck_tests tst_updatecheck.cpp
                ${CMAKE_SOURCE_DIR}/src/updatechecker.cpp
                ${CMAKE_SOURCE_DIR}/src/updateinstaller.cpp
                ${CMAKE_SOURCE_DIR}/src/updatenotificationdialog.cpp
                ${CMAKE_SOURCE_DIR}/src/whatsnewdialog.cpp
                ${CMAKE_SOURCE_DIR}/src/updatersettings.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_updatecheck_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_BINARY_DIR})
TARGET_LINK_LIBRARIES (pinglymotion_updatecheck_tests pinglymotion_shared pinglymotion_core ${PINGLYMOTION_QT_LIBS} Qt6::Test)
ADD_TEST (NAME updatecheck WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_updatecheck_tests)
SET_TESTS_PROPERTIES (updatecheck PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
