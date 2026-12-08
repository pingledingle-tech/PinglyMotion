-- an SLua script in a child prim that answers a link message sent by an LSL script in the root as it starts
LLEvents:on("link_message", function(sender, num, str, id)
    if str ~= "ping" then return end
    ll.OwnerSay("got " .. num .. " " .. str)
    ll.MessageLinked(LINK_ROOT, num + 1, "pong", NULL_KEY)
end)
LLEvents:on("on_rez", function(param)
    ll.OwnerSay("rezzed with " .. param)
end)
