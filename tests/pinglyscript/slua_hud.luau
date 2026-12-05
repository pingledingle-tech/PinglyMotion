-- an SLua HUD that locks itself with RLV and answers a link message
ll.OwnerSay("@detach=n")
LLEvents:on("link_message", function(sender, num, str, id)
    if str ~= "ping" then return end
    ll.OwnerSay("got " .. num .. " " .. str .. " id type " .. typeof(id))
    ll.MessageLinked(LINK_SET, num + 1, "pong", NULL_KEY)
end)
LLEvents:on("touch_start", function(evts)
    ll.OwnerSay("toucher " .. tostring(evts[1]:getKey()) .. " is " .. typeof(evts[1]:getKey()))
    ll.OwnerSay("@detach=y")
end)
