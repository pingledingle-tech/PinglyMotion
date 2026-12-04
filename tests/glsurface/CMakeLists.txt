# Test of the widget the web build's 3D view draws on (src/glsurfacewidget.h with
# PINGLYMOTION_GL_IMAGE, WP-05 part 2): pictures drawn offscreen and painted.
# A folder of its own, added from the top CMakeLists.txt.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_glsurface_tests tst_glsurface.cpp ${CMAKE_SOURCE_DIR}/src/glsurfacewidget.cpp)
TARGET_COMPILE_DEFINITIONS (pinglymotion_glsurface_tests PRIVATE PINGLYMOTION_GL_IMAGE)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_glsurface_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_LINK_LIBRARIES (pinglymotion_glsurface_tests ${PINGLYMOTION_QT_LIBS} Qt6::Test OpenGL::GL)
SET_TARGET_PROPERTIES (pinglymotion_glsurface_tests PROPERTIES AUTOMOC ON)
# An OpenGL context: Qt's offscreen platform gets one from the X server, so without a display
# the test runs under xvfb-run when it is there; with neither it skips (QSKIP says why).
FIND_PROGRAM (PINGLYMOTION_XVFB_RUN xvfb-run)
IF (PINGLYMOTION_XVFB_RUN)
  ADD_TEST (NAME glsurface WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin
            COMMAND sh -c "if [ -n \"$DISPLAY\" ]; then exec \"$0\"; else exec ${PINGLYMOTION_XVFB_RUN} -a -s '-screen 0 640x480x24' \"$0\"; fi"
                    $<TARGET_FILE:pinglymotion_glsurface_tests>)
ELSE ()
  ADD_TEST (NAME glsurface WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_glsurface_tests)
ENDIF ()
SET_TESTS_PROPERTIES (glsurface PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
