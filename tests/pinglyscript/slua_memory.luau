-- grows a table until the script runs out of memory
local t = {}
for i = 1, 200000 do
    t[i] = "entry number " .. i
end
ll.OwnerSay("never")
