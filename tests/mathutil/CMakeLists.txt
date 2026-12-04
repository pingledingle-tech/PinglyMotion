# Test of the shared maths helpers (src/mathutil.h, header only).
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_mathutil_tests tst_mathutil.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_mathutil_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_LINK_LIBRARIES (pinglymotion_mathutil_tests ${PINGLYMOTION_QT_LIBS} Qt6::Test)
ADD_TEST (NAME mathutil COMMAND pinglymotion_mathutil_tests)
SET_TESTS_PROPERTIES (mathutil PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
