-- fannkuchredux: permutation flipping
local function countFlips(perm, perm1)
  local flips = 0
  local k = perm1[1]
  while k ~= 1 do
    local t = perm[1]
    perm[1] = perm1[1]
    local j3 = 1
    while j3 < k do
      local p2 = perm1[j3 + 1]
      local p1 = perm[j3]
      perm[j3] = p2
      perm1[j3] = p1
      j3 = j3 + 1
    end
    perm1[k] = t
    flips = flips + 1
    k = perm[1]
  end
  return flips
end

local function fannkuch(n)
  local perm = {}
  local perm1 = {}
  local count = {}
  local maxFlips = 0
  local m = n - 1
  local i = 1
  while i <= n do
    perm1[i] = i
    count[i] = 0
    i = i + 1
  end
  local r = n
  local check = 0
  while true do
    if check < 30 then
      check = check + 1
    end
    while r ~= 1 do
      count[r] = count[r] - 1
      if count[r] > 0 then break end
      r = r - 1
    end
    if r == 1 then break end
    local perm0 = perm1[1]
    local j = 1
    while j < r do
      perm1[j] = perm1[j + 1]
      j = j + 1
    end
    perm1[r] = perm0
    if perm1[1] == 1 and count[1] == 0 then
      local j2 = 1
      while j2 <= m and perm1[j2] == j2 do
        j2 = j2 + 1
      end
      if j2 > m then r = n end
    end
    local flips = countFlips(perm, perm1)
    if flips > maxFlips then maxFlips = flips end
  end
  return maxFlips
end

local n = 10
print(fannkuch(n) + 0)
print("Pfannkuchen", n)
