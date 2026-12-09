Branch: claude/project-thread-36j6mt
Status: done
Pull request: pending
Files:
- src/scriptlab/lsl/parser.cpp
- src/scriptlab/lsl/parser_checker.cpp
- src/scriptlab/lsl/parser_internal.h
- src/gltfimport.cpp
- src/gltfimportmesh.cpp
- src/gltfreader.h
- src/CMakeLists.txt

## What

Pure move, no behaviour change: the LSL checker leaves parser.cpp (1288 lines), and the mesh reading of the glTF reader leaves gltfimport.cpp (1267 lines), so no source file is over 1200 lines because of these two. The parser change needs a green fuzz.yml before merge.

## Wishes

