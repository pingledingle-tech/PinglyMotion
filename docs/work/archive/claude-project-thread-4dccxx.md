Branch: claude/project-thread-4dccxx
Status: done
Pull request: #857
Files:
- src/motioncleanup.*
- src/motionimport.cpp
- src/controlapi.cpp
- docs/CONTROL.md
- tools/mcp/commands.json
- tests/motioncleanup/tst_motioncleanup.cpp
- tests/motionimport/tst_motionimport.cpp
- .github/workflows/build.yml
- .github/workflows/latest.yml

## What

Import keeps a file's own start pose. Importing a BVH that PinglyMotion made before (frame 1 is the start pose,
every turn zero) with `in_place` or `loop_seam` treated that standing pose as motion: the loop eased into
standing, and a new start pose was added at the crawl's height, so the clip sank under the floor. Now the
import takes the file's own start pose off, runs the switches on the motion, and puts it back as it was
(`steps` begins with `own_start_pose`). Found while making an in-place crawl loop for the owner.

Also: the Windows runner image lost `unzip` in Git Bash on 12 Dec 2026 (the nightly build of main failed at
"Install ccache" the same way), so the ccache zip is unpacked with PowerShell's Expand-Archive in `build.yml`
and `latest.yml`.
