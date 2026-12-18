# What a screen reader hears about the current frame (src/framespeech.h, audit 18 Dec 2026).
# A folder of its own, added from the top CMakeLists.txt.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)
SET (CMAKE_AUTOMOC ON)
ADD_EXECUTABLE (pinglymotion_framespeech_tests tst_framespeech.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_framespeech_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_BINARY_DIR})
TARGET_COMPILE_DEFINITIONS (pinglymotion_framespeech_tests PRIVATE PINGLYMOTION_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
TARGET_LINK_LIBRARIES (pinglymotion_framespeech_tests ${PINGLYMOTION_QT_LIBS} Qt6::Test)
ADD_TEST (NAME framespeech WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_framespeech_tests)
SET_TESTS_PROPERTIES (framespeech PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
