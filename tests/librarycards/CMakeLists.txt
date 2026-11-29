# Text cards of the library clips (WP-02 task E1, src/librarycard.*) and the tool that writes library/cards.json.
# It is added from the top CMakeLists.txt, when PINGLYMOTION_TESTS is on.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_library_cards ${CMAKE_SOURCE_DIR}/tools/library_cards.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_library_cards PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_LINK_LIBRARIES (pinglymotion_library_cards pinglymotion_shared pinglymotion_core Qt6::Core Qt6::Gui)

ADD_EXECUTABLE (pinglymotion_librarycards_tests tst_librarycards.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_librarycards_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_COMPILE_DEFINITIONS (pinglymotion_librarycards_tests PRIVATE PINGLYMOTION_LIBRARY="${CMAKE_SOURCE_DIR}/library")
TARGET_LINK_LIBRARIES (pinglymotion_librarycards_tests pinglymotion_shared pinglymotion_core Qt6::Core Qt6::Gui Qt6::Test)
# run from bin/ so ./data is found, like the program itself
ADD_TEST (NAME librarycards WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_librarycards_tests)
SET_TESTS_PROPERTIES (librarycards PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
