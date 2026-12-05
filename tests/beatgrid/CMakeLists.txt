# Tests of BPM help for dances (WP-23, src/beatgrid.*, src/beatgriddialog.*): the
# beat arithmetic, tap tempo, saving the grid in a .dingle file, Edit > Put keys
# on the beat, the beat lines and the snapping on the timeline, and the
# Beat grid window. It is added from tests/CMakeLists.txt.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_beatgrid_tests tst_beatgrid.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_beatgrid_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_COMPILE_DEFINITIONS (pinglymotion_beatgrid_tests PRIVATE PINGLYMOTION_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
TARGET_LINK_LIBRARIES (pinglymotion_beatgrid_tests pinglymotion_shared pinglymotion_core ${PINGLYMOTION_QT_LIBS} Qt6::Test)
ADD_TEST (NAME beatgrid WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_beatgrid_tests)
SET_TESTS_PROPERTIES (beatgrid PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
