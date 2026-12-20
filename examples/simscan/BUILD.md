# How to build Pingle Sim Analyzer in Second Life

*Norsk: [BYGG_HUD.md](BYGG_HUD.md).*

One step at a time; after each step it says what you should see. You need a place where you may build (your own
land or a sandbox). The whole HUD is one box with five scripts.

Get the scripts here (open the link, select all with Ctrl+A and copy with Ctrl+C):

- The scanner: <https://raw.githubusercontent.com/pingledingle-tech/PinglyMotion/main/examples/simscan/simscan_core.lsl>
- The menu: <https://raw.githubusercontent.com/pingledingle-tech/PinglyMotion/main/examples/simscan/simscan_ui.lsl>
- The parcels: <https://raw.githubusercontent.com/pingledingle-tech/PinglyMotion/main/examples/simscan/simscan_land.lsl>
- The export: <https://raw.githubusercontent.com/pingledingle-tech/PinglyMotion/main/examples/simscan/simscan_export.lsl>
- The people pages: <https://raw.githubusercontent.com/pingledingle-tech/PinglyMotion/main/examples/simscan/simscan_people.lsl>

1. **Make the box.** Right-click the ground, choose **Build**, click the ground once more.
   *You see:* a wooden box on the ground and the build window.
2. **Name and size.** Tab **General**: Name `Pingle Sim Analyzer`. Tab **Object**: Size `0.1`, `0.1`, `0.1`.
   *You see:* a small box.
3. **The scanner.** Tab **Content**: **New Script**, double-click it, delete everything (Ctrl+A, Delete), paste the
   scanner (Ctrl+V), **Save**, close. Right-click the script, **Rename**: `simscan_core`.
   *You see:* "Compile successful, saving..." and "Save complete".
4. **The parcels, the export and the people pages.** The same with the parcels script, renamed `simscan_land`, the
   export script, renamed `simscan_export`, and the people pages, renamed `simscan_people`.
   *You see:* "Save complete" for each; nothing in chat yet.
5. **The menu.** The same with the menu script, renamed `simscan_ui`.
   *You see:* in local chat "Pingle Sim Analyzer 1.2 klar..." (press **Norsk/English** in the menu for English)
   and text over the box. In **Content** there are now five scripts.
6. **Ready to give away.** Tab **General**, **Next owner can**: tick **Modify**, **Copy** and **Transfer**.
7. **Wear it.** Close the build window, right-click the box, **Take**. In Inventory (Objects) right-click
   `Pingle Sim Analyzer`, **Attach To HUD** > **Center**.
   *You see:* a small box in the middle of your screen with its text.
8. **Try it.** Click the HUD and press **Start**.
   *You see:* the menu "[1/17] OVERSIKT"; after half a minute the count of objects goes up.
9. **Give it away.** Right-click it in Inventory, **Share**, or drop it on someone's profile.
