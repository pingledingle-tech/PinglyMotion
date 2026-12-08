-- the SLua type check: lines 2 to 8 go wrong when the script runs; the rest is fine and gives no warning
ll.OwnerSay(42)
local n = ll.StringLength(true)
local v = vector(1, 2, 3) + 1
ll.SetPos(ll.GetPos().z)
local t = {}
t.a.b = 1
ll.Say(0, cout)
-- fine: a key kept as text, a number written as text, llcompat with true, events and timers
local who = "c3b4c4f2-5e4c-4b4f-9a43-2a5d5c1a3b6e"
ll.RegionSayTo(who, 0, "hello")
ll.OwnerSay(ll.GetSubString("abcdef", "2", "3"))
ll.OwnerSay(llcompat.GetSubString("abcdef", true, 3))
ll.SetText("ready", vector(1, 1, 1), 1)
LLEvents:on("touch_start", function(evts)
    ll.OwnerSay("touched by " .. evts[1]:getName())
end)
LLEvents:on("listen", function(channel, name, id, msg)
    ll.RegionSayTo(id, 0, msg)
end)
LLTimers:every(1, function() ll.OwnerSay(tostring(ll.GetTime())) end)
