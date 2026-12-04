# Tests of the search from a sentence to library clips (src/motionsearch.*, text to motion part 2):
# splitting into phrases, the word list, the ranking, and the fixed set of 20 sentences in
# sentences.json against the library index. It is added from tests/CMakeLists.txt.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_motionsearch_tests tst_motionsearch.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_motionsearch_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_COMPILE_DEFINITIONS (pinglymotion_motionsearch_tests PRIVATE
  PINGLYMOTION_LIBRARY="${CMAKE_SOURCE_DIR}/library"
  PINGLYMOTION_TEST_SOURCE="${CMAKE_SOURCE_DIR}/tests")
TARGET_LINK_LIBRARIES (pinglymotion_motionsearch_tests pinglymotion_shared pinglymotion_core Qt6::Core Qt6::Test)
ADD_TEST (NAME motionsearch COMMAND pinglymotion_motionsearch_tests)
