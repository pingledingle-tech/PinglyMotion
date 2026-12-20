-- an untyped parameter that a call leaves out is no fault (Luau gives it nil): no warning on line 4;
-- a typed parameter left out is (line 6)
local function show(a, b, c) ll.OwnerSay(tostring(a)) end
show(1, 2)
local function typed(a: number, b: number, c: number) return a end
typed(1, 2)
