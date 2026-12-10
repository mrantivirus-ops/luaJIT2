-- ~30-program differential battery: language-coverage programs whose
-- output must match LuaJIT (interpreter mode) byte-for-byte.
local co = coroutine or {wrap = function() return function() end end}

-- 01 integer and float arithmetic, precedence, unary minus
local a = 2
print(a + 3 * 4 - 6 / 3, 10 % 3, -2 ^ 2, (-2) ^ 2, 7 / 2, 1e15 + 1)

-- 02 string concatenation and coercion in concat
print("x" .. 1 .. 2.5 .. "y", "a" == "a", "a" < "b", #("hello"))

-- 03 relational and logic, nil/false falsiness
print(1 < 2, 2 <= 2, 3 ~= 4, not nil, not false, not 0, not "")

-- 04 if/elseif/else chains
for _, v in ipairs({2, 5, 9, 20}) do
  if v < 3 then print("lt3")
  elseif v < 10 then print("lt10")
  else print("big") end
end

-- 05 while and repeat
local i, s = 0, 0
while i < 5 do i = i + 1 s = s + i end
repeat s = s - 1; until s == 10
print(i, s)

-- 06 numeric for with float step and negative direction
for x = 1.5, 0.5, -0.5 do io.write(x, " ") end
print()
for x = 1, 10, 3 do io.write(x, " ") end
print()
for x = 10, 1, -4 do io.write(x, " ") end
print()

-- 07 break in nested loops
local out = {}
for k = 1, 3 do
  for j = 1, 3 do
    if j == 2 then break end
    out[#out + 1] = k .. ":" .. j
  end
end
print(table.concat(out, ","))

-- 08 multiple assignment / swap
local p, q = 1, 2
p, q = q, p
print(p, q)
local x, y, z = 1
print(x, y, z)

-- 09 varargs: count, pass-through, trailing
local function count(...) return select('#', ...) end
local function head(...) return ... end
local function tail(...) return select(-1, ...) end
print(count(), count(nil), count(nil, nil), count(1, 2, 3))
print(head(1, 2, 3), count(head(1, 2, 3)))
print(tail(1, 2, 3))

-- 10 closures: counter, shared upvalue, loop capture
local function mkcounter()
  local n = 0
  return function() n = n + 1 return n end
end
local c1 = mkcounter()
local c2 = mkcounter()
print(c1(), c1(), c1(), c2())

local shared1, shared2 = 0, 0
do
  local up = 10
  function shared1() up = up + 1 return up end
  function shared2() return up end
end
print(shared1(), shared2(), shared1(), shared2())

local fns = {}
for k = 1, 3 do fns[k] = function() return k end end
print(fns[1](), fns[2](), fns[3]())

-- 11 recursion: factorial, fibonacci, mutual
local function fact(n) if n <= 1 then return 1 end return n * fact(n - 1) end
local function fib(n) if n < 2 then return n end return fib(n - 1) + fib(n - 2) end
local iseven, isodd
function iseven(n) if n == 0 then return true end return isodd(n - 1) end
function isodd(n) if n == 0 then return false end return iseven(n - 1) end
print(fact(10), fib(15), iseven(8), isodd(7))

-- 12 tailcalls (deep, must not overflow)
local function depth(n, acc)
  if n == 0 then return acc end
  return depth(n - 1, acc + n)
end
print(depth(100000, 0))

-- 13 tables: constructors, nesting, length, insert/remove
local t = {1, 2, 3, x = 10, ["y"] = 20, [100] = 30, {nested = true}}
print(t[1], t[2], t[3], t.x, t.y, t[100], #t, t[4].nested)
table.insert(t, 2, 99)
print(t[2], t[3], #t)
print(table.remove(t, 2))
print(t[2], #t)

-- 14 table library
local s = "," , "b"
local arr = {"a", "b", "c", "d"}
print(table.concat(arr, "-"), table.concat(arr))
print(table.getn(arr))
table.sort(arr, function(x2, y2) return x2 > y2 end)
print(table.concat(arr, ""))
local keys = {}
for k2, v in pairs({a=1, b=2, c=3}) do keys[#keys+1] = k2 .. "=" .. v end
table.sort(keys)
print(table.concat(keys, " "))

-- 15 string library: format, rep, sub, upper, find, gsub, byte, char, reverse
print(string.format("%5.2f|%-3d|%s|%q", 3.14159, 7, "hi", 'a"b'))
print(string.rep("ab", 3), string.sub("hello world", 1, 5), string.upper("mIx"))
print(string.find("hello world", "wor"), string.find("hello", "l+"))
print(string.gsub("hello world", "o", "0"))
print(string.gsub("hello", "(l)(l)", function(a2, b2) return a2:upper() .. b2:upper() end))
print(string.byte("A"), string.char(72, 105), string.reverse("stressed"))
print(string.len("pitch"), ("word"):upper())

-- 16 string patterns: captures and anchors
for k, v in ("key=value"):gmatch("(%w+)=(%w+)") do print(k, v) end
print(("2024-01-15"):match("(%d+)-(%d+)-(%d+)"))

-- 17 tostring/tonumber/pcall/error/assert
print(tostring(nil), tostring(12.5), tostring(true))
print(tonumber("42"), tonumber("0x1F", 16), tonumber("2.5e1"), tonumber("z"))
local ok, err = pcall(function() error("boom") end)
print(ok, (err:gsub(":0:", ":<line>:")))
local ok2, err2 = pcall(function() error({code = 42}) end)
print(ok2, err2.code)
print(select(2, pcall(error, "plain")))
print(pcall(function() return 1, 2, 3 end))
assert(1 == 1, "unreachable")

-- 18 metatables: index, newindex, len, call, eq, arithmetic, tostring
local mt = {}
mt.__index = function(t2, k2) return "via_index:" .. tostring(k2) end
mt.__newindex = function(t2, k2, v2) rawset(t2, k2, v2 .. "!") end
mt.__len = function(t2) return 99 end
mt.__call = function(t2, x2) return x2 * 2 end
mt.__tostring = function(t2) return "TOSTR" end
mt.__eq = function(a3, b3) return true end
local obj = setmetatable({}, mt)
print(obj.missing, #obj, obj(21))
obj.field = "set"
print(obj.field)
print(tostring(obj))
print(rawget(obj, "field"), rawequal(obj, obj))
local m2 = {__add = function(x3, y3) return "add" end,
            __unm = function(x3) return "neg" end,
            __concat = function(x3, y3) return "cat" end}
local v1 = setmetatable({}, m2)
print(v1 + v1, -v1, v1 .. v1)

-- 19 inheritance via __index chain
local Base = {}
Base.__index = Base
function Base.new() return setmetatable({}, Base) end
function Base:name() return "Base" end
local Derived = setmetatable({}, {__index = Base})
Derived.__index = Derived
function Derived:name() return "Derived(" .. Base.name(self) .. ")" end
local d = Derived.new()
print(d:name())

-- 20 OOP with methods and self, colon syntax
local Account = {}
Account.__index = Account
function Account.create(balance)
  return setmetatable({balance = balance or 0}, Account)
end
function Account:deposit(v) self.balance = self.balance + v return self end
function Account:__tostring() return "Account(" .. self.balance .. ")" end
local acc = Account.create(100)
acc:deposit(50):deposit(25)
print(tostring(acc))

-- 21 select, unpack semantics
print(select("#", "a", "b", "c"), select(2, "a", "b", "c"), select(-1, "a", "b", "c"))

-- 22 numeric edge cases: integer-valued float keys, -0.0, huge indices
local nt = {}
nt[2.0] = "two"
print(nt[2])
local big = {}
big[2 ^ 53] = "edge"
print(big[2 ^ 53])

-- 23 string escapes and long strings
print("\065\066\067", "tab\tnl\\q\"d", [[long
string]], [==[with ]] in]==])

-- 24 goto-less scoping: shadowing
do
  local sh = "outer"
  do
    local sh = "inner"
    print(sh)
  end
  print(sh)
end

-- 25 coroutine flow
local coro = coroutine.create(function(a3, b3)
  print("started", a3, b3)
  local got = coroutine.yield(a3 + b3)
  print("resumed with", got)
  return "done", "multi"
end)
print(coroutine.resume(coro, 1, 2))
print(coroutine.resume(coro, "hello"))
print(coroutine.status(coro))

-- 26 os.date/os.time smoke (print type only, to stay machine-independent)
print(type(os.time()), type(os.clock()))
print(os.date("!%Y") ~= nil)

-- 27 numeric for with huge step guard (no iteration)
for _ = 1, 10, 0 do break end
print("survived zero step")

-- 28 upvalues closed by loop bodies
local fs2 = {}
for j = 1, 3 do
  local k3 = j * 10
  fs2[j] = function() return k3 end
  k3 = k3 + 1
end
print(fs2[1](), fs2[2](), fs2[3]())

-- 29 method call on string (metatables on primitives)
print(("abc"):len(), ("abc"):sub(2))

-- 30 deep structure churn under GC
do
  local keep = {}
  for n2 = 1, 200 do
    local tmp = {}
    for m = 1, 50 do tmp[m] = {n2, m} end
    keep[n2] = tmp[#tmp]
  end
  local sum = 0
  for n2 = 1, 200 do sum = sum + keep[n2][1] + keep[n2][2] end
  print(sum)
end

print("ALL DONE")
