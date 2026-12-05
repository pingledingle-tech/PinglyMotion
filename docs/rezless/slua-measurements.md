# SLua measurements (taken from rezless, not run by PinglyMotion)

> **Measured by the rezless project on Aditi, not by us, and used with thanks.** The probe answers below come from the rezless project
> (<https://github.com/i-doll/rezless>, MIT licence, Copyright (c) 2026 Five, commit 710d56e, folder `slua-grid`).
> The project says it ran them on the Second Life beta grid (Aditi, region SLua Tideland, 2026-11-13). We have not
> checked them in Second Life. Since WP-20 the sandbox runs SLua: 81 of these probes (C346 to C368, C392 to C405, C550 to C569,
> B101, B102, B111 and B112) are asked again in `tests/pinglyscript/slua_measured.luau` and must give the same answers; the others are not compared yet.
>
> Each row is one probe: the id, what was asked (the SLua expression, shortened by rezless), and what Second Life
> answered: `type:value` for a result, `!!` and the text for an error. A key in a probe was replaced by `<test-key>`.
> The probe scripts are in rezless's repository; the ids are the line ids of its answer files.

## globals (106 rows)

Which names and types exist in the SLua global environment (types, keys of tables).

| id | asked | Second Life answered (per rezless) |
| --- | --- | --- |
| A1 | `integer` | type=nil typeof=nil |
| A2 | `uuid` | type=table typeof=table keys=create |
| A3 | `touuid` | type=function typeof=function |
| A4 | `vector` | type=table typeof=table keys=abs,angle,ceil,clamp,create,cross,dot,floor,lerp,magnitude,max,min,normalize,one,sign,zero |
| A5 | `tovector` | type=function typeof=function |
| A6 | `quaternion` | type=table typeof=table keys=conjugate,create,dot,identity,magnitude,normalize,slerp,tofwd,toleft,toup |
| A7 | `rotation` | type=table typeof=table keys=conjugate,create,dot,identity,magnitude,normalize,slerp,tofwd,toleft,toup |
| A8 | `toquaternion` | type=function typeof=function |
| A9 | `torotation` | type=function typeof=function |
| A10 | `bit32` | type=table typeof=table keys=arshift,band,bnot,bor,btest,bxor,byteswap,countlz,countrz,extract,lrotate,lshift,replace,rrotate,rshift,s32,smul |
| A11 | `ll` | type=nil typeof=nil |
| A12 | `ll` | type=table typeof=table |
| A13 | `llcompat` | type=table typeof=table |
| A14 | `lljson` | type=table typeof=table keys=array_mt,decode,empty_array,empty_object,encode,null,object_mt,remove,sldecode,slencode |
| A15 | `llbase64` | type=table typeof=table keys=decode,encode |
| A16 | `LLEvents` | type=userdata typeof=LLEvents str=LLEvents: 0x0000000016697520 |
| A17 | `LLTimers` | type=userdata typeof=LLTimers str=LLTimers{timers=0} |
| A18 | `buffer` | type=table typeof=table keys=copy,create,fill,fromstring,len,readbits,readf32,readf64,readi16,readi32,readi8,readstring,readu16,readu32,readu8,tostring,writebits,writef32,writef64,writei16,writei32,writei8,writestring,writeu16,writeu32,writeu8 |
| A19 | `utf8` | type=table typeof=table keys=char,charpattern,codepoint,codes,len,offset |
| A20 | `os` | type=table typeof=table keys=clock,date,difftime,time |
| A21 | `debug` | type=table typeof=table keys=info,traceback |
| A22 | `math` | type=table typeof=table keys=abs,acos,asin,atan,atan2,ceil,clamp,cos,cosh,deg,exp,floor,fmod,frexp,huge,isfinite,isinf,isnan,ldexp,lerp,log,log10,map,max,min,modf,noise,pi,pow,rad,random,randomseed,round,sign,sin,sinh,sqrt,tan,tanh |
| A23 | `string` | type=table typeof=table keys=byte,char,find,format,gmatch,gsub,len,lower,match,pack,packsize,rep,reverse,split,sub,unpack,upper |
| A24 | `table` | type=table typeof=table keys=append,clear,clone,concat,create,extend,find,foreach,foreachi,freeze,getn,insert,isfrozen,maxn,move,pack,remove,shrink,sort,unpack |
| A25 | `coroutine` | type=table typeof=table keys=close,create,isyieldable,resume,running,status,wrap,yield |
| A26 | `_VERSION` | type=string typeof=string str=Luau |
| A27 | `require` | type=nil typeof=nil |
| A28 | `loadstring` | type=nil typeof=nil |
| A29 | `getfenv` | type=nil typeof=nil |
| A30 | `setfenv` | type=nil typeof=nil |
| A31 | `newproxy` | type=function typeof=function |
| A32 | `gcinfo` | type=function typeof=function |
| A33 | `collectgarbage` | type=nil typeof=nil |
| A34 | `dangerouslyexecuterequiredmodule` | type=function typeof=function |
| A35 | `print` | type=function typeof=function |
| A36 | `callable` | type=nil typeof=nil |
| A37 | `lsl` | type=nil typeof=nil |
| A38 | `class` | type=nil typeof=nil |
| A39 | `int64` | type=nil typeof=nil |
| A40 | `_G` | type=nil typeof=nil |
| A41 | `_G` | type=table |
| A42 | `script` | type=nil typeof=nil |
| A43 | `state` | type=nil typeof=nil |
| A44 | `select` | type=function typeof=function |
| A45 | `unpack` | type=function typeof=function |
| A46 | `rawlen` | type=function typeof=function |
| A47 | `TYPE_INTEGER` | type=number typeof=number str=1 |
| A48 | `TRUE` | type=nil typeof=nil |
| A49 | `NULL_KEY` | type=userdata typeof=uuid str=00000000-0000-0000-0000-000000000000 |
| A50 | `ZERO_VECTOR` | type=vector typeof=vector str=<0, 0, 0> |
| A51 | `ZERO_ROTATION` | type=userdata typeof=quaternion str=<0, 0, 0, 1> |
| A52 | `PI` | type=number typeof=number str=3.1415927410125732 |
| A53 | `EOF` | type=string typeof=string str= |
| A54 | `lljson.null` | type=userdata typeof=lljson_constant str=lljson_constant: 0x0000000000000003 |
| A55 | `lljson.empty_array` | type=table typeof=table keys= |
| A56 | `lljson.array_mt` | type=table typeof=table keys=__jsonhint |
| A57 | `lljson.object_mt` | type=table typeof=table keys=__jsonhint |
| A58 | `lljson.remove` | type=userdata typeof=lljson_constant str=lljson_constant: 0x0000000000000006 |
| A59 | `getmetatable(LLEvents)` | string:table table: 0x0000000017f19820 |
| A60 | `LLEvents members` | string:on=function off=function once=function listeners=nil eventNames=function handlers=function emit=nil _handleEvent=nil |
| A61 | `LLTimers members` | string:on=nil off=function once=function every=function _tick=nil |
| A62 | `getmetatable(vector(1,2,3))` | string:table table: 0x0000000017f19ca8 |
| A63 | `getmetatable(uuid)` | string:table table: 0x0000000017f19b18 |
| A64 | `GetEnv("simulator_version")` | string: |
| A65 | `GetEnv("sim_version")` | string:2026-11-10.42914476267 |
| A66 | `GetEnv("sim_channel")` | string:Luau |
| A67 | `GetEnv("region_product_name")` | string:Estate / Full Region |
| A68 | `GetEnv("slua_version")` | string: |
| A69 | `GetEnv("luau_version")` | string: |
| A70 | `GetEnv("script_engine")` | string: |
| A71 | `GetEnv("lua_version")` | string: |
| A73 | `ll count` | number:525 |
| A74 | `llcompat count` | number:529 |
| A75 | `ll names missing/extra probe` | string:GetListEntryType=function/function List2Bool=nil/nil IsFriend=function/function GetUsedMemory=function/function SetTimerEvent=nil/function ResetTime=nil/function GetAndResetTime=nil/function ResetScript=function/function Sleep=function/function GetTime=function/function Log10=function/function Tan=function/function Acos=function/function Asin=function/function DetectedTouchFace=function/function GenerateKey=function/functio |
| A76 | `integer(5)` | !! lua_script:133: attempt to call a nil value |
| A77 | `integer.create(7)` | !! lua_script:134: attempt to index nil with 'create' |
| A78 | `tostring(print)` | string:function: 0x0000000015fa0d50 |
| A79 | `tostring(ll.Abs)` | string:function: 0x000000001601e690 |
| A80 | `tostring(ll.OwnerSay)` | string:function: 0x0000000015faf970 |
| A81 | `debug.info(ll.Abs,'sn')` | string:[C] Abs |
| A82 | `debug.info(ll.Say,'sn')` | string:[C] Say |
| A83 | `math.lerp` | number:5 |
| A84 | `vector.lerp` | vector:<1, 1, 1> |
| A85 | `buffer.readbits` | string:function |
| A86 | `math.isnan` | string:functionfunctionfunction |
| A87 | `string.format %*` | string:1.5 |
| A88 | `table.find` | number:2 |
| A89 | `1//2` | number:3 |
| A90 | `typeof(vector(1,2,3))` | string:vector vector |
| A91 | `typeof(quaternion)` | string:quaternion userdata |
| A92 | `typeof(uuid)` | string:uuid userdata |
| A93 | `typeof(buffer)` | string:buffer buffer |
| A94 | `ll.GetUsedMemory/Free` | string:16541 114531 131072 |
| A95 | `llprim` | type=table typeof=table keys=ParamsSetter |
| A96 | `llruleset` | type=nil typeof=nil |
| A97 | `llprim members` | string:ParamsSetter=table ParamSetter=nil ParamsGetter=nil ParamGetter=nil |
| A98 | `getmetatable(llprim)` | string:nil |
| A99 | `typeof(LLEvents.on)` | string:function: 0x0000000015fa01d0 |
| A100 | `vector meta __call` | string:<1, 2, 3> <1, 2, 3> <1, 2, 3, 4> 1.5 0.1 <0.1, 10000000000, -0> |
| A101 | `string.split` | number:3 |
| A102 | `tostring(-0.0), 1e15, 2^53, 1e100, nan, inf` | string:-0 1000000000000000 9007199254740992 1e+100 nan inf |
| A103 | `error object` | string:table |
| A104 | `error string level` | string:lua_script:161: boom |
| A105 | `error no pcall position` | string:lua_script:162: attempt to index nil with 'y' |
| A106 | `xpcall traceback` | string:lua_script:163: boom |
| A107 | `DONE` |  |

## integers (189 rows)

How the SLua integer type behaves (comparison, arithmetic, conversion, JSON).

| id | asked | Second Life answered (per rezless) |
| --- | --- | --- |
| B1 | `I` | typeof=integer type=userdata str=2 |
| B2 | `I == 2` | boolean:false |
| B3 | `I == TYPE_FLOAT` | boolean:false |
| B4 | `I == J` | boolean:true |
| B5 | `I == S3` | boolean:false |
| B6 | `rawequal(I,J)` | boolean:true |
| B7 | `I ~= 2` | boolean:true |
| B8 | `I + 1` | number:3 |
| B9 | `1 + I` | number:3 |
| B10 | `I + I` | integer:4 |
| B11 | `I - 1` | number:1 |
| B12 | `I * 3` | number:6 |
| B13 | `I / 4` | number:0.5 |
| B14 | `S3 / I` | number:1.5 |
| B15 | `I // 4` | number:0 |
| B16 | `I % 2` | number:0 |
| B17 | `I ^ 2` | number:4 |
| B18 | `-I` | integer:-2 |
| B19 | `I < 3` | !! lua_script:58: attempt to compare integer < number |
| B20 | `I < S3` | boolean:true |
| B21 | `I <= J` | boolean:true |
| B22 | `I .. ''` | !! lua_script:61: attempt to concatenate integer with string |
| B23 | `#I` | !! lua_script:62: attempt to get length of a integer value |
| B24 | `I.x` | !! lua_script:63: attempt to index integer with 'x' |
| B25 | `I()` | !! lua_script:64: attempt to call a integer value |
| B26 | `tonumber(I)` | number:2 |
| B27 | `tostring(I)` | string:2 |
| B28 | `math.floor(I)` | number:2 |
| B29 | `math.abs(I)` | number:2 |
| B30 | `math.max(I,1)` | number:2 |
| B31 | `string.format('%d',I)` | string:2 |
| B32 | `string.format('%s',I)` | !! lua_script:71: invalid argument #2 to 'format' (string expected, got integer) |
| B33 | `string.rep('a',I)` | string:aa |
| B34 | `bit32.band(I,3)` | number:2 |
| B35 | `typeof(bit32.band(3,1))` | string:number |
| B36 | `getmetatable(I)` | string:nil nil |
| B37 | `tbl[I]` | string:a a nil |
| B38 | `({10,20,30})[I]` | nil:nil |
| B39 | `if I then` | string:truthy |
| B40 | `zero truthy` | string:integer 0 falsy false |
| B41 | `lljson.encode(I)` | string:2 |
| B42 | `lljson.encode({I})` | string:[2] |
| B43 | `List2CSV({I})` | string:2 |
| B44 | `List2Json({I})` | string:[2] |
| B45 | `DumpList2String({I},',')` | string:2 |
| B46 | `List2String({I},1)` | string:2 |
| B47 | `List2Integer({I},1)` | number:2 |
| B48 | `List2Float({I},1)` | number:2 |
| B49 | `GetListEntryType({I},1)` | integer:1 |
| B50 | `typeof(List2List({I},1,1)[1])` | string:{integer:2} |
| B51 | `ListSort({S3,I,1.5},1,true)` | string:{number:2 \| number:3 \| number:1.5} |
| B52 | `ListFindList({I},{2})` | nil:nil |
| B53 | `ListFindList({2},{I})` | nil:nil |
| B54 | `ListFindList({I},{J})` | number:1 |
| B55 | `ListStatistics(SUM,{I,I})` | number:4 |
| B56 | `GetListLength({I})` | number:1 |
| B57 | `ListInsertList({I},{I},1)` | string:{integer:2 \| integer:2} |
| B58 | `OwnerSay(I)` | !! invalid argument #1 to 'OwnerSay' (string expected, got integer) |
| B59 | `StringLength(I)` | !! invalid argument #1 to 'StringLength' (string expected, got integer) |
| B60 | `ToUpper(I)` | !! invalid argument #1 to 'ToUpper' (string expected, got integer) |
| B61 | `Say(I,'x')` | (nothing) |
| B62 | `Abs(I)` | number:2 |
| B63 | `Fabs(I)` | number:2 |
| B64 | `Pow(I,I)` | number:4 |
| B65 | `Floor(I)` | number:2 |
| B66 | `Sin(I)` | number:0.9092974066734314 |
| B67 | `IntegerToBase64(I)` | string:AAAAAg== |
| B68 | `GetSubString('abcdef',I,S3)` | string:bc |
| B69 | `llcompat.GetSubString('abcdef',I,S3)` | string:cd |
| B70 | `SetAlpha(I,0)` | (nothing) |
| B71 | `GetAlpha(I)` | number:1 |
| B72 | `Key2Name(I)` | !! invalid argument #1 to 'Key2Name' (uuid expected, got integer) |
| B73 | `VecMag(I)` | !! invalid argument #1 to 'VecMag' (vector expected, got integer) |
| B74 | `vector(I,I,I)` | vector:<2, 2, 2> |
| B75 | `V * I` | vector:<2, 4, 6> |
| B76 | `I * V` | vector:<2, 4, 6> |
| B77 | `tovector/touuid(I)` | string:nil |
| B78 | `SetPrimitiveParams({PRIM_GLOW,ALL_SIDES,I})` | string:{number:0} |
| B79 | `SetPrimitiveParams({PRIM_GLOW,ALL_SIDES,0})` | string:{number:0} |
| B80 | `MessageLinked num I` | (nothing) |
| B81 | `table.concat({I})` | !! lua_script:120: invalid value (integer) at index 1 in table for 'concat' |
| B82 | `select('#', I)` | number:1 |
| B83 | `string.char(I+63?)` | string: |
| B84 | `for i=1,I` | number:2 |
| B85 | `T ll.GetListEntryType({1})` | integer:2 |
| B86 | `T ll.GetListEntryType({1.5})` | integer:2 |
| B87 | `T ll.GetListEntryType({'s'})` | integer:3 |
| B88 | `T ll.GetListEntryType({U})` | integer:4 |
| B89 | `T ll.GetListEntryType({V})` | integer:5 |
| B90 | `T ll.GetListEntryType({Q})` | integer:6 |
| B91 | `T ll.GetListEntryType({true})` | integer:8 |
| B92 | `T ll.GetListEntryType({I})` | integer:1 |
| B93 | `T ll.GetListEntryType({{}})` | integer:7 |
| B94 | `T ll.GetListEntryType({print})` | integer:8 |
| B95 | `T ll.GetListEntryType({1},5)` | integer:0 |
| B96 | `T ll.GetListEntryType({1},-1)` | integer:2 |
| B97 | `T ll.GetListEntryType({1},0)` | !! passed 0 when a 1-based index was expected |
| B98 | `T ll.GetListLength({1,2})` | number:2 |
| B99 | `T ll.List2Integer({1})` | number:1 |
| B100 | `T ll.List2Float({1})` | number:1 |
| B101 | `T ll.ListFindList({1},{1})` | number:1 |
| B102 | `T ll.ListFindList({1},{2})` | nil:nil |
| B103 | `T ll.Abs(-1)` | number:1 |
| B104 | `T ll.Fabs(-1)` | number:1 |
| B105 | `T ll.Floor(1.5)` | number:1 |
| B106 | `T ll.Ceil(1.5)` | number:2 |
| B107 | `T ll.Round(1.5)` | number:2 |
| B108 | `T ll.Pow(2,2)` | number:4 |
| B109 | `T ll.Sqrt(4)` | number:2 |
| B110 | `T ll.Log(1)` | number:0 |
| B111 | `T ll.StringLength('abc')` | number:3 |
| B112 | `T ll.SubStringIndex('abc','b')` | number:2 |
| B113 | `T ll.GetUnixTime()` | number:1794602701 |
| B114 | `T ll.GetNumberOfSides()` | number:6 |
| B115 | `T ll.GetUsedMemory()` | number:20936 |
| B116 | `T ll.GetFreeMemory()` | number:110094 |
| B117 | `T ll.DetectedTouchFace(1)` | number:0 |
| B118 | `T ll.Base64ToInteger('AAAAAQ==')` | number:1 |
| B119 | `T ll.Ord('a')` | number:97 |
| B120 | `T ll.ModPow(2,3,5)` | number:3 |
| B121 | `T ll.GetStatus(STATUS_PHANTOM)` | boolean:false |
| B122 | `T ll.GetTime()` | boolean:true |
| B123 | `T ll.Listen` | number:1 |
| B124 | `T ll.GetObjectDetails OBJECT_PRIM_COUNT` | string:{number:1} |
| B125 | `T ll.GetPrimitiveParams PRIM_MATERIAL` | string:{number:3} |
| B126 | `T ll.List2List({1,2},..)` | string:{number:1} |
| B127 | `T ll.CSV2List('1,2')` | string:{string:1 \| string:2} |
| B128 | `T ll.ParseString2List` | string:{string:1 \| string:2} |
| B129 | `T ll.Json2List('[1,2.5]')` | string:{number:1 \| number:2.5} |
| B130 | `T llcompat.GetListEntryType({1})` | integer:2 |
| B131 | `T llcompat.GetListEntryType({1.5})` | integer:2 |
| B132 | `T llcompat.GetListEntryType({'s'})` | integer:3 |
| B133 | `T llcompat.GetListEntryType({U})` | integer:4 |
| B134 | `T llcompat.GetListEntryType({V})` | integer:5 |
| B135 | `T llcompat.GetListEntryType({Q})` | integer:6 |
| B136 | `T llcompat.GetListEntryType({true})` | integer:8 |
| B137 | `T llcompat.GetListEntryType({I})` | integer:1 |
| B138 | `T llcompat.GetListEntryType({{}})` | integer:7 |
| B139 | `T llcompat.GetListEntryType({print})` | integer:8 |
| B140 | `T llcompat.GetListEntryType({1},5)` | integer:0 |
| B141 | `T llcompat.GetListEntryType({1},-1)` | integer:2 |
| B142 | `T llcompat.GetListEntryType({1},0)` | integer:2 |
| B143 | `T llcompat.GetListLength({1,2})` | number:2 |
| B144 | `T llcompat.List2Integer({1})` | number:1 |
| B145 | `T llcompat.List2Float({1})` | number:1 |
| B146 | `T llcompat.ListFindList({1},{1})` | number:0 |
| B147 | `T llcompat.ListFindList({1},{2})` | number:-1 |
| B148 | `T llcompat.Abs(-1)` | number:1 |
| B149 | `T llcompat.Fabs(-1)` | number:1 |
| B150 | `T llcompat.Floor(1.5)` | number:1 |
| B151 | `T llcompat.Ceil(1.5)` | number:2 |
| B152 | `T llcompat.Round(1.5)` | number:2 |
| B153 | `T llcompat.Pow(2,2)` | number:4 |
| B154 | `T llcompat.Sqrt(4)` | number:2 |
| B155 | `T llcompat.Log(1)` | number:0 |
| B156 | `T llcompat.StringLength('abc')` | number:3 |
| B157 | `T llcompat.SubStringIndex('abc','b')` | number:1 |
| B158 | `T llcompat.GetUnixTime()` | number:1794602703 |
| B159 | `T llcompat.GetNumberOfSides()` | number:6 |
| B160 | `T llcompat.GetUsedMemory()` | number:21190 |
| B161 | `T llcompat.GetFreeMemory()` | number:109834 |
| B162 | `T llcompat.DetectedTouchFace(0)` | number:0 |
| B163 | `T llcompat.Base64ToInteger('AAAAAQ==')` | number:1 |
| B164 | `T llcompat.Ord('a')` | number:97 |
| B165 | `T llcompat.ModPow(2,3,5)` | number:3 |
| B166 | `T llcompat.GetStatus(STATUS_PHANTOM)` | number:0 |
| B167 | `T llcompat.GetTime()` | boolean:true |
| B168 | `T llcompat.Listen` | number:1 |
| B169 | `T llcompat.GetObjectDetails OBJECT_PRIM_COUNT` | string:{number:1} |
| B170 | `T llcompat.GetPrimitiveParams PRIM_MATERIAL` | string:{number:3} |
| B171 | `T llcompat.List2List({1,2},..)` | string:{number:1} |
| B172 | `T llcompat.CSV2List('1,2')` | string:{string:1 \| string:2} |
| B173 | `T llcompat.ParseString2List` | string:{string:1 \| string:2} |
| B174 | `T llcompat.Json2List('[1,2.5]')` | string:{number:1 \| number:2.5} |
| B175 | `T bit32.bor(1,2)` | number:3 |
| B176 | `T bit32.lshift(1,31)` | number:2147483648 |
| B177 | `T bit32.bnot(0)` | number:4294967295 |
| B178 | `T bit32.arshift(-1,1)` | number:4294967295 |
| B179 | `T bit32.s32` | number:-1 |
| B180 | `T bit32.smul` | number:0 |
| B181 | `T TYPE_INTEGER` | number:1 |
| B182 | `T #'abc'` | number:3 |
| B183 | `T lljson.decode('1')` | number:1 |
| B184 | `T lljson.decode('[1,2.5]')` | string:{number:1 \| number:2.5} |
| B185 | `T lljson.sldecode` | string:{number:1 \| vector:<1, 2, 3>} |
| B186 | `T lljson.slencode(I)` | string:[2,1,1.5,"!v<1,2,3>","!u<test-key>"] |
| B187 | `T os.time()` | boolean:true |
| B188 | `T utf8.len` | number:3 |
| B189 | `DONE` |  |

## integer-arithmetic (37 rows)

Integer and float arithmetic in SLua, and which names only the compatibility library has.

| id | asked | Second Life answered (per rezless) |
| --- | --- | --- |
| E1 | `llcompat-only names` | string:GetAndResetTime,ResetTime,SetMemoryLimit,SetTimerEvent |
| E2 | `ll-only names` | string: |
| E3 | `I + 1 / I * 3 / I / 4 / I - 1 / I % 2 / I ^ 2 / I // 4` | string:{number:3 \| number:6 \| number:0.5 \| number:1 \| number:0 \| number:4 \| number:0 \| number:3 \| number:3.5} |
| E4 | `I + K, I - K, I * K, I / K, I % K, K // I, -I` | string:{integer:5 \| integer:-1 \| integer:6 \| number:0.6666666666666666 \| integer:2 \| integer:1 \| integer:-2} |
| E5 | `I == I2, I == K, K == compat TYPE_STRING int` | string:{boolean:true \| boolean:false \| boolean:false \| boolean:true \| boolean:true \| boolean:true} |
| E6 | `I < K` | boolean:true |
| E7 | `I <= I` | boolean:true |
| E8 | `math.max(I,K)` | number:3 |
| E9 | `typeof TYPE consts in llcompat?` | string:number nil number number number number number number |
| E10 | `big ints` | string:integer 0 0 0 -2 |
| E11 | `int division` | string:{number:inf} |
| E12 | `int mod zero` | !! lua_script:50: Math error: division or modulus by 0 |
| E13 | `K / I (3/2)` | string:{number:1.5 \| number:-1.5 \| integer:1 \| integer:-1} |
| E14 | `lljson.encode/slencode {I}` | string:[2] [2] 2 |
| E15 | `string.format('%d %f %s')` | string:2 2.000000 2 |
| E16 | `tostring(-I), tonumber(-I)` | string:-2 -2 number |
| E17 | `I as key vs K` | string:2 i |
| E18 | `ll.Say(I..) integer param` | string:b b 2 number number AAAAAg== |
| E19 | `List2CSV / List2Json / DumpList2String ints` | string:2, 3, 1, 1.500000 / [2,1] / 2,1.000000,3 |
| E20 | `List2Integer/Float/String({I})` | string:{number:2 \| number:2 \| string:2 \| uuid:00000000-0000-0000-0000-000000000000 \| vector:<0, 0, 0>} |
| E21 | `ListSort({K,I,1.5,1},1,true)` | string:{number:2 \| number:3 \| number:1 \| number:1.5} |
| E22 | `ListFindList({I},{I})` | number:1 |
| E23 | `ListFindList({1,I},{I})` | number:2 |
| E24 | `ListStatistics(MAX,{I,K})` | number:3 |
| E25 | `SetPrimitiveParams glow via integer K? PRIM_FULLBRIGHT I` | string:{boolean:false} |
| E26 | `math.nan/tau/e` | string:nil nil nil nil nil |
| E27 | `buffer.readinteger` | string:nil nil |
| E28 | `bit32 on I` | string:{number:2 \| integer:3 \| number:4} |
| E29 | `vector(I,1,1)` | vector:<2, 1, 1> |
| E30 | `uuid/tostring concat` | string:x2 |
| E31 | `I and 1 / not I` | string:{number:1 \| boolean:false \| boolean:true} |
| E32 | `for i=I,K` | number:2 |
| E33 | `string.rep('a',I) / string.sub('abc',I)` | string:aa bc |
| E34 | `select(I,...)` | string:b |
| E35 | `ipairs idx` | number:20 |
| E36 | `rawequal / rawget` | string:{boolean:true \| number:1} |
| E37 | `DONE` |  |

## lists (347 rows)

What list functions do with SLua tables, booleans and mixed values.

| id | asked | Second Life answered (per rezless) |
| --- | --- | --- |
| D1 | `DumpList2String({true},',') ->` | !! lua_script:63: non-LSL value in list |
| D2 | `DumpList2String({false},',') ->` | !! lua_script:63: non-LSL value in list |
| D3 | `DumpList2String({1},',')` | string:1.000000 |
| D4 | `DumpList2String({1.5},',')` | string:1.500000 |
| D5 | `DumpList2String({-0},',')` | string:0.000000 |
| D6 | `DumpList2String({-1.9},',')` | string:-1.900000 |
| D7 | `DumpList2String({16777217},',')` | string:16777220.000000 |
| D8 | `DumpList2String({2147483648},',')` | string:2147484000.000000 |
| D9 | `DumpList2String({10000000000},',')` | string:10000000000.000000 |
| D10 | `DumpList2String({0.1},',')` | string:0.100000 |
| D11 | `DumpList2String({inf},',')` | string:Infinity |
| D12 | `DumpList2String({nan},',')` | string:NaN |
| D13 | `DumpList2String({"s"},',')` | string:s |
| D14 | `DumpList2String({"1.5"},',')` | string:1.5 |
| D15 | `DumpList2String({"0x10"},',')` | string:0x10 |
| D16 | `DumpList2String({" 7x"},',')` | string: 7x |
| D17 | `DumpList2String({""},',')` | string: |
| D18 | `DumpList2String({U},',')` | string:<test-key> |
| D19 | `DumpList2String({"<test-key>"},',')` | string:<test-key> |
| D20 | `DumpList2String({"<1,2,3>"},',')` | string:<1,2,3> |
| D21 | `DumpList2String({"<0,0,0,1>"},',')` | string:<0,0,0,1> |
| D22 | `DumpList2String({V},',')` | string:<1.000000, 2.000000, 3.000000> |
| D23 | `DumpList2String({Q},',')` | string:<0.000000, 0.000000, 0.000000, 1.000000> |
| D24 | `DumpList2String({{}},',')` | string: |
| D25 | `DumpList2String({print},',') ->` | !! lua_script:63: non-LSL value in list |
| D26 | `DumpList2String({buffer: 0x000000001682bfd0},',') ->` | !! lua_script:63: non-LSL value in list |
| D27 | `DumpList2String({},i)` | string: |
| D28 | `List2String({true},i)` | string: |
| D29 | `List2String({false},i)` | string: |
| D30 | `List2String({1},i)` | string:1.000000 |
| D31 | `List2String({1.5},i)` | string:1.500000 |
| D32 | `List2String({-0},i)` | string:-0.000000 |
| D33 | `List2String({-1.9},i)` | string:-1.900000 |
| D34 | `List2String({16777217},i)` | string:16777220.000000 |
| D35 | `List2String({2147483648},i)` | string:2147484000.000000 |
| D36 | `List2String({10000000000},i)` | string:10000000000.000000 |
| D37 | `List2String({0.1},i)` | string:0.100000 |
| D38 | `List2String({inf},i)` | string:Infinity |
| D39 | `List2String({nan},i)` | string:NaN |
| D40 | `List2String({"s"},i)` | string:s |
| D41 | `List2String({"1.5"},i)` | string:1.5 |
| D42 | `List2String({"0x10"},i)` | string:0x10 |
| D43 | `List2String({" 7x"},i)` | string: 7x |
| D44 | `List2String({""},i)` | string: |
| D45 | `List2String({U},i)` | string:<test-key> |
| D46 | `List2String({"<test-key>"},i)` | string:<test-key> |
| D47 | `List2String({"<1,2,3>"},i)` | string:<1,2,3> |
| D48 | `List2String({"<0,0,0,1>"},i)` | string:<0,0,0,1> |
| D49 | `List2String({V},i)` | string:<1.000000, 2.000000, 3.000000> |
| D50 | `List2String({Q},i)` | string:<0.000000, 0.000000, 0.000000, 1.000000> |
| D51 | `List2String({{}},i)` | string: |
| D52 | `List2String({print},i)` | string: |
| D53 | `List2String({buffer: 0x000000001682bfd0},i)` | string: |
| D54 | `List2String({},i)` | string: |
| D55 | `List2Integer({true},i)` | number:1 |
| D56 | `List2Integer({false},i)` | number:0 |
| D57 | `List2Integer({1},i)` | number:1 |
| D58 | `List2Integer({1.5},i)` | number:1 |
| D59 | `List2Integer({-0},i)` | number:0 |
| D60 | `List2Integer({-1.9},i)` | number:-1 |
| D61 | `List2Integer({16777217},i)` | number:16777217 |
| D62 | `List2Integer({2147483648},i)` | number:-2147483648 |
| D63 | `List2Integer({10000000000},i)` | number:-2147483648 |
| D64 | `List2Integer({0.1},i)` | number:0 |
| D65 | `List2Integer({inf},i)` | number:-2147483648 |
| D66 | `List2Integer({nan},i)` | number:-2147483648 |
| D67 | `List2Integer({"s"},i)` | number:0 |
| D68 | `List2Integer({"1.5"},i)` | number:1 |
| D69 | `List2Integer({"0x10"},i)` | number:16 |
| D70 | `List2Integer({" 7x"},i)` | number:7 |
| D71 | `List2Integer({""},i)` | number:0 |
| D72 | `List2Integer({U},i)` | number:0 |
| D73 | `List2Integer({"<test-key>"},i)` | number:5748 |
| D74 | `List2Integer({"<1,2,3>"},i)` | number:0 |
| D75 | `List2Integer({"<0,0,0,1>"},i)` | number:0 |
| D76 | `List2Integer({V},i)` | number:0 |
| D77 | `List2Integer({Q},i)` | number:0 |
| D78 | `List2Integer({{}},i)` | number:0 |
| D79 | `List2Integer({print},i)` | number:0 |
| D80 | `List2Integer({buffer: 0x000000001682bfd0},i)` | number:0 |
| D81 | `List2Integer({},i)` | number:0 |
| D82 | `List2Float({true},i)` | number:0 |
| D83 | `List2Float({false},i)` | number:0 |
| D84 | `List2Float({1},i)` | number:1 |
| D85 | `List2Float({1.5},i)` | number:1.5 |
| D86 | `List2Float({-0},i)` | number:-0 |
| D87 | `List2Float({-1.9},i)` | number:-1.9 |
| D88 | `List2Float({16777217},i)` | number:16777217 |
| D89 | `List2Float({2147483648},i)` | number:2147483648 |
| D90 | `List2Float({10000000000},i)` | number:10000000000 |
| D91 | `List2Float({0.1},i)` | number:0.1 |
| D92 | `List2Float({inf},i)` | number:inf |
| D93 | `List2Float({nan},i)` | number:nan |
| D94 | `List2Float({"s"},i)` | number:0 |
| D95 | `List2Float({"1.5"},i)` | number:1.5 |
| D96 | `List2Float({"0x10"},i)` | number:16 |
| D97 | `List2Float({" 7x"},i)` | number:7 |
| D98 | `List2Float({""},i)` | number:0 |
| D99 | `List2Float({U},i)` | number:0 |
| D100 | `List2Float({"<test-key>"},i)` | number:5748 |
| D101 | `List2Float({"<1,2,3>"},i)` | number:0 |
| D102 | `List2Float({"<0,0,0,1>"},i)` | number:0 |
| D103 | `List2Float({V},i)` | number:0 |
| D104 | `List2Float({Q},i)` | number:0 |
| D105 | `List2Float({{}},i)` | number:0 |
| D106 | `List2Float({print},i)` | number:0 |
| D107 | `List2Float({buffer: 0x000000001682bfd0},i)` | number:0 |
| D108 | `List2Float({},i)` | number:0 |
| D109 | `List2Key({true},i)` | uuid:00000000-0000-0000-0000-000000000000 |
| D110 | `List2Key({false},i)` | uuid:00000000-0000-0000-0000-000000000000 |
| D111 | `List2Key({1},i)` | uuid:00000000-0000-0000-0000-000000000000 |
| D112 | `List2Key({1.5},i)` | uuid:00000000-0000-0000-0000-000000000000 |
| D113 | `List2Key({-0},i)` | uuid:00000000-0000-0000-0000-000000000000 |
| D114 | `List2Key({-1.9},i)` | uuid:00000000-0000-0000-0000-000000000000 |
| D115 | `List2Key({16777217},i)` | uuid:00000000-0000-0000-0000-000000000000 |
| D116 | `List2Key({2147483648},i)` | uuid:00000000-0000-0000-0000-000000000000 |
| D117 | `List2Key({10000000000},i)` | uuid:00000000-0000-0000-0000-000000000000 |
| D118 | `List2Key({0.1},i)` | uuid:00000000-0000-0000-0000-000000000000 |
| D119 | `List2Key({inf},i)` | uuid:00000000-0000-0000-0000-000000000000 |
| D120 | `List2Key({nan},i)` | uuid:00000000-0000-0000-0000-000000000000 |
| D121 | `List2Key({"s"},i)` | uuid:00000000-0000-0000-0000-000000000000 |
| D122 | `List2Key({"1.5"},i)` | uuid:00000000-0000-0000-0000-000000000000 |
| D123 | `List2Key({"0x10"},i)` | uuid:00000000-0000-0000-0000-000000000000 |
| D124 | `List2Key({" 7x"},i)` | uuid:00000000-0000-0000-0000-000000000000 |
| D125 | `List2Key({""},i)` | uuid:00000000-0000-0000-0000-000000000000 |
| D126 | `List2Key({U},i)` | uuid:<test-key> |
| D127 | `List2Key({"<test-key>"},i)` | uuid:<test-key> |
| D128 | `List2Key({"<1,2,3>"},i)` | uuid:00000000-0000-0000-0000-000000000000 |
| D129 | `List2Key({"<0,0,0,1>"},i)` | uuid:00000000-0000-0000-0000-000000000000 |
| D130 | `List2Key({V},i)` | uuid:00000000-0000-0000-0000-000000000000 |
| D131 | `List2Key({Q},i)` | uuid:00000000-0000-0000-0000-000000000000 |
| D132 | `List2Key({{}},i)` | uuid:00000000-0000-0000-0000-000000000000 |
| D133 | `List2Key({print},i)` | uuid:00000000-0000-0000-0000-000000000000 |
| D134 | `List2Key({buffer: 0x000000001682bfd0},i)` | uuid:00000000-0000-0000-0000-000000000000 |
| D135 | `List2Key({},i)` | uuid:00000000-0000-0000-0000-000000000000 |
| D136 | `List2Vector({true},i)` | vector:<0, 0, 0> |
| D137 | `List2Vector({false},i)` | vector:<0, 0, 0> |
| D138 | `List2Vector({1},i)` | vector:<0, 0, 0> |
| D139 | `List2Vector({1.5},i)` | vector:<0, 0, 0> |
| D140 | `List2Vector({-0},i)` | vector:<0, 0, 0> |
| D141 | `List2Vector({-1.9},i)` | vector:<0, 0, 0> |
| D142 | `List2Vector({16777217},i)` | vector:<0, 0, 0> |
| D143 | `List2Vector({2147483648},i)` | vector:<0, 0, 0> |
| D144 | `List2Vector({10000000000},i)` | vector:<0, 0, 0> |
| D145 | `List2Vector({0.1},i)` | vector:<0, 0, 0> |
| D146 | `List2Vector({inf},i)` | vector:<0, 0, 0> |
| D147 | `List2Vector({nan},i)` | vector:<0, 0, 0> |
| D148 | `List2Vector({"s"},i)` | vector:<0, 0, 0> |
| D149 | `List2Vector({"1.5"},i)` | vector:<0, 0, 0> |
| D150 | `List2Vector({"0x10"},i)` | vector:<0, 0, 0> |
| D151 | `List2Vector({" 7x"},i)` | vector:<0, 0, 0> |
| D152 | `List2Vector({""},i)` | vector:<0, 0, 0> |
| D153 | `List2Vector({U},i)` | vector:<0, 0, 0> |
| D154 | `List2Vector({"<test-key>"},i)` | vector:<0, 0, 0> |
| D155 | `List2Vector({"<1,2,3>"},i)` | vector:<0, 0, 0> |
| D156 | `List2Vector({"<0,0,0,1>"},i)` | vector:<0, 0, 0> |
| D157 | `List2Vector({V},i)` | vector:<1, 2, 3> |
| D158 | `List2Vector({Q},i)` | vector:<0, 0, 0> |
| D159 | `List2Vector({{}},i)` | vector:<0, 0, 0> |
| D160 | `List2Vector({print},i)` | vector:<0, 0, 0> |
| D161 | `List2Vector({buffer: 0x000000001682bfd0},i)` | vector:<0, 0, 0> |
| D162 | `List2Vector({},i)` | vector:<0, 0, 0> |
| D163 | `List2Rot({true},i)` | quaternion:<0, 0, 0, 1> |
| D164 | `List2Rot({false},i)` | quaternion:<0, 0, 0, 1> |
| D165 | `List2Rot({1},i)` | quaternion:<0, 0, 0, 1> |
| D166 | `List2Rot({1.5},i)` | quaternion:<0, 0, 0, 1> |
| D167 | `List2Rot({-0},i)` | quaternion:<0, 0, 0, 1> |
| D168 | `List2Rot({-1.9},i)` | quaternion:<0, 0, 0, 1> |
| D169 | `List2Rot({16777217},i)` | quaternion:<0, 0, 0, 1> |
| D170 | `List2Rot({2147483648},i)` | quaternion:<0, 0, 0, 1> |
| D171 | `List2Rot({10000000000},i)` | quaternion:<0, 0, 0, 1> |
| D172 | `List2Rot({0.1},i)` | quaternion:<0, 0, 0, 1> |
| D173 | `List2Rot({inf},i)` | quaternion:<0, 0, 0, 1> |
| D174 | `List2Rot({nan},i)` | quaternion:<0, 0, 0, 1> |
| D175 | `List2Rot({"s"},i)` | quaternion:<0, 0, 0, 1> |
| D176 | `List2Rot({"1.5"},i)` | quaternion:<0, 0, 0, 1> |
| D177 | `List2Rot({"0x10"},i)` | quaternion:<0, 0, 0, 1> |
| D178 | `List2Rot({" 7x"},i)` | quaternion:<0, 0, 0, 1> |
| D179 | `List2Rot({""},i)` | quaternion:<0, 0, 0, 1> |
| D180 | `List2Rot({U},i)` | quaternion:<0, 0, 0, 1> |
| D181 | `List2Rot({"<test-key>"},i)` | quaternion:<0, 0, 0, 1> |
| D182 | `List2Rot({"<1,2,3>"},i)` | quaternion:<0, 0, 0, 1> |
| D183 | `List2Rot({"<0,0,0,1>"},i)` | quaternion:<0, 0, 0, 1> |
| D184 | `List2Rot({V},i)` | quaternion:<0, 0, 0, 1> |
| D185 | `List2Rot({Q},i)` | quaternion:<0, 0, 0, 1> |
| D186 | `List2Rot({{}},i)` | quaternion:<0, 0, 0, 1> |
| D187 | `List2Rot({print},i)` | quaternion:<0, 0, 0, 1> |
| D188 | `List2Rot({buffer: 0x000000001682bfd0},i)` | quaternion:<0, 0, 0, 1> |
| D189 | `List2Rot({},i)` | quaternion:<0, 0, 0, 1> |
| D190 | `GetListEntryType({true},i)` | integer:8 |
| D191 | `GetListEntryType({false},i)` | integer:8 |
| D192 | `GetListEntryType({1},i)` | integer:2 |
| D193 | `GetListEntryType({1.5},i)` | integer:2 |
| D194 | `GetListEntryType({-0},i)` | integer:2 |
| D195 | `GetListEntryType({-1.9},i)` | integer:2 |
| D196 | `GetListEntryType({16777217},i)` | integer:2 |
| D197 | `GetListEntryType({2147483648},i)` | integer:2 |
| D198 | `GetListEntryType({10000000000},i)` | integer:2 |
| D199 | `GetListEntryType({0.1},i)` | integer:2 |
| D200 | `GetListEntryType({inf},i)` | integer:2 |
| D201 | `GetListEntryType({nan},i)` | integer:2 |
| D202 | `GetListEntryType({"s"},i)` | integer:3 |
| D203 | `GetListEntryType({"1.5"},i)` | integer:3 |
| D204 | `GetListEntryType({"0x10"},i)` | integer:3 |
| D205 | `GetListEntryType({" 7x"},i)` | integer:3 |
| D206 | `GetListEntryType({""},i)` | integer:3 |
| D207 | `GetListEntryType({U},i)` | integer:4 |
| D208 | `GetListEntryType({"<test-key>"},i)` | integer:3 |
| D209 | `GetListEntryType({"<1,2,3>"},i)` | integer:3 |
| D210 | `GetListEntryType({"<0,0,0,1>"},i)` | integer:3 |
| D211 | `GetListEntryType({V},i)` | integer:5 |
| D212 | `GetListEntryType({Q},i)` | integer:6 |
| D213 | `GetListEntryType({{}},i)` | integer:7 |
| D214 | `GetListEntryType({print},i)` | integer:8 |
| D215 | `GetListEntryType({buffer: 0x000000001682bfd0},i)` | integer:8 |
| D216 | `GetListEntryType({},i)` | integer:0 |
| D217 | `DumpList2String({1,1.5,'a',U,V,Q},'\|')` | string:1.000000\|1.500000\|a\|<test-key>\|<1.000000, 2.000000, 3.000000>\|<0.000000, 0.000000, 0.000000, 1.000000> |
| D218 | `DumpList2String({'a','b'},'')` | string:ab |
| D219 | `DumpList2String({1,true},',') ->` | !! lua_script:72: non-LSL value in list |
| D220 | `DumpList2String({1,nil,2},',') ->` | !! lua_script:73: non-LSL value in list |
| D221 | `DumpList2String({a=1},',')` | string: |
| D222 | `DumpList2String({0.1,-0.0,1e-7,123456.789,1e20,3e38},',')` | string:0.100000,0.000000,0.000000,123456.800000,100000000000000000000.000000,300000000000000000000000000000000000000.000000 |
| D223 | `List2String({0.1,...},each)` | string:0.100000 -0.000000 0.000000 123456.800000 100000000000000000000.000000 2147484000.000000 16777220.000000 -16777220.000000 1000000.000000 1234567.000000 12345680.000000 |
| D224 | `DumpList2String({1,2},nil) ->` | !! lua_script:78: invalid argument #2 to 'DumpList2String' (string expected, got nil) |
| D225 | `DumpList2String({1,2},5) ->` | !! lua_script:78: invalid argument #2 to 'DumpList2String' (string expected, got number) |
| D226 | `DumpList2String({1,2},U) ->` | !! lua_script:78: invalid argument #2 to 'DumpList2String' (string expected, got uuid) |
| D227 | `DumpList2String({1,2},true) ->` | !! lua_script:78: invalid argument #2 to 'DumpList2String' (string expected, got boolean) |
| D228 | `DumpList2String({1,2},V) ->` | !! lua_script:78: invalid argument #2 to 'DumpList2String' (string expected, got vector) |
| D229 | `DumpList2String({1,2},{}) ->` | !! lua_script:78: invalid argument #2 to 'DumpList2String' (string expected, got table) |
| D230 | `List2String({a,b,c},0) ->` | !! passed 0 when a 1-based index was expected ;; compat string:a |
| D231 | `GetListEntryType({a,1,V},0) ->` | !! passed 0 when a 1-based index was expected ;; compat integer:3 |
| D232 | `List2String({a,b,c},1)` | string:a ;; compat string:b |
| D233 | `GetListEntryType({a,1,V},1)` | integer:3 ;; compat integer:2 |
| D234 | `List2String({a,b,c},2)` | string:b ;; compat string:c |
| D235 | `GetListEntryType({a,1,V},2)` | integer:2 ;; compat integer:5 |
| D236 | `List2String({a,b,c},3)` | string:c ;; compat string: |
| D237 | `GetListEntryType({a,1,V},3)` | integer:5 ;; compat integer:0 |
| D238 | `List2String({a,b,c},4)` | string: ;; compat string: |
| D239 | `GetListEntryType({a,1,V},4)` | integer:0 ;; compat integer:0 |
| D240 | `List2String({a,b,c},-1)` | string:c ;; compat string:c |
| D241 | `GetListEntryType({a,1,V},-1)` | integer:5 ;; compat integer:5 |
| D242 | `List2String({a,b,c},-3)` | string:a ;; compat string:a |
| D243 | `GetListEntryType({a,1,V},-3)` | integer:3 ;; compat integer:3 |
| D244 | `List2String({a,b,c},-4)` | string: ;; compat string: |
| D245 | `GetListEntryType({a,1,V},-4)` | integer:0 ;; compat integer:0 |
| D246 | `List2String({a,b,c},1.5)` | string:a ;; compat string:b |
| D247 | `GetListEntryType({a,1,V},1.5)` | integer:3 ;; compat integer:2 |
| D248 | `List2String({a,b,c},2.9)` | string:b ;; compat string:c |
| D249 | `GetListEntryType({a,1,V},2.9)` | integer:2 ;; compat integer:5 |
| D250 | `List2String({a,b,c},true) ->` | !! invalid argument #2 to 'List2String' (number expected, got boolean) ;; compat !! invalid argument #2 to 'List2String' (number expected, got boolean) |
| D251 | `GetListEntryType({a,1,V},true) ->` | !! invalid argument #2 to 'GetListEntryType' (number expected, got boolean) ;; compat !! invalid argument #2 to 'GetListEntryType' (number expected, got boolean) |
| D252 | `List2String({a,b,c},false) ->` | !! invalid argument #2 to 'List2String' (number expected, got boolean) ;; compat !! invalid argument #2 to 'List2String' (number expected, got boolean) |
| D253 | `GetListEntryType({a,1,V},false) ->` | !! invalid argument #2 to 'GetListEntryType' (number expected, got boolean) ;; compat !! invalid argument #2 to 'GetListEntryType' (number expected, got boolean) |
| D254 | `List2String({a,b,c},"2")` | string:b ;; compat string:c |
| D255 | `GetListEntryType({a,1,V},"2")` | integer:2 ;; compat integer:5 |
| D256 | `List2String({a,b,c},nil) ->` | !! invalid argument #2 to 'List2String' (number expected, got nil) ;; compat !! invalid argument #2 to 'List2String' (number expected, got nil) |
| D257 | `GetListEntryType({a,1,V},nil) ->` | !! invalid argument #2 to 'GetListEntryType' (number expected, got nil) ;; compat !! invalid argument #2 to 'GetListEntryType' (number expected, got nil) |
| D258 | `List2String({a,b,c},U) ->` | !! invalid argument #2 to 'List2String' (number expected, got uuid) ;; compat !! invalid argument #2 to 'List2String' (number expected, got uuid) |
| D259 | `GetListEntryType({a,1,V},U) ->` | !! invalid argument #2 to 'GetListEntryType' (number expected, got uuid) ;; compat !! invalid argument #2 to 'GetListEntryType' (number expected, got uuid) |
| D260 | `List2String({a,b,c},2147483648)` | string: ;; compat string: |
| D261 | `GetListEntryType({a,1,V},2147483648)` | integer:0 ;; compat integer:0 |
| D262 | `List2String({a,b,c},-2147483648)` | string: ;; compat string: |
| D263 | `GetListEntryType({a,1,V},-2147483648)` | integer:0 ;; compat integer:0 |
| D264 | `List2List({a,b,c,d},1,2)` | {string:a \| string:b} ;; compat {string:b \| string:c} |
| D265 | `DeleteSubList({a,b,c,d},1,2)` | {string:c \| string:d} ;; compat {string:a \| string:d} |
| D266 | `ListReplaceList({a,b,c,d},{X,Y},1,2)` | {string:X \| string:Y \| string:c \| string:d} ;; compat {string:a \| string:X \| string:Y \| string:d} |
| D267 | `List2List({a,b,c,d},2,-1)` | {string:b \| string:c \| string:d} ;; compat {string:c \| string:d} |
| D268 | `DeleteSubList({a,b,c,d},2,-1)` | {string:a} ;; compat {string:a \| string:b} |
| D269 | `ListReplaceList({a,b,c,d},{X,Y},2,-1)` | {string:a \| string:X \| string:Y} ;; compat {string:a \| string:b \| string:X \| string:Y} |
| D270 | `List2List({a,b,c,d},0,1) ->` | !! passed 0 when a 1-based index was expected ;; compat {string:a \| string:b} |
| D271 | `DeleteSubList({a,b,c,d},0,1) ->` | !! passed 0 when a 1-based index was expected ;; compat {string:c \| string:d} |
| D272 | `ListReplaceList({a,b,c,d},{X,Y},0,1) ->` | !! passed 0 when a 1-based index was expected ;; compat {string:X \| string:Y \| string:c \| string:d} |
| D273 | `List2List({a,b,c,d},-2,-1)` | {string:c \| string:d} ;; compat {string:c \| string:d} |
| D274 | `DeleteSubList({a,b,c,d},-2,-1)` | {string:a \| string:b} ;; compat {string:a \| string:b} |
| D275 | `ListReplaceList({a,b,c,d},{X,Y},-2,-1)` | {string:a \| string:b \| string:X \| string:Y} ;; compat {string:a \| string:b \| string:X \| string:Y} |
| D276 | `List2List({a,b,c,d},3,1)` | {string:a \| string:c \| string:d} ;; compat {string:a \| string:b \| string:d} |
| D277 | `DeleteSubList({a,b,c,d},3,1)` | {string:b} ;; compat {string:c} |
| D278 | `ListReplaceList({a,b,c,d},{X,Y},3,1)` | {string:b \| string:X \| string:Y} ;; compat {string:c \| string:X \| string:Y} |
| D279 | `List2List({a,b,c,d},4,2)` | {string:a \| string:b \| string:d} ;; compat {string:a \| string:b \| string:c} |
| D280 | `DeleteSubList({a,b,c,d},4,2)` | {string:c} ;; compat {string:d} |
| D281 | `ListReplaceList({a,b,c,d},{X,Y},4,2)` | {string:c \| string:X \| string:Y} ;; compat {string:d \| string:X \| string:Y} |
| D282 | `List2List({a,b,c,d},1,9)` | {string:a \| string:b \| string:c \| string:d} ;; compat {string:b \| string:c \| string:d} |
| D283 | `DeleteSubList({a,b,c,d},1,9)` | {} ;; compat {string:a} |
| D284 | `ListReplaceList({a,b,c,d},{X,Y},1,9)` | {string:X \| string:Y} ;; compat {string:a \| string:X \| string:Y} |
| D285 | `List2List({a,b,c,d},7,9)` | {} ;; compat {} |
| D286 | `DeleteSubList({a,b,c,d},7,9)` | {string:a \| string:b \| string:c \| string:d} ;; compat {string:a \| string:b \| string:c \| string:d} |
| D287 | `ListReplaceList({a,b,c,d},{X,Y},7,9)` | {string:a \| string:b \| string:c \| string:d \| string:X \| string:Y} ;; compat {string:a \| string:b \| string:c \| string:d \| string:X \| string:Y} |
| D288 | `List2List({a,b,c,d},-9,2)` | {string:a \| string:b} ;; compat {string:a \| string:b \| string:c} |
| D289 | `DeleteSubList({a,b,c,d},-9,2)` | {string:c \| string:d} ;; compat {string:d} |
| D290 | `ListReplaceList({a,b,c,d},{X,Y},-9,2)` | {string:c \| string:d} ;; compat {string:d} |
| D291 | `List2List({a,b,c,d},true,2) ->` | !! invalid argument #2 to 'List2List' (number expected, got boolean) ;; compat !! invalid argument #2 to 'List2List' (number expected, got boolean) |
| D292 | `DeleteSubList({a,b,c,d},true,2) ->` | !! invalid argument #2 to 'DeleteSubList' (number expected, got boolean) ;; compat !! invalid argument #2 to 'DeleteSubList' (number expected, got boolean) |
| D293 | `ListReplaceList({a,b,c,d},{X,Y},true,2) ->` | !! invalid argument #2 to 'DeleteSubList' (number expected, got boolean) ;; compat !! invalid argument #2 to 'DeleteSubList' (number expected, got boolean) |
| D294 | `List2List({a,b,c,d},1,true) ->` | !! invalid argument #3 to 'List2List' (number expected, got boolean) ;; compat !! invalid argument #3 to 'List2List' (number expected, got boolean) |
| D295 | `DeleteSubList({a,b,c,d},1,true) ->` | !! invalid argument #3 to 'DeleteSubList' (number expected, got boolean) ;; compat !! invalid argument #3 to 'DeleteSubList' (number expected, got boolean) |
| D296 | `ListReplaceList({a,b,c,d},{X,Y},1,true) ->` | !! invalid argument #3 to 'DeleteSubList' (number expected, got boolean) ;; compat !! invalid argument #3 to 'DeleteSubList' (number expected, got boolean) |
| D297 | `List2List({a,b,c,d},1.5,2.9)` | {string:a \| string:b} ;; compat {string:b \| string:c} |
| D298 | `DeleteSubList({a,b,c,d},1.5,2.9)` | {string:c \| string:d} ;; compat {string:a \| string:d} |
| D299 | `ListReplaceList({a,b,c,d},{X,Y},1.5,2.9)` | {string:X \| string:Y \| string:c \| string:d} ;; compat {string:a \| string:X \| string:Y \| string:d} |
| D300 | `List2List({a,b,c,d},"1","2")` | {string:a \| string:b} ;; compat {string:b \| string:c} |
| D301 | `DeleteSubList({a,b,c,d},"1","2")` | {string:c \| string:d} ;; compat {string:a \| string:d} |
| D302 | `ListReplaceList({a,b,c,d},{X,Y},"1","2")` | {string:X \| string:Y \| string:c \| string:d} ;; compat {string:a \| string:X \| string:Y \| string:d} |
| D303 | `List2List({a,b,c,d},nil,2) ->` | !! invalid argument #2 to 'List2List' (number expected, got nil) ;; compat !! invalid argument #2 to 'List2List' (number expected, got nil) |
| D304 | `DeleteSubList({a,b,c,d},nil,2) ->` | !! invalid argument #2 to 'DeleteSubList' (number expected, got nil) ;; compat !! invalid argument #2 to 'DeleteSubList' (number expected, got nil) |
| D305 | `ListReplaceList({a,b,c,d},{X,Y},nil,2) ->` | !! invalid argument #2 to 'DeleteSubList' (number expected, got nil) ;; compat !! invalid argument #2 to 'DeleteSubList' (number expected, got nil) |
| D306 | `List2List({a,b,c,d},2,nil) ->` | !! invalid argument #3 to 'List2List' (number expected, got nil) ;; compat !! invalid argument #3 to 'List2List' (number expected, got nil) |
| D307 | `DeleteSubList({a,b,c,d},2,nil) ->` | !! invalid argument #3 to 'DeleteSubList' (number expected, got nil) ;; compat !! invalid argument #3 to 'DeleteSubList' (number expected, got nil) |
| D308 | `ListReplaceList({a,b,c,d},{X,Y},2,nil) ->` | !! invalid argument #3 to 'DeleteSubList' (number expected, got nil) ;; compat !! invalid argument #3 to 'DeleteSubList' (number expected, got nil) |
| D309 | `List2List({a,b,c,d},-1,1)` | {string:a \| string:d} ;; compat {string:a \| string:b \| string:d} |
| D310 | `DeleteSubList({a,b,c,d},-1,1)` | {string:b \| string:c} ;; compat {string:c} |
| D311 | `ListReplaceList({a,b,c,d},{X,Y},-1,1)` | {string:b \| string:c \| string:X \| string:Y} ;; compat {string:c \| string:X \| string:Y} |
| D312 | `List2List({a,b,c,d},4,4)` | {string:d} ;; compat {} |
| D313 | `DeleteSubList({a,b,c,d},4,4)` | {string:a \| string:b \| string:c} ;; compat {string:a \| string:b \| string:c \| string:d} |
| D314 | `ListReplaceList({a,b,c,d},{X,Y},4,4)` | {string:a \| string:b \| string:c \| string:X \| string:Y} ;; compat {string:a \| string:b \| string:c \| string:d \| string:X \| string:Y} |
| D315 | `List2List({a,b,c,d},5,5)` | {} ;; compat {} |
| D316 | `DeleteSubList({a,b,c,d},5,5)` | {string:a \| string:b \| string:c \| string:d} ;; compat {string:a \| string:b \| string:c \| string:d} |
| D317 | `ListReplaceList({a,b,c,d},{X,Y},5,5)` | {string:a \| string:b \| string:c \| string:d \| string:X \| string:Y} ;; compat {string:a \| string:b \| string:c \| string:d \| string:X \| string:Y} |
| D318 | `ListInsertList({a,b,c,d},{X},0) ->` | !! passed 0 when a 1-based index was expected ;; compat {string:X \| string:a \| string:b \| string:c \| string:d} |
| D319 | `ListInsertList({a,b,c,d},{X},1)` | {string:X \| string:a \| string:b \| string:c \| string:d} ;; compat {string:a \| string:X \| string:b \| string:c \| string:d} |
| D320 | `ListInsertList({a,b,c,d},{X},2)` | {string:a \| string:X \| string:b \| string:c \| string:d} ;; compat {string:a \| string:b \| string:X \| string:c \| string:d} |
| D321 | `ListInsertList({a,b,c,d},{X},4)` | {string:a \| string:b \| string:c \| string:X \| string:d} ;; compat {string:a \| string:b \| string:c \| string:d \| string:X} |
| D322 | `ListInsertList({a,b,c,d},{X},5)` | {string:a \| string:b \| string:c \| string:d \| string:X} ;; compat {string:a \| string:b \| string:c \| string:d \| string:X} |
| D323 | `ListInsertList({a,b,c,d},{X},9)` | {string:a \| string:b \| string:c \| string:d \| string:X} ;; compat {string:a \| string:b \| string:c \| string:d \| string:X} |
| D324 | `ListInsertList({a,b,c,d},{X},-1)` | {string:a \| string:b \| string:c \| string:X \| string:d} ;; compat {string:a \| string:b \| string:c \| string:X \| string:d} |
| D325 | `ListInsertList({a,b,c,d},{X},-4)` | {string:X \| string:a \| string:b \| string:c \| string:d} ;; compat {string:X \| string:a \| string:b \| string:c \| string:d} |
| D326 | `ListInsertList({a,b,c,d},{X},-9)` | {string:X \| string:a \| string:b \| string:c \| string:d} ;; compat {string:X \| string:a \| string:b \| string:c \| string:d} |
| D327 | `ListInsertList({a,b,c,d},{X},true) ->` | !! invalid argument #3 to 'ListInsertList' (number expected, got boolean) ;; compat !! invalid argument #3 to 'ListInsertList' (number expected, got boolean) |
| D328 | `ListInsertList({a,b,c,d},{X},1.5)` | {string:X \| string:a \| string:b \| string:c \| string:d} ;; compat {string:a \| string:X \| string:b \| string:c \| string:d} |
| D329 | `ListInsertList({a,b,c,d},{X},"2")` | {string:a \| string:X \| string:b \| string:c \| string:d} ;; compat {string:a \| string:b \| string:X \| string:c \| string:d} |
| D330 | `ListInsertList({a,b,c,d},{X},nil) ->` | !! invalid argument #3 to 'ListInsertList' (number expected, got nil) ;; compat !! invalid argument #3 to 'ListInsertList' (number expected, got nil) |
| D331 | `List2List({1,true,U,V,1.5},all)` | {number:1 \| boolean:true \| uuid:<test-key> \| vector:<1, 2, 3> \| number:1.5} |
| D332 | `List2List({1,{},2},all)` | {number:1 \| table:table: 0x000000001645ed58 \| number:2} ;; compat {number:1 \| table:table: 0x000000001645ec68 \| number:2} |
| D333 | `ListInsertList({true},{print},i)` | {function:function: 0x0000000016744d50 \| boolean:true} |
| D334 | `ListReplaceList({1,2},5,i,i) ->` | !! lua_script:108: invalid argument #2 to 'ListReplaceList' (table expected, got number) |
| D335 | `ListInsertList({1},'x',i) ->` | !! lua_script:109: invalid argument #2 to 'ListInsertList' (table expected, got string) |
| D336 | `GetListLength({1,nil,3})` | number:3 |
| D337 | `GetListLength({a=1,2})` | number:1 |
| D338 | `GetListLength(setmetatable({}, {__len}))` | number:0 |
| D339 | `List2Integer strings` | string:12 12 26 0 1 -2147483648 2147483647 -1 1 -1 5 0 0 0 0 12 |
| D340 | `List2Float strings` | string:1.5 1.5 26 1000 inf nan -inf inf 0.5 5 1 0 2 1 16 nan |
| D341 | `List2Integer numbers` | string:1 -1 -2147483648 -2147483648 -2147483648 -2147483648 -2147483648 -2147483648 -2147483648 -2147483648 0 |
| D342 | `List2Float numbers` | string:16777217 0.1 1e+300 2147483648 -0 1e-50 |
| D343 | `List2Vector/Rot strings` | string:vector:<0, 0, 0> quaternion:<0, 0, 0, 1> vector:<0, 0, 0> quaternion:<0, 0, 0, 1> |
| D344 | `List2Key variants` | string:uuid:00000000-0000-0000-0000-000000000000 uuid:00000000-0000-0000-0000-000000000000 uuid:<test-key> uuid:00000000-0000-0000-0000-000000000000 uuid:00000000-0000-0000-0000-000000000000 uuid:00000000-0000-0000-0000-000000000000 |
| D345 | `List2String vec/rot/uuid` | string:<1.000000, 2.000000, 3.000000> <0.000000, 0.000000, 0.000000, 1.000000> <test-key> <0.100000, -0.000000, 10000000000.000000> |
| D346 | `DumpList2String vec/rot` | string:<1.000000, 2.000000, 3.000000> <0.000000, 0.000000, 0.000000, 1.000000> <0.100000, 0.000000, 10000000000.000000> |
| D347 | `DONE` |  |

## scalars (587 rows)

What ll functions do with numbers, booleans and wrong argument types (error texts).

| id | asked | Second Life answered (per rezless) |
| --- | --- | --- |
| C1 | `Fabs(true) ->` | !! invalid argument #1 to 'Fabs' (number expected, got boolean) |
| C2 | `Fabs(false) ->` | !! invalid argument #1 to 'Fabs' (number expected, got boolean) |
| C3 | `Fabs(1)` | number:1 |
| C4 | `Fabs(1.5)` | number:1.5 |
| C5 | `Fabs(-1.5)` | number:1.5 |
| C6 | `Fabs(0.5)` | number:0.5 |
| C7 | `Fabs(2.5)` | number:2.5 |
| C8 | `Fabs(-0)` | number:-0 |
| C9 | `Fabs("2")` | number:2 |
| C10 | `Fabs(" 2 ")` | number:2 |
| C11 | `Fabs("0x10")` | number:16 |
| C12 | `Fabs("abc") ->` | !! invalid argument #1 to 'Fabs' (number expected, got string) |
| C13 | `Fabs("") ->` | !! invalid argument #1 to 'Fabs' (number expected, got string) |
| C14 | `Fabs(U) ->` | !! invalid argument #1 to 'Fabs' (number expected, got uuid) |
| C15 | `Fabs(V) ->` | !! invalid argument #1 to 'Fabs' (number expected, got vector) |
| C16 | `Fabs(Q) ->` | !! invalid argument #1 to 'Fabs' (number expected, got quaternion) |
| C17 | `Fabs(nil) ->` | !! invalid argument #1 to 'Fabs' (number expected, got nil) |
| C18 | `Fabs({}) ->` | !! invalid argument #1 to 'Fabs' (number expected, got table) |
| C19 | `Fabs(2147483648)` | number:2147483648 |
| C20 | `Fabs(-2147483649)` | number:2147483648 |
| C21 | `Fabs(10000000000)` | number:10000000000 |
| C22 | `Fabs(nan)` | number:nan |
| C23 | `Fabs(inf)` | number:inf |
| C24 | `Abs(true) ->` | !! invalid argument #1 to 'Abs' (number expected, got boolean) |
| C25 | `Abs(false) ->` | !! invalid argument #1 to 'Abs' (number expected, got boolean) |
| C26 | `Abs(1)` | number:1 |
| C27 | `Abs(1.5)` | number:1 |
| C28 | `Abs(-1.5)` | number:1 |
| C29 | `Abs(0.5)` | number:0 |
| C30 | `Abs(2.5)` | number:2 |
| C31 | `Abs(-0)` | number:0 |
| C32 | `Abs("2")` | number:2 |
| C33 | `Abs(" 2 ")` | number:2 |
| C34 | `Abs("0x10")` | number:16 |
| C35 | `Abs("abc") ->` | !! invalid argument #1 to 'Abs' (number expected, got string) |
| C36 | `Abs("") ->` | !! invalid argument #1 to 'Abs' (number expected, got string) |
| C37 | `Abs(U) ->` | !! invalid argument #1 to 'Abs' (number expected, got uuid) |
| C38 | `Abs(V) ->` | !! invalid argument #1 to 'Abs' (number expected, got vector) |
| C39 | `Abs(Q) ->` | !! invalid argument #1 to 'Abs' (number expected, got quaternion) |
| C40 | `Abs(nil) ->` | !! invalid argument #1 to 'Abs' (number expected, got nil) |
| C41 | `Abs({}) ->` | !! invalid argument #1 to 'Abs' (number expected, got table) |
| C42 | `Abs(2147483648)` | number:-2147483648 |
| C43 | `Abs(-2147483649)` | number:-2147483648 |
| C44 | `Abs(10000000000)` | number:-2147483648 |
| C45 | `Abs(nan)` | number:-2147483648 |
| C46 | `Abs(inf)` | number:-2147483648 |
| C47 | `Floor(true) ->` | !! invalid argument #1 to 'Floor' (number expected, got boolean) |
| C48 | `Floor(false) ->` | !! invalid argument #1 to 'Floor' (number expected, got boolean) |
| C49 | `Floor(1)` | number:1 |
| C50 | `Floor(1.5)` | number:1 |
| C51 | `Floor(-1.5)` | number:-2 |
| C52 | `Floor(0.5)` | number:0 |
| C53 | `Floor(2.5)` | number:2 |
| C54 | `Floor(-0)` | number:0 |
| C55 | `Floor("2")` | number:2 |
| C56 | `Floor(" 2 ")` | number:2 |
| C57 | `Floor("0x10")` | number:16 |
| C58 | `Floor("abc") ->` | !! invalid argument #1 to 'Floor' (number expected, got string) |
| C59 | `Floor("") ->` | !! invalid argument #1 to 'Floor' (number expected, got string) |
| C60 | `Floor(U) ->` | !! invalid argument #1 to 'Floor' (number expected, got uuid) |
| C61 | `Floor(V) ->` | !! invalid argument #1 to 'Floor' (number expected, got vector) |
| C62 | `Floor(Q) ->` | !! invalid argument #1 to 'Floor' (number expected, got quaternion) |
| C63 | `Floor(nil) ->` | !! invalid argument #1 to 'Floor' (number expected, got nil) |
| C64 | `Floor({}) ->` | !! invalid argument #1 to 'Floor' (number expected, got table) |
| C65 | `Floor(2147483648)` | number:-2147483648 |
| C66 | `Floor(-2147483649)` | number:-2147483648 |
| C67 | `Floor(10000000000)` | number:-2147483648 |
| C68 | `Floor(nan)` | number:-2147483648 |
| C69 | `Floor(inf)` | number:-2147483648 |
| C70 | `Ceil(true) ->` | !! invalid argument #1 to 'Ceil' (number expected, got boolean) |
| C71 | `Ceil(false) ->` | !! invalid argument #1 to 'Ceil' (number expected, got boolean) |
| C72 | `Ceil(1)` | number:1 |
| C73 | `Ceil(1.5)` | number:2 |
| C74 | `Ceil(-1.5)` | number:-1 |
| C75 | `Ceil(0.5)` | number:1 |
| C76 | `Ceil(2.5)` | number:3 |
| C77 | `Ceil(-0)` | number:0 |
| C78 | `Ceil("2")` | number:2 |
| C79 | `Ceil(" 2 ")` | number:2 |
| C80 | `Ceil("0x10")` | number:16 |
| C81 | `Ceil("abc") ->` | !! invalid argument #1 to 'Ceil' (number expected, got string) |
| C82 | `Ceil("") ->` | !! invalid argument #1 to 'Ceil' (number expected, got string) |
| C83 | `Ceil(U) ->` | !! invalid argument #1 to 'Ceil' (number expected, got uuid) |
| C84 | `Ceil(V) ->` | !! invalid argument #1 to 'Ceil' (number expected, got vector) |
| C85 | `Ceil(Q) ->` | !! invalid argument #1 to 'Ceil' (number expected, got quaternion) |
| C86 | `Ceil(nil) ->` | !! invalid argument #1 to 'Ceil' (number expected, got nil) |
| C87 | `Ceil({}) ->` | !! invalid argument #1 to 'Ceil' (number expected, got table) |
| C88 | `Ceil(2147483648)` | number:-2147483648 |
| C89 | `Ceil(-2147483649)` | number:-2147483648 |
| C90 | `Ceil(10000000000)` | number:-2147483648 |
| C91 | `Ceil(nan)` | number:-2147483648 |
| C92 | `Ceil(inf)` | number:-2147483648 |
| C93 | `Round(true) ->` | !! invalid argument #1 to 'Round' (number expected, got boolean) |
| C94 | `Round(false) ->` | !! invalid argument #1 to 'Round' (number expected, got boolean) |
| C95 | `Round(1)` | number:1 |
| C96 | `Round(1.5)` | number:2 |
| C97 | `Round(-1.5)` | number:-1 |
| C98 | `Round(0.5)` | number:1 |
| C99 | `Round(2.5)` | number:3 |
| C100 | `Round(-0)` | number:0 |
| C101 | `Round("2")` | number:2 |
| C102 | `Round(" 2 ")` | number:2 |
| C103 | `Round("0x10")` | number:16 |
| C104 | `Round("abc") ->` | !! invalid argument #1 to 'Round' (number expected, got string) |
| C105 | `Round("") ->` | !! invalid argument #1 to 'Round' (number expected, got string) |
| C106 | `Round(U) ->` | !! invalid argument #1 to 'Round' (number expected, got uuid) |
| C107 | `Round(V) ->` | !! invalid argument #1 to 'Round' (number expected, got vector) |
| C108 | `Round(Q) ->` | !! invalid argument #1 to 'Round' (number expected, got quaternion) |
| C109 | `Round(nil) ->` | !! invalid argument #1 to 'Round' (number expected, got nil) |
| C110 | `Round({}) ->` | !! invalid argument #1 to 'Round' (number expected, got table) |
| C111 | `Round(2147483648)` | number:-2147483648 |
| C112 | `Round(-2147483649)` | number:-2147483648 |
| C113 | `Round(10000000000)` | number:-2147483648 |
| C114 | `Round(nan)` | number:-2147483648 |
| C115 | `Round(inf)` | number:-2147483648 |
| C116 | `Sqrt(true) ->` | !! invalid argument #1 to 'Sqrt' (number expected, got boolean) |
| C117 | `Sqrt(false) ->` | !! invalid argument #1 to 'Sqrt' (number expected, got boolean) |
| C118 | `Sqrt(1)` | number:1 |
| C119 | `Sqrt(1.5)` | number:1.2247449159622192 |
| C120 | `Sqrt(-1.5)` | number:nan |
| C121 | `Sqrt(0.5)` | number:0.7071067690849304 |
| C122 | `Sqrt(2.5)` | number:1.5811388492584229 |
| C123 | `Sqrt(-0)` | number:-0 |
| C124 | `Sqrt("2")` | number:1.4142135381698608 |
| C125 | `Sqrt(" 2 ")` | number:1.4142135381698608 |
| C126 | `Sqrt("0x10")` | number:4 |
| C127 | `Sqrt("abc") ->` | !! invalid argument #1 to 'Sqrt' (number expected, got string) |
| C128 | `Sqrt("") ->` | !! invalid argument #1 to 'Sqrt' (number expected, got string) |
| C129 | `Sqrt(U) ->` | !! invalid argument #1 to 'Sqrt' (number expected, got uuid) |
| C130 | `Sqrt(V) ->` | !! invalid argument #1 to 'Sqrt' (number expected, got vector) |
| C131 | `Sqrt(Q) ->` | !! invalid argument #1 to 'Sqrt' (number expected, got quaternion) |
| C132 | `Sqrt(nil) ->` | !! invalid argument #1 to 'Sqrt' (number expected, got nil) |
| C133 | `Sqrt({}) ->` | !! invalid argument #1 to 'Sqrt' (number expected, got table) |
| C134 | `Sqrt(2147483648)` | number:46340.94921875 |
| C135 | `Sqrt(-2147483649)` | number:nan |
| C136 | `Sqrt(10000000000)` | number:100000 |
| C137 | `Sqrt(nan)` | number:nan |
| C138 | `Sqrt(inf)` | number:inf |
| C139 | `Sin(true) ->` | !! invalid argument #1 to 'Sin' (number expected, got boolean) |
| C140 | `Sin(false) ->` | !! invalid argument #1 to 'Sin' (number expected, got boolean) |
| C141 | `Sin(1)` | number:0.8414709568023682 |
| C142 | `Sin(1.5)` | number:0.9974949955940247 |
| C143 | `Sin(-1.5)` | number:-0.9974949955940247 |
| C144 | `Sin(0.5)` | number:0.4794255495071411 |
| C145 | `Sin(2.5)` | number:0.5984721183776855 |
| C146 | `Sin(-0)` | number:-0 |
| C147 | `Sin("2")` | number:0.9092974066734314 |
| C148 | `Sin(" 2 ")` | number:0.9092974066734314 |
| C149 | `Sin("0x10")` | number:-0.2879033088684082 |
| C150 | `Sin("abc") ->` | !! invalid argument #1 to 'Sin' (number expected, got string) |
| C151 | `Sin("") ->` | !! invalid argument #1 to 'Sin' (number expected, got string) |
| C152 | `Sin(U) ->` | !! invalid argument #1 to 'Sin' (number expected, got uuid) |
| C153 | `Sin(V) ->` | !! invalid argument #1 to 'Sin' (number expected, got vector) |
| C154 | `Sin(Q) ->` | !! invalid argument #1 to 'Sin' (number expected, got quaternion) |
| C155 | `Sin(nil) ->` | !! invalid argument #1 to 'Sin' (number expected, got nil) |
| C156 | `Sin({}) ->` | !! invalid argument #1 to 'Sin' (number expected, got table) |
| C157 | `Sin(2147483648)` | number:-0.9713101983070374 |
| C158 | `Sin(-2147483649)` | number:0.3246856927871704 |
| C159 | `Sin(10000000000)` | number:-0.48750603199005127 |
| C160 | `Sin(nan)` | number:nan |
| C161 | `Sin(inf)` | number:nan |
| C162 | `Cos(true) ->` | !! invalid argument #1 to 'Cos' (number expected, got boolean) |
| C163 | `Cos(false) ->` | !! invalid argument #1 to 'Cos' (number expected, got boolean) |
| C164 | `Cos(1)` | number:0.5403022766113281 |
| C165 | `Cos(1.5)` | number:0.07073719799518585 |
| C166 | `Cos(-1.5)` | number:0.07073719799518585 |
| C167 | `Cos(0.5)` | number:0.8775825500488281 |
| C168 | `Cos(2.5)` | number:-0.8011435866355896 |
| C169 | `Cos(-0)` | number:1 |
| C170 | `Cos("2")` | number:-0.416146844625473 |
| C171 | `Cos(" 2 ")` | number:-0.416146844625473 |
| C172 | `Cos("0x10")` | number:-0.9576594829559326 |
| C173 | `Cos("abc") ->` | !! invalid argument #1 to 'Cos' (number expected, got string) |
| C174 | `Cos("") ->` | !! invalid argument #1 to 'Cos' (number expected, got string) |
| C175 | `Cos(U) ->` | !! invalid argument #1 to 'Cos' (number expected, got uuid) |
| C176 | `Cos(V) ->` | !! invalid argument #1 to 'Cos' (number expected, got vector) |
| C177 | `Cos(Q) ->` | !! invalid argument #1 to 'Cos' (number expected, got quaternion) |
| C178 | `Cos(nil) ->` | !! invalid argument #1 to 'Cos' (number expected, got nil) |
| C179 | `Cos({}) ->` | !! invalid argument #1 to 'Cos' (number expected, got table) |
| C180 | `Cos(2147483648)` | number:0.2378161996603012 |
| C181 | `Cos(-2147483649)` | number:0.9458219408988953 |
| C182 | `Cos(10000000000)` | number:0.8731196522712708 |
| C183 | `Cos(nan)` | number:nan |
| C184 | `Cos(inf)` | number:nan |
| C185 | `Tan(true) ->` | !! invalid argument #1 to 'Tan' (number expected, got boolean) |
| C186 | `Tan(false) ->` | !! invalid argument #1 to 'Tan' (number expected, got boolean) |
| C187 | `Tan(1)` | number:1.5574077367782593 |
| C188 | `Tan(1.5)` | number:14.101420402526855 |
| C189 | `Tan(-1.5)` | number:-14.101420402526855 |
| C190 | `Tan(0.5)` | number:0.5463024973869324 |
| C191 | `Tan(2.5)` | number:-0.747022271156311 |
| C192 | `Tan(-0)` | number:-0 |
| C193 | `Tan("2")` | number:-2.185039758682251 |
| C194 | `Tan(" 2 ")` | number:-2.185039758682251 |
| C195 | `Tan("0x10")` | number:0.3006322383880615 |
| C196 | `Tan("abc") ->` | !! invalid argument #1 to 'Tan' (number expected, got string) |
| C197 | `Tan("") ->` | !! invalid argument #1 to 'Tan' (number expected, got string) |
| C198 | `Tan(U) ->` | !! invalid argument #1 to 'Tan' (number expected, got uuid) |
| C199 | `Tan(V) ->` | !! invalid argument #1 to 'Tan' (number expected, got vector) |
| C200 | `Tan(Q) ->` | !! invalid argument #1 to 'Tan' (number expected, got quaternion) |
| C201 | `Tan(nil) ->` | !! invalid argument #1 to 'Tan' (number expected, got nil) |
| C202 | `Tan({}) ->` | !! invalid argument #1 to 'Tan' (number expected, got table) |
| C203 | `Tan(2147483648)` | number:-4.08428955078125 |
| C204 | `Tan(-2147483649)` | number:0.34328415989875793 |
| C205 | `Tan(10000000000)` | number:-0.558349609375 |
| C206 | `Tan(nan)` | number:nan |
| C207 | `Tan(inf)` | number:nan |
| C208 | `Asin(true) ->` | !! invalid argument #1 to 'Asin' (number expected, got boolean) |
| C209 | `Asin(false) ->` | !! invalid argument #1 to 'Asin' (number expected, got boolean) |
| C210 | `Asin(1)` | number:1.5707963705062866 |
| C211 | `Asin(1.5)` | number:nan |
| C212 | `Asin(-1.5)` | number:nan |
| C213 | `Asin(0.5)` | number:0.5235987901687622 |
| C214 | `Asin(2.5)` | number:nan |
| C215 | `Asin(-0)` | number:-0 |
| C216 | `Asin("2")` | number:nan |
| C217 | `Asin(" 2 ")` | number:nan |
| C218 | `Asin("0x10")` | number:nan |
| C219 | `Asin("abc") ->` | !! invalid argument #1 to 'Asin' (number expected, got string) |
| C220 | `Asin("") ->` | !! invalid argument #1 to 'Asin' (number expected, got string) |
| C221 | `Asin(U) ->` | !! invalid argument #1 to 'Asin' (number expected, got uuid) |
| C222 | `Asin(V) ->` | !! invalid argument #1 to 'Asin' (number expected, got vector) |
| C223 | `Asin(Q) ->` | !! invalid argument #1 to 'Asin' (number expected, got quaternion) |
| C224 | `Asin(nil) ->` | !! invalid argument #1 to 'Asin' (number expected, got nil) |
| C225 | `Asin({}) ->` | !! invalid argument #1 to 'Asin' (number expected, got table) |
| C226 | `Asin(2147483648)` | number:nan |
| C227 | `Asin(-2147483649)` | number:nan |
| C228 | `Asin(10000000000)` | number:nan |
| C229 | `Asin(nan)` | number:nan |
| C230 | `Asin(inf)` | number:nan |
| C231 | `Acos(true) ->` | !! invalid argument #1 to 'Acos' (number expected, got boolean) |
| C232 | `Acos(false) ->` | !! invalid argument #1 to 'Acos' (number expected, got boolean) |
| C233 | `Acos(1)` | number:0 |
| C234 | `Acos(1.5)` | number:nan |
| C235 | `Acos(-1.5)` | number:nan |
| C236 | `Acos(0.5)` | number:1.0471975803375244 |
| C237 | `Acos(2.5)` | number:nan |
| C238 | `Acos(-0)` | number:1.5707963705062866 |
| C239 | `Acos("2")` | number:nan |
| C240 | `Acos(" 2 ")` | number:nan |
| C241 | `Acos("0x10")` | number:nan |
| C242 | `Acos("abc") ->` | !! invalid argument #1 to 'Acos' (number expected, got string) |
| C243 | `Acos("") ->` | !! invalid argument #1 to 'Acos' (number expected, got string) |
| C244 | `Acos(U) ->` | !! invalid argument #1 to 'Acos' (number expected, got uuid) |
| C245 | `Acos(V) ->` | !! invalid argument #1 to 'Acos' (number expected, got vector) |
| C246 | `Acos(Q) ->` | !! invalid argument #1 to 'Acos' (number expected, got quaternion) |
| C247 | `Acos(nil) ->` | !! invalid argument #1 to 'Acos' (number expected, got nil) |
| C248 | `Acos({}) ->` | !! invalid argument #1 to 'Acos' (number expected, got table) |
| C249 | `Acos(2147483648)` | number:nan |
| C250 | `Acos(-2147483649)` | number:nan |
| C251 | `Acos(10000000000)` | number:nan |
| C252 | `Acos(nan)` | number:nan |
| C253 | `Acos(inf)` | number:nan |
| C254 | `Log(true) ->` | !! invalid argument #1 to 'Log' (number expected, got boolean) |
| C255 | `Log(false) ->` | !! invalid argument #1 to 'Log' (number expected, got boolean) |
| C256 | `Log(1)` | number:0 |
| C257 | `Log(1.5)` | number:0.40546509623527527 |
| C258 | `Log(-1.5)` | number:0 |
| C259 | `Log(0.5)` | number:-0.6931471824645996 |
| C260 | `Log(2.5)` | number:0.9162907600402832 |
| C261 | `Log(-0)` | number:0 |
| C262 | `Log("2")` | number:0.6931471824645996 |
| C263 | `Log(" 2 ")` | number:0.6931471824645996 |
| C264 | `Log("0x10")` | number:2.7725887298583984 |
| C265 | `Log("abc") ->` | !! invalid argument #1 to 'Log' (number expected, got string) |
| C266 | `Log("") ->` | !! invalid argument #1 to 'Log' (number expected, got string) |
| C267 | `Log(U) ->` | !! invalid argument #1 to 'Log' (number expected, got uuid) |
| C268 | `Log(V) ->` | !! invalid argument #1 to 'Log' (number expected, got vector) |
| C269 | `Log(Q) ->` | !! invalid argument #1 to 'Log' (number expected, got quaternion) |
| C270 | `Log(nil) ->` | !! invalid argument #1 to 'Log' (number expected, got nil) |
| C271 | `Log({}) ->` | !! invalid argument #1 to 'Log' (number expected, got table) |
| C272 | `Log(2147483648)` | number:21.48756217956543 |
| C273 | `Log(-2147483649)` | number:0 |
| C274 | `Log(10000000000)` | number:23.025850296020508 |
| C275 | `Log(nan)` | number:0 |
| C276 | `Log(inf)` | number:inf |
| C277 | `Log10(true) ->` | !! invalid argument #1 to 'Log10' (number expected, got boolean) |
| C278 | `Log10(false) ->` | !! invalid argument #1 to 'Log10' (number expected, got boolean) |
| C279 | `Log10(1)` | number:0 |
| C280 | `Log10(1.5)` | number:0.1760912537574768 |
| C281 | `Log10(-1.5)` | number:0 |
| C282 | `Log10(0.5)` | number:-0.3010300099849701 |
| C283 | `Log10(2.5)` | number:0.3979400098323822 |
| C284 | `Log10(-0)` | number:0 |
| C285 | `Log10("2")` | number:0.3010300099849701 |
| C286 | `Log10(" 2 ")` | number:0.3010300099849701 |
| C287 | `Log10("0x10")` | number:1.2041200399398804 |
| C288 | `Log10("abc") ->` | !! invalid argument #1 to 'Log10' (number expected, got string) |
| C289 | `Log10("") ->` | !! invalid argument #1 to 'Log10' (number expected, got string) |
| C290 | `Log10(U) ->` | !! invalid argument #1 to 'Log10' (number expected, got uuid) |
| C291 | `Log10(V) ->` | !! invalid argument #1 to 'Log10' (number expected, got vector) |
| C292 | `Log10(Q) ->` | !! invalid argument #1 to 'Log10' (number expected, got quaternion) |
| C293 | `Log10(nil) ->` | !! invalid argument #1 to 'Log10' (number expected, got nil) |
| C294 | `Log10({}) ->` | !! invalid argument #1 to 'Log10' (number expected, got table) |
| C295 | `Log10(2147483648)` | number:9.331930160522461 |
| C296 | `Log10(-2147483649)` | number:0 |
| C297 | `Log10(10000000000)` | number:10 |
| C298 | `Log10(nan)` | number:0 |
| C299 | `Log10(inf)` | number:inf |
| C300 | `ToUpper(true) ->` | !! invalid argument #1 to 'ToUpper' (string expected, got boolean) |
| C301 | `ToUpper(false) ->` | !! invalid argument #1 to 'ToUpper' (string expected, got boolean) |
| C302 | `ToUpper(1)` | string:1 |
| C303 | `ToUpper(1.5)` | string:1.5 |
| C304 | `ToUpper(-1.5)` | string:-1.5 |
| C305 | `ToUpper(0.5)` | string:0.5 |
| C306 | `ToUpper(2.5)` | string:2.5 |
| C307 | `ToUpper(-0)` | string:-0 |
| C308 | `ToUpper("2")` | string:2 |
| C309 | `ToUpper(" 2 ")` | string: 2  |
| C310 | `ToUpper("0x10")` | string:0X10 |
| C311 | `ToUpper("abc")` | string:ABC |
| C312 | `ToUpper("")` | string: |
| C313 | `ToUpper(U) ->` | !! invalid argument #1 to 'ToUpper' (string expected, got uuid) |
| C314 | `ToUpper(V) ->` | !! invalid argument #1 to 'ToUpper' (string expected, got vector) |
| C315 | `ToUpper(Q) ->` | !! invalid argument #1 to 'ToUpper' (string expected, got quaternion) |
| C316 | `ToUpper(nil) ->` | !! invalid argument #1 to 'ToUpper' (string expected, got nil) |
| C317 | `ToUpper({}) ->` | !! invalid argument #1 to 'ToUpper' (string expected, got table) |
| C318 | `ToUpper(2147483648)` | string:2147483648 |
| C319 | `ToUpper(-2147483649)` | string:-2147483649 |
| C320 | `ToUpper(10000000000)` | string:10000000000 |
| C321 | `ToUpper(nan)` | string:NAN |
| C322 | `ToUpper(inf)` | string:INF |
| C323 | `ToLower(true) ->` | !! invalid argument #1 to 'ToLower' (string expected, got boolean) |
| C324 | `ToLower(false) ->` | !! invalid argument #1 to 'ToLower' (string expected, got boolean) |
| C325 | `ToLower(1)` | string:1 |
| C326 | `ToLower(1.5)` | string:1.5 |
| C327 | `ToLower(-1.5)` | string:-1.5 |
| C328 | `ToLower(0.5)` | string:0.5 |
| C329 | `ToLower(2.5)` | string:2.5 |
| C330 | `ToLower(-0)` | string:-0 |
| C331 | `ToLower("2")` | string:2 |
| C332 | `ToLower(" 2 ")` | string: 2  |
| C333 | `ToLower("0x10")` | string:0x10 |
| C334 | `ToLower("abc")` | string:abc |
| C335 | `ToLower("")` | string: |
| C336 | `ToLower(U) ->` | !! invalid argument #1 to 'ToLower' (string expected, got uuid) |
| C337 | `ToLower(V) ->` | !! invalid argument #1 to 'ToLower' (string expected, got vector) |
| C338 | `ToLower(Q) ->` | !! invalid argument #1 to 'ToLower' (string expected, got quaternion) |
| C339 | `ToLower(nil) ->` | !! invalid argument #1 to 'ToLower' (string expected, got nil) |
| C340 | `ToLower({}) ->` | !! invalid argument #1 to 'ToLower' (string expected, got table) |
| C341 | `ToLower(2147483648)` | string:2147483648 |
| C342 | `ToLower(-2147483649)` | string:-2147483649 |
| C343 | `ToLower(10000000000)` | string:10000000000 |
| C344 | `ToLower(nan)` | string:nan |
| C345 | `ToLower(inf)` | string:inf |
| C346 | `StringLength(true) ->` | !! invalid argument #1 to 'StringLength' (string expected, got boolean) |
| C347 | `StringLength(false) ->` | !! invalid argument #1 to 'StringLength' (string expected, got boolean) |
| C348 | `StringLength(1) ->` | !! invalid argument #1 to 'StringLength' (string expected, got number) |
| C349 | `StringLength(1.5) ->` | !! invalid argument #1 to 'StringLength' (string expected, got number) |
| C350 | `StringLength(-1.5) ->` | !! invalid argument #1 to 'StringLength' (string expected, got number) |
| C351 | `StringLength(0.5) ->` | !! invalid argument #1 to 'StringLength' (string expected, got number) |
| C352 | `StringLength(2.5) ->` | !! invalid argument #1 to 'StringLength' (string expected, got number) |
| C353 | `StringLength(-0) ->` | !! invalid argument #1 to 'StringLength' (string expected, got number) |
| C354 | `StringLength("2")` | number:1 |
| C355 | `StringLength(" 2 ")` | number:3 |
| C356 | `StringLength("0x10")` | number:4 |
| C357 | `StringLength("abc")` | number:3 |
| C358 | `StringLength("")` | number:0 |
| C359 | `StringLength(U)` | number:36 |
| C360 | `StringLength(V) ->` | !! invalid argument #1 to 'StringLength' (string expected, got vector) |
| C361 | `StringLength(Q) ->` | !! invalid argument #1 to 'StringLength' (string expected, got quaternion) |
| C362 | `StringLength(nil) ->` | !! invalid argument #1 to 'StringLength' (string expected, got nil) |
| C363 | `StringLength({}) ->` | !! invalid argument #1 to 'StringLength' (string expected, got table) |
| C364 | `StringLength(2147483648) ->` | !! invalid argument #1 to 'StringLength' (string expected, got number) |
| C365 | `StringLength(-2147483649) ->` | !! invalid argument #1 to 'StringLength' (string expected, got number) |
| C366 | `StringLength(10000000000) ->` | !! invalid argument #1 to 'StringLength' (string expected, got number) |
| C367 | `StringLength(nan) ->` | !! invalid argument #1 to 'StringLength' (string expected, got number) |
| C368 | `StringLength(inf) ->` | !! invalid argument #1 to 'StringLength' (string expected, got number) |
| C369 | `GetListLength(true) ->` | !! invalid argument #1 to 'GetListLength' (table expected, got boolean) |
| C370 | `GetListLength(false) ->` | !! invalid argument #1 to 'GetListLength' (table expected, got boolean) |
| C371 | `GetListLength(1) ->` | !! invalid argument #1 to 'GetListLength' (table expected, got number) |
| C372 | `GetListLength(1.5) ->` | !! invalid argument #1 to 'GetListLength' (table expected, got number) |
| C373 | `GetListLength(-1.5) ->` | !! invalid argument #1 to 'GetListLength' (table expected, got number) |
| C374 | `GetListLength(0.5) ->` | !! invalid argument #1 to 'GetListLength' (table expected, got number) |
| C375 | `GetListLength(2.5) ->` | !! invalid argument #1 to 'GetListLength' (table expected, got number) |
| C376 | `GetListLength(-0) ->` | !! invalid argument #1 to 'GetListLength' (table expected, got number) |
| C377 | `GetListLength("2") ->` | !! invalid argument #1 to 'GetListLength' (table expected, got string) |
| C378 | `GetListLength(" 2 ") ->` | !! invalid argument #1 to 'GetListLength' (table expected, got string) |
| C379 | `GetListLength("0x10") ->` | !! invalid argument #1 to 'GetListLength' (table expected, got string) |
| C380 | `GetListLength("abc") ->` | !! invalid argument #1 to 'GetListLength' (table expected, got string) |
| C381 | `GetListLength("") ->` | !! invalid argument #1 to 'GetListLength' (table expected, got string) |
| C382 | `GetListLength(U) ->` | !! invalid argument #1 to 'GetListLength' (table expected, got uuid) |
| C383 | `GetListLength(V) ->` | !! invalid argument #1 to 'GetListLength' (table expected, got vector) |
| C384 | `GetListLength(Q) ->` | !! invalid argument #1 to 'GetListLength' (table expected, got quaternion) |
| C385 | `GetListLength(nil) ->` | !! invalid argument #1 to 'GetListLength' (table expected, got nil) |
| C386 | `GetListLength({})` | number:0 |
| C387 | `GetListLength(2147483648) ->` | !! invalid argument #1 to 'GetListLength' (table expected, got number) |
| C388 | `GetListLength(-2147483649) ->` | !! invalid argument #1 to 'GetListLength' (table expected, got number) |
| C389 | `GetListLength(10000000000) ->` | !! invalid argument #1 to 'GetListLength' (table expected, got number) |
| C390 | `GetListLength(nan) ->` | !! invalid argument #1 to 'GetListLength' (table expected, got number) |
| C391 | `GetListLength(inf) ->` | !! invalid argument #1 to 'GetListLength' (table expected, got number) |
| C392 | `Sleep(true) ->` | !! invalid argument #1 to 'Sleep' (number expected, got boolean) |
| C393 | `Sleep(false) ->` | !! invalid argument #1 to 'Sleep' (number expected, got boolean) |
| C394 | `Sleep(1)` | (nothing) |
| C395 | `Sleep(-1.5)` | (nothing) |
| C396 | `Sleep(0.5)` | (nothing) |
| C397 | `Sleep(-0)` | (nothing) |
| C398 | `Sleep("abc") ->` | !! invalid argument #1 to 'Sleep' (number expected, got string) |
| C399 | `Sleep("") ->` | !! invalid argument #1 to 'Sleep' (number expected, got string) |
| C400 | `Sleep(U) ->` | !! invalid argument #1 to 'Sleep' (number expected, got uuid) |
| C401 | `Sleep(V) ->` | !! invalid argument #1 to 'Sleep' (number expected, got vector) |
| C402 | `Sleep(Q) ->` | !! invalid argument #1 to 'Sleep' (number expected, got quaternion) |
| C403 | `Sleep(nil) ->` | !! invalid argument #1 to 'Sleep' (number expected, got nil) |
| C404 | `Sleep({}) ->` | !! invalid argument #1 to 'Sleep' (number expected, got table) |
| C405 | `Sleep(-2147483649)` | (nothing) |
| C406 | `Pow(2,3)` | number:8 |
| C407 | `Pow(2,true) ->` | !! invalid argument #2 to 'Pow' (number expected, got boolean) |
| C408 | `Pow(true,2) ->` | !! invalid argument #1 to 'Pow' (number expected, got boolean) |
| C409 | `Pow("2","3")` | number:8 |
| C410 | `Pow(2,nil) ->` | !! invalid argument #2 to 'Pow' (number expected, got nil) |
| C411 | `Pow(nil,2) ->` | !! invalid argument #1 to 'Pow' (number expected, got nil) |
| C412 | `Pow(2,0.5)` | number:1.4142135381698608 |
| C413 | `Pow(-8,0.3333333333333333)` | number:nan |
| C414 | `Pow(0,0)` | number:1 |
| C415 | `Pow(0,-1)` | number:inf |
| C416 | `Pow(2,U) ->` | !! invalid argument #2 to 'Pow' (number expected, got uuid) |
| C417 | `Pow(V,2) ->` | !! invalid argument #1 to 'Pow' (number expected, got vector) |
| C418 | `Pow(10000000000,2)` | number:100000002004087730000 |
| C419 | `Pow(2,31)` | number:2147483648 |
| C420 | `Pow(2,32)` | number:4294967296 |
| C421 | `Pow(-1,0.5)` | number:nan |
| C422 | `Atan2(2,3)` | number:0.588002622127533 |
| C423 | `Atan2(2,true) ->` | !! invalid argument #2 to 'Atan2' (number expected, got boolean) |
| C424 | `Atan2(true,2) ->` | !! invalid argument #1 to 'Atan2' (number expected, got boolean) |
| C425 | `Atan2("2","3")` | number:0.588002622127533 |
| C426 | `Atan2(2,nil) ->` | !! invalid argument #2 to 'Atan2' (number expected, got nil) |
| C427 | `Atan2(nil,2) ->` | !! invalid argument #1 to 'Atan2' (number expected, got nil) |
| C428 | `Atan2(2,0.5)` | number:1.3258177042007446 |
| C429 | `Atan2(-8,0.3333333333333333)` | number:-1.5291537046432495 |
| C430 | `Atan2(0,0)` | number:0 |
| C431 | `Atan2(0,-1)` | number:3.1415927410125732 |
| C432 | `Atan2(2,U) ->` | !! invalid argument #2 to 'Atan2' (number expected, got uuid) |
| C433 | `Atan2(V,2) ->` | !! invalid argument #1 to 'Atan2' (number expected, got vector) |
| C434 | `Atan2(10000000000,2)` | number:1.5707963705062866 |
| C435 | `Atan2(2,31)` | number:0.06442683935165405 |
| C436 | `Atan2(2,32)` | number:0.06241881102323532 |
| C437 | `Atan2(-1,0.5)` | number:-1.1071487665176392 |
| C438 | `Abs(2147483647.5)` | number:2147483647 |
| C439 | `Fabs(2147483647.5)` | number:2147483648 |
| C440 | `Floor(2147483647.5)` | number:-2147483648 |
| C441 | `Ceil(2147483647.5)` | number:-2147483648 |
| C442 | `Round(2147483647.5)` | number:-2147483648 |
| C443 | `Sqrt(2147483647.5)` | number:46340.94921875 |
| C444 | `ToUpper(2147483647.5)` | string:2147483647.5 |
| C445 | `Abs(2147483648)` | number:-2147483648 |
| C446 | `Fabs(2147483648)` | number:2147483648 |
| C447 | `Floor(2147483648)` | number:-2147483648 |
| C448 | `Ceil(2147483648)` | number:-2147483648 |
| C449 | `Round(2147483648)` | number:-2147483648 |
| C450 | `Sqrt(2147483648)` | number:46340.94921875 |
| C451 | `ToUpper(2147483648)` | string:2147483648 |
| C452 | `Abs(-2147483648)` | number:-2147483648 |
| C453 | `Fabs(-2147483648)` | number:2147483648 |
| C454 | `Floor(-2147483648)` | number:-2147483648 |
| C455 | `Ceil(-2147483648)` | number:-2147483648 |
| C456 | `Round(-2147483648)` | number:-2147483648 |
| C457 | `Sqrt(-2147483648)` | number:nan |
| C458 | `ToUpper(-2147483648)` | string:-2147483648 |
| C459 | `Abs(-2147483649)` | number:-2147483648 |
| C460 | `Fabs(-2147483649)` | number:2147483648 |
| C461 | `Floor(-2147483649)` | number:-2147483648 |
| C462 | `Ceil(-2147483649)` | number:-2147483648 |
| C463 | `Round(-2147483649)` | number:-2147483648 |
| C464 | `Sqrt(-2147483649)` | number:nan |
| C465 | `ToUpper(-2147483649)` | string:-2147483649 |
| C466 | `Abs(4294967296)` | number:-2147483648 |
| C467 | `Fabs(4294967296)` | number:4294967296 |
| C468 | `Floor(4294967296)` | number:-2147483648 |
| C469 | `Ceil(4294967296)` | number:-2147483648 |
| C470 | `Round(4294967296)` | number:-2147483648 |
| C471 | `Sqrt(4294967296)` | number:65536 |
| C472 | `ToUpper(4294967296)` | string:4294967296 |
| C473 | `Abs(4294967297.9)` | number:-2147483648 |
| C474 | `Fabs(4294967297.9)` | number:4294967296 |
| C475 | `Floor(4294967297.9)` | number:-2147483648 |
| C476 | `Ceil(4294967297.9)` | number:-2147483648 |
| C477 | `Round(4294967297.9)` | number:-2147483648 |
| C478 | `Sqrt(4294967297.9)` | number:65536 |
| C479 | `ToUpper(4294967297.9)` | string:4294967297.9 |
| C480 | `Abs(1000000000000000)` | number:-2147483648 |
| C481 | `Fabs(1000000000000000)` | number:999999986991104 |
| C482 | `Floor(1000000000000000)` | number:-2147483648 |
| C483 | `Ceil(1000000000000000)` | number:-2147483648 |
| C484 | `Round(1000000000000000)` | number:-2147483648 |
| C485 | `Sqrt(1000000000000000)` | number:31622776 |
| C486 | `ToUpper(1000000000000000)` | string:1000000000000000 |
| C487 | `Abs(-1000000000000000)` | number:-2147483648 |
| C488 | `Fabs(-1000000000000000)` | number:999999986991104 |
| C489 | `Floor(-1000000000000000)` | number:-2147483648 |
| C490 | `Ceil(-1000000000000000)` | number:-2147483648 |
| C491 | `Round(-1000000000000000)` | number:-2147483648 |
| C492 | `Sqrt(-1000000000000000)` | number:nan |
| C493 | `ToUpper(-1000000000000000)` | string:-1000000000000000 |
| C494 | `Abs(1e+300)` | number:-2147483648 |
| C495 | `Fabs(1e+300)` | number:inf |
| C496 | `Floor(1e+300)` | number:-2147483648 |
| C497 | `Ceil(1e+300)` | number:-2147483648 |
| C498 | `Round(1e+300)` | number:-2147483648 |
| C499 | `Sqrt(1e+300)` | number:inf |
| C500 | `ToUpper(1e+300)` | string:1E+300 |
| C501 | `Abs(-inf)` | number:-2147483648 |
| C502 | `Fabs(-inf)` | number:inf |
| C503 | `Floor(-inf)` | number:-2147483648 |
| C504 | `Ceil(-inf)` | number:-2147483648 |
| C505 | `Round(-inf)` | number:-2147483648 |
| C506 | `Sqrt(-inf)` | number:nan |
| C507 | `ToUpper(-inf)` | string:-INF |
| C508 | `Abs(0.49999999)` | number:0 |
| C509 | `Fabs(0.49999999)` | number:0.5 |
| C510 | `Floor(0.49999999)` | number:0 |
| C511 | `Ceil(0.49999999)` | number:1 |
| C512 | `Round(0.49999999)` | number:1 |
| C513 | `Sqrt(0.49999999)` | number:0.7071067690849304 |
| C514 | `ToUpper(0.49999999)` | string:0.49999999 |
| C515 | `Abs(-0.5)` | number:0 |
| C516 | `Fabs(-0.5)` | number:0.5 |
| C517 | `Floor(-0.5)` | number:-1 |
| C518 | `Ceil(-0.5)` | number:0 |
| C519 | `Round(-0.5)` | number:0 |
| C520 | `Sqrt(-0.5)` | number:nan |
| C521 | `ToUpper(-0.5)` | string:-0.5 |
| C522 | `Abs(-2.5)` | number:2 |
| C523 | `Fabs(-2.5)` | number:2.5 |
| C524 | `Floor(-2.5)` | number:-3 |
| C525 | `Ceil(-2.5)` | number:-2 |
| C526 | `Round(-2.5)` | number:-2 |
| C527 | `Sqrt(-2.5)` | number:nan |
| C528 | `ToUpper(-2.5)` | string:-2.5 |
| C529 | `Abs(3.5)` | number:3 |
| C530 | `Fabs(3.5)` | number:3.5 |
| C531 | `Floor(3.5)` | number:3 |
| C532 | `Ceil(3.5)` | number:4 |
| C533 | `Round(3.5)` | number:4 |
| C534 | `Sqrt(3.5)` | number:1.8708287477493286 |
| C535 | `ToUpper(3.5)` | string:3.5 |
| C536 | `Abs(16777217)` | number:16777217 |
| C537 | `Fabs(16777217)` | number:16777216 |
| C538 | `Floor(16777217)` | number:16777216 |
| C539 | `Ceil(16777217)` | number:16777216 |
| C540 | `Round(16777217)` | number:16777216 |
| C541 | `Sqrt(16777217)` | number:4096 |
| C542 | `ToUpper(16777217)` | string:16777217 |
| C543 | `Abs(0.1)` | number:0 |
| C544 | `Fabs(0.1)` | number:0.10000000149011612 |
| C545 | `Floor(0.1)` | number:0 |
| C546 | `Ceil(0.1)` | number:1 |
| C547 | `Round(0.1)` | number:0 |
| C548 | `Sqrt(0.1)` | number:0.3162277638912201 |
| C549 | `ToUpper(0.1)` | string:0.1 |
| C550 | `GetSubString(abcdef,1,3)` | string:abc ;; compat string:bcd |
| C551 | `GetSubString(abcdef,1,-1)` | string:abcdef ;; compat string:bcdef |
| C552 | `GetSubString(abcdef,0,2) ->` | !! passed 0 when a 1-based index was expected ;; compat string:abc |
| C553 | `GetSubString(abcdef,-3,-1)` | string:def ;; compat string:def |
| C554 | `GetSubString(abcdef,4,2)` | string:abdef ;; compat string:abcef |
| C555 | `GetSubString(abcdef,2,2)` | string:b ;; compat string:c |
| C556 | `GetSubString(abcdef,7,9)` | string: ;; compat string: |
| C557 | `GetSubString(abcdef,-9,2)` | string:ab ;; compat string:abc |
| C558 | `GetSubString(abcdef,1.5,3.9)` | string:abc ;; compat string:bcd |
| C559 | `GetSubString(abcdef,true,3) ->` | !! invalid argument #2 to 'GetSubString' (number expected, got boolean) ;; compat string:bcd |
| C560 | `GetSubString(abcdef,"2","3")` | string:bc ;; compat string:cd |
| C561 | `GetSubString(abcdef,nil,2) ->` | !! invalid argument #2 to 'GetSubString' (number expected, got nil) ;; compat !! invalid argument #2 to 'GetSubString' (number expected, got nil) |
| C562 | `GetSubString(abcdef,2,nil) ->` | !! invalid argument #3 to 'GetSubString' (number expected, got nil) ;; compat !! invalid argument #3 to 'GetSubString' (number expected, got nil) |
| C563 | `GetSubString(abcdef,1,2147483648)` | string:abcdef ;; compat string:bcdef |
| C564 | `GetSubString(abcdef,-1,1)` | string:af ;; compat string:abf |
| C565 | `GetSubString(abcdef,3,1)` | string:acdef ;; compat string:abdef |
| C566 | `GetSubString(5,1,2) ->` | !! invalid argument #1 to 'GetSubString' (string expected, got number) ;; compat !! invalid argument #1 to 'GetSubString' (string expected, got number) |
| C567 | `OwnerSay(5) ->` | !! invalid argument #1 to 'OwnerSay' (string expected, got number) ;; compat !! invalid argument #1 to 'OwnerSay' (string expected, got number) |
| C568 | `GetSubString(1.5,1,2) ->` | !! invalid argument #1 to 'GetSubString' (string expected, got number) ;; compat !! invalid argument #1 to 'GetSubString' (string expected, got number) |
| C569 | `OwnerSay(1.5) ->` | !! invalid argument #1 to 'OwnerSay' (string expected, got number) ;; compat !! invalid argument #1 to 'OwnerSay' (string expected, got number) |
| C570 | `GetSubString(true,1,2) ->` | !! invalid argument #1 to 'GetSubString' (string expected, got boolean) ;; compat !! invalid argument #1 to 'GetSubString' (string expected, got boolean) |
| C571 | `OwnerSay(true) ->` | !! invalid argument #1 to 'OwnerSay' (string expected, got boolean) ;; compat !! invalid argument #1 to 'OwnerSay' (string expected, got boolean) |
| C572 | `GetSubString(U,1,2)` | string:57 ;; compat string:57 |
| C573 | `OwnerSay(U)` | (nothing) ;; compat (nothing) |
| C574 | `GetSubString(V,1,2) ->` | !! invalid argument #1 to 'GetSubString' (string expected, got vector) ;; compat !! invalid argument #1 to 'GetSubString' (string expected, got vector) |
| C575 | `OwnerSay(V) ->` | !! invalid argument #1 to 'OwnerSay' (string expected, got vector) ;; compat !! invalid argument #1 to 'OwnerSay' (string expected, got vector) |
| C576 | `GetSubString(nil,1,2) ->` | !! invalid argument #1 to 'GetSubString' (string expected, got nil) ;; compat !! invalid argument #1 to 'GetSubString' (string expected, got nil) |
| C577 | `OwnerSay(nil) ->` | !! invalid argument #1 to 'OwnerSay' (string expected, got nil) ;; compat !! invalid argument #1 to 'OwnerSay' (string expected, got nil) |
| C578 | `GetSubString({},1,2) ->` | !! invalid argument #1 to 'GetSubString' (string expected, got table) ;; compat !! invalid argument #1 to 'GetSubString' (string expected, got table) |
| C579 | `OwnerSay({}) ->` | !! invalid argument #1 to 'OwnerSay' (string expected, got table) ;; compat !! invalid argument #1 to 'OwnerSay' (string expected, got table) |
| C580 | `GetSubString('héllo',2,3)` | string:él len number:5 |
| C581 | `ToUpper('héllo ß ǆ')` | string:HÉLLO ß Ǆ / string:héllo İ ǆ |
| C582 | `GenerateKey` | uuid compat uuid |
| C583 | `GetTime` | number compat number |
| C584 | `DetectedTouchFace -> number:0 ;;` | !! passed 0 when a 1-based index was expected ;; !! invalid argument #1 to 'DetectedTouchFace' (number expected, got boolean) ;; compat number:0 |
| C585 | `GetUsedMemory(1)` | number GetFreeMemory number |
| C586 | `ToUpper('a','b') -> string:A Abs() ->` | !! missing argument #1 to 'Abs' (number expected) ToUpper() -> !! missing argument #1 to 'ToUpper' (string expected) |
| C587 | `DONE` |  |
