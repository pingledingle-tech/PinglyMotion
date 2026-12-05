local on = TRUE
ll.SetTimerEvent(1)
ll.OwnerSay("a", "b")
ll.NoSuchThing()
LLEvents:on("state_entry", function() end)
LLEvents:on("tuch_start", function() end)
llcompat.SetTimerEvent(1)
ll.Say(0, string.format("%d", 1))
