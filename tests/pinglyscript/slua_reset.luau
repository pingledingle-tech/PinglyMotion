ll.OwnerSay("boot " .. (ll.LinksetDataRead("n")))
ll.LinksetDataWrite("n", tostring((tonumber(ll.LinksetDataRead("n")) or 0) + 1))
if tonumber(ll.LinksetDataRead("n")) < 3 then ll.ResetScript() end
ll.OwnerSay("done " .. ll.LinksetDataRead("n"))
