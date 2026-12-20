-- a small SLua script: says hello, counts touches, listens on channel 7
local count = 0
ll.OwnerSay("Ready")
local handle = ll.Listen(7, "", ll.GetOwner(), "")

LLEvents:on("touch_start", function(evts)
    for _, e in evts do
        count += 1
        ll.Say(0, "Touched by " .. e:getName() .. " (" .. count .. ")")
    end
end)

LLEvents:on("listen", function(channel, name, id, message)
    if message == "menu" then
        ll.Dialog(id, "Pick one", {"Lock", "Unlock"}, 7)
    elseif message == "find" then
        ll.OwnerSay("found at " .. tostring(ll.SubStringIndex("hello world", "world")))
        ll.OwnerSay("missing is " .. tostring(ll.SubStringIndex("hello", "zzz")))
        ll.OwnerSay("sub " .. ll.GetSubString("hello", 1, 3))
    end
end)

LLTimers:every(2, function()
    ll.OwnerSay("tick " .. ll.GetTime())
end)
