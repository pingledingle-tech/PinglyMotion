ID: WP-17
Title: LSL Templates for Pose Balls and Furniture
Status: active
Owner-approved: yes
Priority: 1
Reason: Idea 5 of the parked list. The project owner started it on 4 Dec 2026 20:13 Oslo by answering «A» («Start nå») to: "LSL-maler for møbler og poseballer ... jobben lager malene, tester dem med pinglyscript og legger dem inn." Gain: an animation exported from PinglyMotion becomes a working sit object in Second Life without writing a script.

## Tasks

- [ ] 1. A pose ball template `examples/sit/poseball.lsl`: one avatar sits, the first animation in the object plays (no name to type), the ball hides while someone sits and shows again when they stand, the animation stops on standing. Settings at the top (sit offset and rotation, hover text, sit text, hide or not).
- [ ] 2. A furniture template `examples/sit/furniture.lsl`: one avatar sits on the object; every animation in the object can be chosen from a menu (pages of nine when there are more), the sitter or the owner can open it by touching, the first animation starts at once, nothing stays running when the sitter stands. For two people, put one template in each of two prims.
- [ ] 3. Test files next to each template (`*.pinglytest.json`) that sit, choose, stand and check what the script said and did, and a ctest (`tests/test_sit_templates.py`) that runs `pinglyscript check --strict` and `pinglyscript run` on them. A short how-to in `examples/sit/README.md`: export the animation, put it with the script into a prim, sit.

## Limits

- The checks run in the pinglyscript sandbox, a simulation: where the avatar ends up (the sit offset) and how the animation looks can only be judged in Second Life. One optional step for the owner goes into `docs/testing/next-beta.md` only if the program itself changes (it does not here).
- One script animates one avatar (a Second Life rule: a script holds permissions for one avatar). Couples use one script per seat.
- Nothing in the program's windows changes; the templates are plain files the user copies.
