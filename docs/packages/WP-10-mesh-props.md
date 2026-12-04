ID: WP-10
Title: Simple Blender Meshes as Props (in the program and in Script Lab)
Status: done
Owner-approved: yes
Priority: 10
Reason: The project owner asked on 2 Dec 2026 whether meshes can come in and answered «Begge» (both: into the program and into the Script Lab sandbox); on 3 Dec 2026 11:22 Oslo the owner approved parts A1 and B1 («Kjør A1 og B1, rene enkle blender mesh som kan legges inn»). A1 and B1 are merged (3 Dec 2026). On 3 Dec 2026 21:32 Oslo the owner wrote «Jeg vil gjerne ha mesh til skjelett jeg for eborn»; the job chat read this as the approval of A2 (meshes that bend with the skeleton) and B2 (scripts that see a prim as a mesh). That reading is an interpretation of the owner's words. A2 and B2 are merged too (the pull request "Meshes that bend with the skeleton, and scripts that see a mesh prim", 3 Dec 2026), so all four parts are done.

## Tasks

- [x] A1. A prop can have the shape of a simple mesh file from Blender (`.glb`, `.gltf` with the data inside the file, or `.obj`): a safe reader with limits, the mesh fitted into the prop's size like a Second Life mesh prim (the prop's Size is the mesh's real size), a **Mesh file** button that adds such a prop, the Shape choice **Mesh** with **Choose file** in the Selected prop page, saved in the `.dingle` file with a path next to the file, tests and a fuzz target.
- [x] A2. A mesh that bends with the skeleton: a rigged `.glb` or `.gltf` (skin weights `JOINTS_0`/`WEIGHTS_0`, bones named like the Second Life skeleton, for example from Avastar or Bento Buddy; collision volume names such as `L_UPPER_ARM` count too) is worn by the figure and bends with its joints. The switch **Bends with the skeleton** in the Selected prop page, saved as `worn` in the `.dingle` file, undo, Script Lab prims, the example `examples/meshes/sleeve.glb`, tests and fuzzing of the new reader.
- [x] B2. Scripts see a mesh prim: `llGetPrimitiveParams([PRIM_TYPE])` answers `PRIM_TYPE_SCULPT` with `PRIM_SCULPT_TYPE_MESH`, `llGetNumberOfSides` answers the mesh's faces (one per material, at most 8), and setting `PRIM_TYPE` on a mesh prim does nothing, as in Second Life. Script Lab folders give it by themselves (the faces are counted from the mesh file); `lsl_run` and `pinglyscript run` take `meshes` in an object.
- [x] B1. Script Lab shows a prim with its mesh: a `.glb`, `.gltf` or `.obj` file in the prim's folder (or a `mesh` entry for the prop in `example.json`) gives the prim's prop that shape in the 3D view.

## Limits

- A mesh that bends follows the joints by name only: bones the program does not know follow the nearest known bone above them. No fitted mesh (the collision volume bones are not scaled), no shape sliders and no alpha masks on the body under it.
- Only the active figure wears its meshes; the second figure in the scene does not.
- A script sees one mesh file as one prim (Second Life would make a linkset from a file with several objects), and the map key of a mesh prim is `NULL_KEY` (the sandbox has no asset).
- No pictures (textures) or materials; the mesh has the prop's colour.
- Not Collada (`.dae`): Blender saves `.glb` from the same scene. A new Collada reader would be a large new parser (DECISIONS.md, Assimp).
- Nothing here is tested in Second Life.
