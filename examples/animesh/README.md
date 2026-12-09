# Animesh template: make an Animesh object play your animation

A ready LSL script that makes an Animesh object (a pet, a creature, an NPC) play the animations in its contents, without writing a script (work package [WP-32](../../docs/packages/WP-32-animesh-posing.md)).

[`animesh.lsl`](animesh.lsl) plays the first animation in the object as soon as it is rezzed. Touch the object to play the next one; after the last comes the first again. It can also change by itself every few seconds.

## How to use it

1. In PinglyMotion, make or open the animation and choose **File > Export for Second Life (.anim)...**.
2. In Second Life, upload the `.anim` file (Build > Upload > Animation).
3. Rez your rigged mesh, edit it, and tick **Animated Mesh** on the **Features** tab (this turns it into Animesh).
4. Open its **Contents** and drag in the animation (or several) and `animesh.lsl`.
5. The object starts to move, and the script says in chat which animation plays. Touch it for the next one.

You never type an animation name: the script reads the object's contents. Drop in a new animation and it starts again from the first.

## Settings

The script starts with a short list of settings between `---------- settings ----------` lines:

- `START_PLAYING`: `TRUE` plays the first animation at once; `FALSE` waits for the first touch.
- `TOUCH_TO_CHANGE`: `TRUE` lets a touch play the next animation; `FALSE` ignores touches.
- `OWNER_ONLY`: `TRUE` lets only the owner's touch change it.
- `LOOP_SECONDS`: more than `0` changes to the next animation by itself every so many seconds (`10.0` is every ten seconds); `0` stays on one.
- `SAY_NAME`: `TRUE` tells the owner in chat which animation plays.

## Good to know

- An Animesh object plays animations without asking anyone for permission, unlike an avatar.
- The animation should be made for the same skeleton as the mesh. Animations for avatars work on Animesh made for the avatar skeleton.
- A Second Life rule limits how many Animesh objects a region and an avatar may have, and how many triangles each may have; see the Second Life wiki page "Animesh".

## How it was checked

The script was compiled and run with the Pingly LSL/RLV Script Checker (`pinglyscript`, [docs/SCRIPT_CLI.md](../../docs/SCRIPT_CLI.md)):

```
pinglyscript check --strict animesh.lsl
pinglyscript run animesh.lsl --test animesh.pinglytest.json
pinglyscript suite . --mutate
```

The test file plays the first animation, touches the object (also as a stranger), changes its contents and its owner, and checks which animation started and stopped. `pinglysuite.json` asks for 70 % of the lines and 80 % killed mutants (the test method in `CLAUDE.md`); on 9 Dec 2026 the test reached 80 % of the lines and killed 29 of 35 mutants (82.9 %). The mutants left only matter with other settings, which `tests/test_animesh_template.py` runs in every build: no animation, one animation, `OWNER_ONLY`, `LOOP_SECONDS`, `START_PLAYING`, `TOUCH_TO_CHANGE` and `SAY_NAME`.

A pass is a result in the sandbox, a simulation, not in Second Life. Try it on your Animesh in Second Life too.

## The figure on the Script Lab web page

The figure on the Script Lab web page plays the object animations a script starts (`llStartObjectAnimation`, `llStopObjectAnimation`) as well as an avatar's, each with a stand-in motion chosen by its name. The web page gives the object no contents, so this template only says "Put an animation..." there; a script that starts an animation by name shows it.
