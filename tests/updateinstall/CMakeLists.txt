# Installing a signed update (WP-03): the plan, the manifest for the offered release, the
# AppImage swap, the Windows helper script (run for real on Windows), the download through a
# small web server on this PC, and the update window and the Help > About switch.
# Test keys are made inside the test; no key is stored in the repository.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test Widgets Network)

ADD_EXECUTABLE (pinglymotion_updateinstall_tests tst_updateinstall.cpp
                ${CMAKE_SOURCE_DIR}/src/updateinstaller.cpp
                ${CMAKE_SOURCE_DIR}/src/updatenotificationdialog.cpp
                ${CMAKE_SOURCE_DIR}/src/aboutdialog.cpp
                ${CMAKE_SOURCE_DIR}/src/aboutcredits.cpp
                ${CMAKE_SOURCE_DIR}/src/updatersettings.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_updateinstall_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_BINARY_DIR})
TARGET_LINK_LIBRARIES (pinglymotion_updateinstall_tests pinglymotion_shared pinglymotion_core ${PINGLYMOTION_QT_LIBS} Qt6::Test)
ADD_TEST (NAME updateinstall WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_updateinstall_tests)
SET_TESTS_PROPERTIES (updateinstall PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
