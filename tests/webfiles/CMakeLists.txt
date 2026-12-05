# Tests of files in and out of the browser (WP-05 part 3, src/webfiles.h): the safe name of an
# upload, where uploads and downloads are kept, the size limit, and (read from the source) that every
# file picker of the program has a web-build way. It is added from tests/CMakeLists.txt.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_webfiles_tests tst_webfiles.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_webfiles_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_COMPILE_DEFINITIONS (pinglymotion_webfiles_tests PRIVATE PINGLYMOTION_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
TARGET_LINK_LIBRARIES (pinglymotion_webfiles_tests pinglymotion_shared pinglymotion_core ${PINGLYMOTION_QT_LIBS} Qt6::Test)
ADD_TEST (NAME webfiles WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_webfiles_tests)
SET_TESTS_PROPERTIES (webfiles PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
