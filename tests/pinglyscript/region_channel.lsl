// Example for the region options channel and land (18 Dec 2026, docs/SCRIPT_LAB.md "The region"): a script that only
// uses SLua features where the region runs the Luau channel, and says how many avatars fit.
// Licensed under the GNU General Public License version 2 or later.

default
{
    state_entry()
    {
        string channel = llGetEnv("sim_channel");
        llOwnerSay(channel + " " + llGetEnv("sim_version"));
        if (channel == "Luau") llOwnerSay("SLua runs here");
        llOwnerSay(llGetEnv("region_product_name") + ", " + llGetEnv("agent_limit") + " avatars, "
            + llGetEnv("region_max_prims") + " prims, estate " + llGetEnv("estate_name"));
    }
}
