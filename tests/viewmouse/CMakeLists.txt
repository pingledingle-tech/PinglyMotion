# The mouse in the real 3D view: clicking a joint picks it, dragging it pulls the limb. Picking
# reads the OpenGL picture, so this test needs a display with OpenGL (on Linux: xvfb-run with
# Mesa, as the CI's GUI runs). Without a display it says so and skips; the CI runs it under
# xvfb-run in the Linux job. Built from pinglymotion_app, the library the program links.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_viewmouse_tests tst_viewmouse.cpp ${CMAKE_SOURCE_DIR}/src/icons.qrc)
TARGET_COMPILE_DEFINITIONS (pinglymotion_viewmouse_tests PRIVATE PINGLYMOTION_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
TARGET_INCLUDE_DIRECTORIES (pinglymotion_viewmouse_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_BINARY_DIR})
TARGET_LINK_LIBRARIES (pinglymotion_viewmouse_tests pinglymotion_app ${PINGLYMOTION_QT_LIBS} Qt6::Test)
ADD_TEST (NAME viewmouse WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_viewmouse_tests)
