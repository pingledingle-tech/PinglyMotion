// SL measure pong (tools/slmeasure/README.md): answers every ping of slm_logger.lsl, so the logger can count
// link messages that were lost, for example during a region crossing. Put it in another prim of the same
// object if you can (then the message crosses the link), or next to the logger.
// Licensed under the GNU General Public License version 2 or later.

integer PING = -73930;
integer PONG = -73931;

default
{
    link_message(integer sender, integer num, string str, key id)
    {
        if (num == PING) llMessageLinked(sender, PONG, str, "");
    }
}

// pinglyscript-ignore: script-economy (the pong must be its own script: it answers while the logger is busy)
