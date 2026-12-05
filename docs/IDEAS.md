# Ideas for PinglyMotion

This is a place to keep possibilities, not a promise that every idea will be built. For the product vision, user value, use cases and proposed roadmap, see [PRODUCT.md](PRODUCT.md). Existing issues and pull requests track detailed requirements and current work.

The goal is to make Second Life animation approachable and free, including AO stands, sits and dances, without requiring professional software or paid add-ons.

## Motion from ordinary video

Explore free, open source tools that estimate motion from ordinary video, so someone could start a dance without a mocap suit. Adapting the motion to Bento, handling missing depth and cleaning up the result need investigation. Today the way is to record yourself with a free tool and import the BVH ([VIDEO_GUIDE.md](VIDEO_GUIDE.md)); the import window cleans up the result. A built-in video-to-motion is not built. **Status: partly done (import and clean-up work); built-in video-to-motion is approved as [WP-31](packages/WP-31-video-to-animation.md); its status is in the package.**

## Mesh2Motion

Investigate [Mesh2Motion](https://github.com/Mesh2Motion/mesh2motion-app) as a source of animations and inspiration. Its motion uses a different skeleton, so SL Bento retargeting is needed. Check the licence and provenance of each asset and any code before reuse or distribution. **Status: done.** 233 Mesh2Motion clips (CC0) are in the reference library, with the 298 CMU clips 531 in all, each with its licence and credit line; more clips from the same source can be added the same way ([REFERENCE_LIBRARY_PLAN.md](REFERENCE_LIBRARY_PLAN.md)). Clips from Quaternius were removed on 3 Dec 2026 because Quaternius now publishes them under its own licence, which does not allow passing the assets on (see `CREDITS.md`).

## A free bridge to Second Life

Explore importing or converting animation from Blender, Maya, Mesh2Motion and other tools, fitting it to the SL Bento skeleton and exporting for Second Life. Skeleton mapping, rest poses and SL upload behaviour must be validated; an import format alone does not solve retargeting. glTF import and Blender workflows are tracked in [#12](https://github.com/pingledingle-tech/PinglyMotion/issues/12) and [#13](https://github.com/pingledingle-tech/PinglyMotion/issues/13). **Status: done for glTF and BVH.** glTF/GLB import, BVH import from other skeletons with a joint mapping, `.anim` import and export, and a Blender guide ([BLENDER.md](BLENDER.md)) are built. Other formats (FBX, Maya) are not planned.

## Preview on an avatar in Aurora

The live link over Aurora's LiveMesh works (old #78, quaternion poses in old #95); see [AURORA_LINK.md](AURORA_LINK.md). It is local to the user and does not upload an animation, and it needs the Aurora fork for now. Since 3 Dec 2026 the link goes both ways: a pose made in Aurora's Poser can be taken back, and the whole animation plays in Aurora ([WP-13](packages/WP-13-aurora-two-way.md); our fork only). Since 5 Dec 2026 the figure can also take the body shape of your avatar from Aurora ([WP-26](packages/WP-26-aurora-body-shape.md)). Further idea: proposing the link to the Aurora developers. **Status: preview, pose back, synchronised playback and body shape done; the rest are parked ideas** (see the ideas from users' wishes below).

## Pose and animation workflow

Explore easier body/face/hand posing, hand presets, mirroring, a clearer timeline, interpolation and easing, seamless looping and reusable motion sequences. BPM guides could help with dances. See [#14](https://github.com/pingledingle-tech/PinglyMotion/issues/14) and [#11](https://github.com/pingledingle-tech/PinglyMotion/issues/11). **Status: mostly done.** Hand presets, mirroring, easing per joint, a custom speed curve, looping at import, a clearer timeline and the beginner and expert views are built. BPM help for dances (a beat grid on the timeline, [WP-23](packages/WP-23-beat-help.md)) and ready-made face expressions ([WP-27](packages/WP-27-bento-face.md)) are done too.

## AI-assisted creation

Build on the existing [local control interface](CONTROL.md) so an assistant can help create and refine poses and sequences. Explore feedback from joint data and screenshots; more ambitious visual assessment and automatic dance creation need research. Keep manual workflows available. **Status: built.** The control interface, the assistant guide, `describe_pose`, `describe_motion`, `check_animation` and animation as a small table are merged ([CONTROL.md](CONTROL.md), [ASSISTANT_GUIDE.md](ASSISTANT_GUIDE.md)), and so is text to motion on the user's own PC: a sentence becomes a draft from the library ([WP-16](packages/WP-16-text-to-motion.md)). More ambitious visual assessment and automatic dance creation are still ideas.

## Own AO and creator tools

Create an AO using original animations. Explore reusable pose/motion libraries and simple LSL controller templates for furniture and poseballs. Check rights for any imported assets; creating an animation in PinglyMotion alone does not grant rights to its source material. **Status: done.** The custom AO and HUD project is done ([WP-04](packages/WP-04-pingle-ao.md); the project owner's look in Second Life is optional), and LSL templates for pose balls and furniture are done ([WP-17](packages/WP-17-sit-templates.md)). A shared pose library is approved as [WP-30](packages/WP-30-shared-pose-library.md).

## Testing scripts without Second Life

A sandbox for RLV and LSL scripts inside the program (Script Lab) and the Pingly LSL/RLV Script Checker (command `pinglyscript`), a command line tool that gives the same answers for people and AI tools. **Status: done for the approved scope** ([SCRIPT_LAB.md](SCRIPT_LAB.md), [SCRIPT_CLI.md](SCRIPT_CLI.md), [WP-08](packages/WP-08-script-test-cli.md)). It is a simulation. Objects live on after they are rezzed and taken, and can be copied and given to another avatar with a real owner change ([WP-09](packages/WP-09-object-lifecycle.md)).

## Props from Blender meshes

A prop can have the shape of a simple mesh from Blender, in the animation and in the Script Lab sandbox. **Status: done** for meshes that stand still ([WP-10](packages/WP-10-mesh-props.md)). Meshes that bend with the skeleton (A2) and scripts that see a prim as a mesh (B2) were approved by the project owner on 3 Dec 2026 and are done too.

## Ideas from viewer users' wishes

Users of Second Life viewers ask for several things in public feature wishes that an animation editor can help with. Noted in November 2026, in our own words:

- **Layered animations (done, [WP-11](packages/WP-11-layered-animations.md)).** People want a small motion (for example only the hips) to play on top of a dance. Second Life blends animations per joint by priority, so this works when the small animation only has keys on the joints it moves. Idea: make such partial animations easy to create, set their priority, and preview two layers together.
- **Freeze a pose from a playing animation (done, [WP-13](packages/WP-13-aurora-two-way.md)).** Take the pose the avatar has right now in the viewer and continue working on it in the editor. This is the "pose back from Aurora" step of the live link, limited to the user's own avatar.
- **Joints on and off (done, [WP-21](packages/WP-21-joints-on-off.md)).** Choose per joint whether the pose controls it or the running animation does: a switch in the Selected joint panel while the live link is on.
- **Posing Animesh.** Animesh objects use the same skeleton as avatars, so the live link could drive a selected Animesh object instead of the avatar. Needs a way to choose the target on the viewer side. Approved by the owner on 5 Dec 2026 as [WP-32](packages/WP-32-animesh-posing.md).
- **Two figures with anchoring (done, [WP-19](packages/WP-19-two-figures-held.md)).** Couple poses clip when body shapes differ. A second figure stands in the scene and a hand can be locked to a joint on the other figure with the IK solver, so the pair fits.

Layered animations ([WP-11](packages/WP-11-layered-animations.md)) and freezing a pose from Aurora (in [WP-13](packages/WP-13-aurora-two-way.md)) are done from the five; foot lock on import ([WP-12](packages/WP-12-foot-lock.md)) and synchronised playback with Aurora (WP-13) came from the same list. Joints on and off ([WP-21](packages/WP-21-joints-on-off.md)) and two figures with anchoring ([WP-19](packages/WP-19-two-figures-held.md)) are done too, and so are LSL templates for furniture ([WP-17](packages/WP-17-sit-templates.md)) and BPM help for dances ([WP-23](packages/WP-23-beat-help.md)) from the parked list ([packages/PARKED.md](packages/PARKED.md)); Animesh posing is approved as [WP-32](packages/WP-32-animesh-posing.md). These wishes also support proposing the live link to the Aurora developers as a general tool link: a key-frame editor with a timeline is asked for there, and the editor already exists here. **Status: four of the five done; Animesh posing approved (WP-32); proposing the link to Aurora is an idea.**

## Keeping ideas useful

Add the user problem, expected value, dependencies and an issue link when an idea becomes concrete. The project owner decides priorities; no ordering here is a delivery commitment.
