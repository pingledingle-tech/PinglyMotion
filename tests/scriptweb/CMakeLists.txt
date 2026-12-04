# Script Lab on the web (WP-15): the JSON entry the page calls (src/scriptweb/scriptwebapi.*), checked on
# the desktop: the same answers as pinglyscript, suggestions, help, names, examples, and wrong requests.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_scriptweb_tests tst_scriptweb.cpp)
TARGET_COMPILE_DEFINITIONS (pinglymotion_scriptweb_tests PRIVATE
  PINGLYMOTION_EXAMPLES_DIR="${CMAKE_SOURCE_DIR}/examples/scriptlab")
TARGET_LINK_LIBRARIES (pinglymotion_scriptweb_tests pinglyscript_webapi Qt6::Core Qt6::Test)
ADD_TEST (NAME scriptweb COMMAND pinglymotion_scriptweb_tests)
