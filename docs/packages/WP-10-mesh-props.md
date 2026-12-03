ID: WP-10
Title: Simple Blender Meshes as Props (in the program and in Script Lab)
Status: done
Owner-approved: yes
Priority: 10
Reason: The project owner asked on 2 Dec 2026 whether meshes can come in and answered «Begge» (both: into the program and into the Script Lab sandbox); on 3 Dec 2026 11:22 Oslo the owner approved parts A1 and B1 («Kjør A1 og B1, rene enkle blender mesh som kan legges inn»). A1 and B1 are merged. Meshes that bend with the skeleton (A2) and scripts that see a prim as a mesh (B2) are not approved and are not started.

## Tasks

- [x] A1. A prop can have the shape of a simple mesh file from Blender (`.glb`, `.gltf` with the data inside the file, or `.obj`): a safe reader with limits, the mesh fitted into the prop's size like a Second Life mesh prim (the prop's Size is the mesh's real size), a **Mesh file** button that adds such a prop, the Shape choice **Mesh** with **Choose file** in the Selected prop page, saved in the `.dingle` file with a path next to the file, tests and a fuzz target.
- [x] B1. Script Lab shows a prim with its mesh: a `.glb`, `.gltf` or `.obj` file in the prim's folder (or a `mesh` entry for the prop in `example.json`) gives the prim's prop that shape in the 3D view.

## Limits

- Only meshes that stand still: a mesh that bends with the skeleton (rigged clothes or bodies) is drawn in its rest pose and does not follow the joints.
- No pictures (textures) or materials; the mesh has the prop's colour.
- Not Collada (`.dae`): Blender saves `.glb` from the same scene. A new Collada reader would be a large new parser (DECISIONS.md, Assimp).
- Nothing here is tested in Second Life.
