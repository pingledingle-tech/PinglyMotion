Branch: refactor/control-error-results
Status: done
Pull request: #594
Files:
- src/controlapi.*
- src/controlapibody.cpp
- src/controlapihand.cpp
- src/pinglymotionwindow.cpp
- tests/tst_control.cpp
- tests/scriptlabpanel/tst_scriptlabpanel.cpp
- fuzz/fuzz_control.cpp
- fuzz/fuzz_controlserver.cpp
- fuzz/CMakeLists.txt
- tests/librarypanel/tst_librarypanel.cpp
- tests/scriptlabcontroller/tst_scriptlabcontroller.cpp
- tests/bodymeasure/tst_bodymeasure.cpp
- tests/tst_scriptlabwhole.cpp
- tests/scriptlabpanel/tst_scriptlabinput.cpp
- tests/scriptlabpanel/tst_scriptlabdesign.cpp
- tests/scriptlabpanel/tst_scriptlabobjects.cpp
- docs/packages/WP-03-audit-release-cleanup.md
- docs/STATUS.md

## What

WP-03, error-reporting convention (issue 207), last part: the `QString& error`
virtuals in `ControlHost` and the helpers in `ControlApi` (`controlapi.h`)
return small result structs instead, like the earlier parts did. No change in
what the commands answer.
