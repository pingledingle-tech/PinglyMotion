# Test of the Face tab (WP-27 parts 2 and 3: src/facetab.*): every text (and that it is the
# mockup's), greyed controls with their reasons, the expression tiles with the keyboard, Strength,
# what the face shows, Reset face, the three buttons for the face over time, the keys made on a
# real animation saved and opened again, and the panel in both themes at 100, 150 and 200 percent
# text and at every width of the Joints panel with nothing clipped.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_facetab_tests tst_facetab.cpp ${CMAKE_SOURCE_DIR}/tests/uirender/uirender.cpp)
TARGET_COMPILE_DEFINITIONS (pinglymotion_facetab_tests PRIVATE PINGLYMOTION_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
TARGET_INCLUDE_DIRECTORIES (pinglymotion_facetab_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/tests/uirender ${CMAKE_CURRENT_BINARY_DIR} ${CMAKE_BINARY_DIR}/src)
TARGET_LINK_LIBRARIES (pinglymotion_facetab_tests pinglymotion_shared pinglymotion_core ${PINGLYMOTION_QT_LIBS} Qt6::Test)
IF (WIN32)
  TARGET_LINK_LIBRARIES (pinglymotion_facetab_tests ws2_32)
ENDIF (WIN32)
ADD_TEST (NAME facetab WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_facetab_tests)
SET_TESTS_PROPERTIES (facetab PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
