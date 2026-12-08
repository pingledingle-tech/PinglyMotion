Branch: claude/project-thread-gd6l8f
Status: active
Pull request: #818
Files:
- src/scriptlab/lsl/builtins_detail_objects.h
- src/scriptlab/lsl/builtins_detail_appearance.h
- src/scriptlab/lsl/builtins_internal.h
- src/scriptlab/lsl/builtins_detail_values.h
- src/scriptlab/lsl/world.h
- src/scriptlab/lsl/builtins.cpp
- src/scriptlab/lsl/builtins_object.cpp
- src/scriptlab/lsl/builtins_gap.cpp
- src/scriptlab/lsl/builtins_prims.cpp
- tests/tst_lslprims.cpp
- tests/tst_lslappearance.cpp
- tests/CMakeLists.txt
- docs/CONTROL.md
- docs/LSL_GAP_FUNCTIONS.md
- docs/packages/WP-08-script-test-cli.md
- docs/packages/WISHES.md
- docs/STATUS.md

## What

The Script Lab sandbox runs every appearance rule of llSetPrimitiveParams and llGetPrimitiveParams (normal and specular maps, shine and bump, point light, alpha mode, glTF overrides, click action, sit target and the rest), so theme scripts such as OpenCollar's Themes app no longer stop the script.
