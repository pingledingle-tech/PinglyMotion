-- nil given to pairs, ipairs or a loop: lines 3, 5, 6 and 8 fail when the script runs; the rest is fine
local nothing
for k, v in pairs(nothing) do ll.OwnerSay(k) end
local also = nil
for i, v in ipairs(also) do ll.OwnerSay(tostring(i)) end
for k, v in pairs(nil) do ll.OwnerSay(k) end
local rows = nil
for i, v in rows do ll.OwnerSay(tostring(i)) end
local filled = nil
filled = {1, 2}
for i, v in ipairs(filled) do ll.OwnerSay(tostring(i)) end
local made = {}
for k, v in pairs(made) do ll.OwnerSay(k) end
local function show(a, b, c) ll.OwnerSay(tostring(a)) end
show(1, 2)
