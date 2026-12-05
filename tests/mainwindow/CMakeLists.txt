# Test of the real main window (src/pinglymotionwindow*.cpp) and its 3D view (src/animationview.cpp),
# built from the library pinglymotion_app that the program itself links, so it tests the window the
# user gets and not a copy. The icons (icons.qrc) are added here, as in the program.
# A folder of its own, added from the top CMakeLists.txt.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_mainwindow_tests tst_mainwindow.cpp ${CMAKE_SOURCE_DIR}/tests/uirender/uirender.cpp ${CMAKE_SOURCE_DIR}/src/icons.qrc)
TARGET_COMPILE_DEFINITIONS (pinglymotion_mainwindow_tests PRIVATE PINGLYMOTION_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
TARGET_INCLUDE_DIRECTORIES (pinglymotion_mainwindow_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/tests/uirender ${CMAKE_CURRENT_BINARY_DIR})
TARGET_LINK_LIBRARIES (pinglymotion_mainwindow_tests pinglymotion_app ${PINGLYMOTION_QT_LIBS} Qt6::Test)
ADD_TEST (NAME mainwindow WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_mainwindow_tests)
SET_TESTS_PROPERTIES (mainwindow PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
