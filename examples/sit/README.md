# Sit templates: pose balls and furniture

Two ready LSL scripts that turn an animation made in PinglyMotion into a working sit object in Second Life, without writing a script (work package [WP-17](../../docs/packages/WP-17-sit-templates.md)).

| Script | What it does |
|---|---|
| [`poseball.lsl`](poseball.lsl) | A pose ball: one avatar sits (a left click sits), the first animation in the object plays, the ball turns invisible, and the animation stops when the avatar stands up. |
| [`furniture.lsl`](furniture.lsl) | A chair, bed or sofa: one avatar sits, the first animation plays and a menu lists every animation in the object (nine to a page, with **Next >>** and **<< Back**). Touch the object for the menu again; **Stand** stands the avatar up. The sitter and the owner can choose. |

## How to use one

1. In PinglyMotion, make or open the animation and choose **File > Export for Second Life (.anim)...**.
2. In Second Life, upload the `.anim` file (Build > Upload > Animation).
3. Rez a prim (or take your chair), open its **Contents** and drag in the animation and one of the scripts.
4. Sit on it. The script says in chat which animation it will play.

You never type an animation name: the scripts read the object's contents. Drop in a new animation and the script picks it up.

## Settings

Each script starts with a short list of settings between `---------- settings ----------` lines:

- `SIT_OFFSET`: where the avatar sits, in metres from the centre of the prim (`<0, 0, 0.5>` is half a metre up). Change it until the avatar sits where it should, then save the script.
- `SIT_ROTATION`: which way the avatar faces, in degrees (`<0, 0, 90>` turns it a quarter round).
- `SIT_TEXT`: the word in the right-click menu instead of "Sit Here".
- Pose ball only: `HOVER_TEXT`, `TEXT_COLOR` and `HIDE_WHEN_SAT`.
- Furniture only: `MENU_ON_SIT` (open the menu by itself when someone sits), `OWNER_CHOOSES` (the owner may choose too) and `MENU_TIMEOUT`.

A change to the sit offset takes effect for the next person who sits: stand up and sit again.

## Two people

One script can animate only one avatar (a Second Life rule). For a couple, use two prims: two pose balls, or two linked prims of a sofa with `furniture.lsl` and the animations in each prim. Each person's animation starts when that person sits, so two halves of a couple animation can be out of step; choosing the pose again from the menu starts it again.

## How they were checked

Every script was compiled and run with the Pingly LSL/RLV Script Checker (`pinglyscript`, [docs/SCRIPT_CLI.md](../../docs/SCRIPT_CLI.md)):

```
pinglyscript check --strict poseball.lsl furniture.lsl
pinglyscript run poseball.lsl --test poseball.pinglytest.json
pinglyscript run furniture.lsl --test furniture.pinglytest.json
pinglyscript run --test couple.pinglytest.json
```

The test files sit an avatar down, choose from the menu (also on the second page and with a name longer than a button), stand up, and check that the right animation started and stopped and that no listen or timer is left open. `tests/test_sit_templates.py` runs all of this in every build, with a few more cases (no animation in the object, a touch from someone else, a second avatar on a taken pose ball).

This is a simulation, not Second Life: where the avatar ends up and how the animation looks can only be seen in Second Life. The scripts send no RLV commands.

