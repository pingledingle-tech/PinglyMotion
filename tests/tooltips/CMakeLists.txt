# Every button, slider, field, choice list and tab of the real main window has a plain tip (WP-33),
# built from the library pinglymotion_app, as tests/mainwindow. The icons (icons.qrc) are added here.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_tooltips_tests tst_tooltips.cpp ${CMAKE_SOURCE_DIR}/src/icons.qrc)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_tooltips_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR})
TARGET_LINK_LIBRARIES (pinglymotion_tooltips_tests pinglymotion_app ${PINGLYMOTION_QT_LIBS} Qt6::Test)
ADD_TEST (NAME tooltips WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_tooltips_tests)
SET_TESTS_PROPERTIES (tooltips PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
