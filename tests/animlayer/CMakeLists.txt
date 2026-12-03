# Tests of layered animations, a small motion on top of a dance (WP-11; src/animlayer.*, the 3D
# view's dance under the layer, File > Preview on top of a dance... and the export's layer box):
# every text exactly, which joints move, which dance frame plays, a real animation from the
# program's start pose, and the window's wiring (read from its source).
# It is added from tests/CMakeLists.txt, when PINGLYMOTION_TESTS is on.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_animlayer_tests tst_animlayer.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_animlayer_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_COMPILE_DEFINITIONS (pinglymotion_animlayer_tests PRIVATE PINGLYMOTION_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
TARGET_LINK_LIBRARIES (pinglymotion_animlayer_tests pinglymotion_shared pinglymotion_core ${PINGLYMOTION_QT_LIBS} Qt6::Test)
ADD_TEST (NAME animlayer WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_animlayer_tests)
SET_TESTS_PROPERTIES (animlayer PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
