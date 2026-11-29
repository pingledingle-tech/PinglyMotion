# Tests of the .anim export dialog helpers (src/animexportdialog.*, issue #10 menu step).
# It is added from the top CMakeLists.txt, when PINGLYMOTION_TESTS is on. The dialog is drawn
# with the UI render helper (tests/uirender) in both themes at 100 to 200 percent text; set
# PINGLYMOTION_UI_OUT to a folder to get the pictures.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test Widgets)

ADD_EXECUTABLE (pinglymotion_animexportdialog_tests tst_animexportdialog.cpp ${CMAKE_SOURCE_DIR}/tests/uirender/uirender.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_animexportdialog_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/tests/uirender)
TARGET_LINK_LIBRARIES (pinglymotion_animexportdialog_tests pinglymotion_shared pinglymotion_core Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Test)
ADD_TEST (NAME animexportdialog WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_animexportdialog_tests)
SET_TESTS_PROPERTIES (animexportdialog PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
